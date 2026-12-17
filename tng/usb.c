/*
 * EasyVNA-TNG: USB serial port (CDC ACM), polled, on the AT32F403A full-speed USB device.
 *
 * The AT32F403A's USB device has the same registers as the STM32F103's: endpoint registers at
 * 0x40005C00, 512 bytes of packet memory at 0x40006000 (16-bit words on a 32-bit stride).
 * Artery additions used here: the USB clock divider in CRM_CFG (bits 22-23 and 27, 168 MHz / 3.5)
 * and the built-in D+ pull-up (USB_CFG bit 1 = pull-up off).
 *
 * VID/PID 0483:5740 like every NanoVNA, so PC programs find it.
 * NOT YET TRIED ON A REAL UNIT. GPL v3 or later.
 */
#ifdef DT_FV2_REVC
/* Rev.C runs at 84 MHz (the clock plan of the Rev.C hardware notes); its USB needs 48 MHz, which no
   divider gives from 84 MHz. This test build has no USB: the device works on its own. */
#include "usb.h"
void usb_init(void) {}
void usb_poll(void) {}
bool usb_configured(void) { return false; }
int usb_read(uint8_t *b, int m) { (void)b; (void)m; return 0; }
int usb_write(const void *b, int l) { (void)b; (void)l; return 0; }
void usb_puts(const char *s) { (void)s; }
#else
#include <string.h>
#include "usb.h"
#include "board/hw.h"

#define RCC_CFGR     REG(0x40021004)
#define RCC_APB2ENR  REG(0x40021018)
#define RCC_APB1ENR  REG(0x4002101C)
#define RCC_APB1RSTR REG(0x40021010)
#define USB_BASE 0x40005C00u
#define EPR(n)   REG(USB_BASE + 4u * (n))
#define CNTR     REG(USB_BASE + 0x40)
#define ISTR     REG(USB_BASE + 0x44)
#define DADDR    REG(USB_BASE + 0x4C)
#define BTABLE   REG(USB_BASE + 0x50)
#define USB_CFG  REG(USB_BASE + 0x60)        /* Artery: bit 1 = D+ pull-up off */
#define PMA      0x40006000u
#define PMA16(a) (*(volatile uint16_t *)(PMA + 2u * (a)))   /* a = packet-memory byte address (even) */

/* endpoint register bits */
#define EP_CTR_RX 0x8000u
#define EP_SETUP  0x0800u
#define EP_CTR_TX 0x0080u
#define EP_MASK   0x8F8Fu                    /* CTR_RX SETUP TYPE KIND CTR_TX ADDR: the bits that are not toggles */
#define EP_T_BULK 0x0000u
#define EP_T_CTRL 0x0200u
#define EP_T_INT  0x0600u
#define ST_DIS 0u
#define ST_STALL 1u
#define ST_NAK 2u
#define ST_VALID 3u

/* packet memory plan (bytes) */
#define BT_ADDR   0x000
#define EP0_RX    0x040
#define EP0_TX    0x080
#define EP1_TX    0x0C0                      /* data to the host */
#define EP2_RX    0x100                      /* data from the host */
#define EP3_TX    0x140                      /* notifications */
#define BT_TXA(n) PMA16(BT_ADDR + (n) * 8 + 0)
#define BT_TXC(n) PMA16(BT_ADDR + (n) * 8 + 2)
#define BT_RXA(n) PMA16(BT_ADDR + (n) * 8 + 4)
#define BT_RXC(n) PMA16(BT_ADDR + (n) * 8 + 6)
#define RXCOUNT_64 0x8400u                    /* 2 blocks of 32 bytes */

static void ep_tx_status(int n, unsigned st) {
  uint32_t v = EPR(n) & (EP_MASK | 0x0030u);
  v ^= st << 4;
  EPR(n) = v | EP_CTR_RX | EP_CTR_TX;
}
static void ep_rx_status(int n, unsigned st) {
  uint32_t v = EPR(n) & (EP_MASK | 0x3000u);
  v ^= st << 12;
  EPR(n) = v | EP_CTR_RX | EP_CTR_TX;
}
static unsigned ep_tx_get(int n) { return (EPR(n) >> 4) & 3u; }
static void ep_clr_ctr_rx(int n) { EPR(n) = (EPR(n) & EP_MASK & ~EP_CTR_RX) | EP_CTR_TX; }
static void ep_clr_ctr_tx(int n) { EPR(n) = (EPR(n) & EP_MASK & ~EP_CTR_TX) | EP_CTR_RX; }
static void ep_setup(int n, uint32_t type) { EPR(n) = type | (uint32_t)n | EP_CTR_RX | EP_CTR_TX; }

static void pma_write(uint16_t addr, const uint8_t *d, int len) {
  for (int i = 0; i < len; i += 2) PMA16(addr + i) = (uint16_t)(d[i] | (i + 1 < len ? d[i + 1] << 8 : 0));
}
static void pma_read(uint16_t addr, uint8_t *d, int len) {
  for (int i = 0; i < len; i += 2) {
    uint16_t w = PMA16(addr + i);
    d[i] = (uint8_t)w;
    if (i + 1 < len) d[i + 1] = (uint8_t)(w >> 8);
  }
}

/* ------------------------------------------------------------------ descriptors */
static const uint8_t dev_desc[18] = {
  18, 1, 0x00, 0x02, 0x02, 0x00, 0x00, 64, 0x83, 0x04, 0x40, 0x57, 0x00, 0x02, 1, 2, 3, 1
};
static const uint8_t cfg_desc[67] = {
  9, 2, 67, 0, 2, 1, 0, 0x80, 50,
  /* interface 0: communications */
  9, 4, 0, 0, 1, 0x02, 0x02, 0x01, 0,
  5, 0x24, 0x00, 0x10, 0x01,                  /* header */
  5, 0x24, 0x01, 0x00, 0x01,                  /* call management */
  4, 0x24, 0x02, 0x02,                        /* ACM */
  5, 0x24, 0x06, 0x00, 0x01,                  /* union */
  7, 5, 0x83, 0x03, 8, 0, 0xFF,               /* EP3 IN interrupt */
  /* interface 1: data */
  9, 4, 1, 0, 2, 0x0A, 0x00, 0x00, 0,
  7, 5, 0x02, 0x02, 64, 0, 0,                 /* EP2 OUT bulk */
  7, 5, 0x81, 0x02, 64, 0, 0,                 /* EP1 IN bulk */
};
static const char *const strings[] = {"EasyVNA", "EasyVNA-TNG NanoVNA-F V2", "TNG0001"};
static uint8_t str_buf[64];

/* ------------------------------------------------------------------ state */
static bool configured;
static uint8_t pending_addr;
static const uint8_t *ctl_ptr;
static int ctl_left;
static bool ctl_zlp;
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0, 0, 8};   /* 115200 8N1 */
static int ctl_out;                          /* 1: next EP0 OUT data is line coding */

#define RXB 512
#define TXB 2048
static uint8_t rxbuf[RXB], txbuf[TXB];
static volatile uint16_t rx_h, rx_t, tx_h, tx_t;
static bool rx_nak;                          /* EP2 left NAK because the buffer was full */

bool usb_configured(void) { return configured; }

static void ctl_send_next(void) {
  int n = ctl_left > 64 ? 64 : ctl_left;
  if (n > 0) pma_write(EP0_TX, ctl_ptr, n);
  BT_TXC(0) = (uint16_t)n;
  ctl_ptr += n; ctl_left -= n;
  ep_tx_status(0, ST_VALID);
}
static void ctl_send(const uint8_t *d, int len, int wlen) {
  if (len > wlen) len = wlen;
  ctl_ptr = d; ctl_left = len;
  ctl_zlp = len < wlen && (len % 64) == 0;
  ctl_send_next();
}
static void ctl_ack(void) { BT_TXC(0) = 0; ctl_left = 0; ctl_zlp = false; ep_tx_status(0, ST_VALID); }
static void ctl_stall(void) { ep_tx_status(0, ST_STALL); ep_rx_status(0, ST_STALL); }

static void reset_endpoints(void) {
  BTABLE = BT_ADDR;
  BT_RXA(0) = EP0_RX; BT_RXC(0) = RXCOUNT_64;
  BT_TXA(0) = EP0_TX; BT_TXC(0) = 0;
  ep_setup(0, EP_T_CTRL);
  ep_rx_status(0, ST_VALID);
  ep_tx_status(0, ST_NAK);
  DADDR = 0x80;
  configured = false;
}
static void configure_endpoints(void) {
  BT_TXA(1) = EP1_TX; BT_TXC(1) = 0;
  ep_setup(1, EP_T_BULK);
  ep_tx_status(1, ST_NAK);
  BT_RXA(2) = EP2_RX; BT_RXC(2) = RXCOUNT_64;
  ep_setup(2, EP_T_BULK);
  ep_rx_status(2, ST_VALID);
  BT_TXA(3) = EP3_TX; BT_TXC(3) = 0;
  ep_setup(3, EP_T_INT);
  ep_tx_status(3, ST_NAK);
  rx_nak = false;
  configured = true;
}

static void handle_setup(const uint8_t *s) {
  uint8_t rt = s[0], req = s[1];
  uint16_t val = (uint16_t)(s[2] | s[3] << 8), len = (uint16_t)(s[6] | s[7] << 8);
  if ((rt & 0x60) == 0x00) {                 /* standard */
    switch (req) {
    case 6: {                                /* GET_DESCRIPTOR */
      uint8_t type = (uint8_t)(val >> 8), idx = (uint8_t)val;
      if (type == 1) { ctl_send(dev_desc, sizeof dev_desc, len); return; }
      if (type == 2) { ctl_send(cfg_desc, sizeof cfg_desc, len); return; }
      if (type == 3) {
        if (idx == 0) { static const uint8_t lang[4] = {4, 3, 0x09, 0x04}; ctl_send(lang, 4, len); return; }
        if (idx <= 3) {
          const char *t = strings[idx - 1];
          int n = 0;
          while (t[n] && n < 30) { str_buf[2 + 2 * n] = (uint8_t)t[n]; str_buf[3 + 2 * n] = 0; n++; }
          str_buf[0] = (uint8_t)(2 + 2 * n); str_buf[1] = 3;
          ctl_send(str_buf, str_buf[0], len); return;
        }
      }
      ctl_stall(); return;
    }
    case 5: pending_addr = (uint8_t)(val & 0x7F); ctl_ack(); return;          /* SET_ADDRESS, after the status stage */
    case 9: configure_endpoints(); ctl_ack(); return;                         /* SET_CONFIGURATION */
    case 8: { static const uint8_t one = 1; ctl_send(&one, 1, len); return; } /* GET_CONFIGURATION */
    case 0: { static const uint8_t st[2] = {0, 0}; ctl_send(st, 2, len); return; }   /* GET_STATUS */
    case 1: case 3: case 11: ctl_ack(); return;                               /* CLEAR/SET_FEATURE, SET_INTERFACE */
    case 10: { static const uint8_t z = 0; ctl_send(&z, 1, len); return; }    /* GET_INTERFACE */
    }
    ctl_stall(); return;
  }
  if ((rt & 0x60) == 0x20) {                 /* CDC class */
    switch (req) {
    case 0x20: ctl_out = 1; ep_rx_status(0, ST_VALID); return;                /* SET_LINE_CODING: data follows */
    case 0x21: ctl_send(line_coding, 7, len); return;                        /* GET_LINE_CODING */
    case 0x22: ctl_ack(); return;                                             /* SET_CONTROL_LINE_STATE */
    case 0x23: ctl_ack(); return;                                             /* SEND_BREAK */
    }
  }
  ctl_stall();
}

static void ep0(void) {
  uint32_t r = EPR(0);
  if (r & EP_CTR_RX) {
    uint8_t buf[64];
    int n = BT_RXC(0) & 0x3FF;
    if (n > 64) n = 64;
    pma_read(EP0_RX, buf, n);
    bool setup = (r & EP_SETUP) != 0;
    ep_clr_ctr_rx(0);
    if (setup && n >= 8) { ctl_out = 0; handle_setup(buf); }
    else if (ctl_out) { if (n >= 7) memcpy(line_coding, buf, 7); ctl_out = 0; ctl_ack(); }
    ep_rx_status(0, ST_VALID);
  }
  if (r & EP_CTR_TX) {
    ep_clr_ctr_tx(0);
    if (pending_addr) { DADDR = 0x80u | pending_addr; pending_addr = 0; }
    if (ctl_left > 0) ctl_send_next();
    else if (ctl_zlp) { ctl_zlp = false; ctl_send_next(); }
  }
}

static void ep1_try_send(void) {
  if (!configured || ep_tx_get(1) == ST_VALID || tx_h == tx_t) return;
  uint8_t pkt[64]; int n = 0;
  while (n < 64 && tx_t != tx_h) { pkt[n++] = txbuf[tx_t]; tx_t = (uint16_t)((tx_t + 1) % TXB); }
  pma_write(EP1_TX, pkt, n);
  BT_TXC(1) = (uint16_t)n;
  ep_tx_status(1, ST_VALID);
}
static int rx_free(void) { return RXB - 1 - (int)((rx_h - rx_t + RXB) % RXB); }
static void ep2_take(void) {
  uint8_t pkt[64];
  int n = BT_RXC(2) & 0x3FF;
  if (n > 64) n = 64;
  pma_read(EP2_RX, pkt, n);
  for (int i = 0; i < n; i++) { rxbuf[rx_h] = pkt[i]; rx_h = (uint16_t)((rx_h + 1) % RXB); }
}

void usb_poll(void) {
  uint32_t is = ISTR;
  if (is & 0x0400) {                          /* RESET */
    ISTR = (uint16_t)~0x0400u;
    reset_endpoints();
    return;
  }
  if (is & 0x1000) ISTR = (uint16_t)~0x1000u;   /* WKUP */
  if (is & 0x0800) ISTR = (uint16_t)~0x0800u;   /* SUSP: just note it */
  if (is & 0x2000) ISTR = (uint16_t)~0x2000u;   /* ERR */
  if (is & 0x4000) ISTR = (uint16_t)~0x4000u;   /* PMAOVR */
  if (is & 0x0200) ISTR = (uint16_t)~0x0200u;   /* SOF */
  if (is & 0x0100) ISTR = (uint16_t)~0x0100u;   /* ESOF */
  for (int guard = 0; guard < 8 && (ISTR & 0x8000); guard++) {
    int ep = ISTR & 0x0F;
    if (ep == 0) ep0();
    else if (ep == 1) ep_clr_ctr_tx(1);
    else if (ep == 2) {
      ep_clr_ctr_rx(2);
      if (rx_free() >= 64) { ep2_take(); ep_rx_status(2, ST_VALID); }
      else rx_nak = true;                     /* leave it NAK; picked up when there is room */
    } else if (ep == 3) ep_clr_ctr_tx(3);
    else EPR(ep) = EPR(ep) & EP_MASK & ~(EP_CTR_RX | EP_CTR_TX);
  }
  if (rx_nak && rx_free() >= 64) { rx_nak = false; ep2_take(); ep_rx_status(2, ST_VALID); }
  ep1_try_send();
}

void usb_init(void) {
  /* USB clock = 168 MHz / 3.5 = 48 MHz (Artery divider code 4: bit 27 set, bits 22-23 clear) */
  RCC_CFGR = (RCC_CFGR & ~((3u << 22) | (1u << 27))) | (1u << 27);
  RCC_APB1ENR |= 1u << 23;
  RCC_APB1RSTR |= 1u << 23;
  RCC_APB1RSTR &= ~(1u << 23);
  USB_CFG |= 2u;                              /* pull-up off: the host sees the bootloader's drive go away */
  CNTR = 0x3;                                 /* power down + reset */
  delay_ms(60);
  CNTR = 0x1;                                 /* out of power down, still in reset */
  udelay(10);
  CNTR = 0;
  ISTR = 0;
  reset_endpoints();
  USB_CFG &= ~2u;                             /* pull-up on: the host enumerates us */
}

int usb_read(uint8_t *buf, int max) {
  int n = 0;
  while (n < max && rx_t != rx_h) { buf[n++] = rxbuf[rx_t]; rx_t = (uint16_t)((rx_t + 1) % RXB); }
  return n;
}
int usb_write(const void *buf, int len) {
  const uint8_t *p = (const uint8_t *)buf;
  if (!configured) return 0;
  uint32_t t = now_ms();
  while (len > 0) {
    uint16_t nh = (uint16_t)((tx_h + 1) % TXB);
    if (nh == tx_t) {                         /* full: let the host take some */
      usb_poll();
      if (!configured || now_ms() - t > 2000) return 0;
      continue;
    }
    txbuf[tx_h] = *p++; tx_h = nh; len--;
    t = now_ms();
  }
  usb_poll();
  return 1;
}
void usb_puts(const char *s) { usb_write(s, (int)strlen(s)); }
#endif
