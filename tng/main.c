/*
 * EasyVNA-TNG for the NanoVNA-F V2 (Rev.D, Artery AT32F403A).
 * Start-up order as in DipStick's port: interrupts off, own vector table, clock, pins, screen.
 * No interrupts and no RTOS: one loop measures, reads keys and touch, serves USB and draws.
 * GPL v3 or later.
 */
#include "core.h"
#include "ui.h"
#include "usb.h"

#define SCB_VTOR     REG(0xE000ED08)
#define SYST_CSR     REG(0xE000E010)
#define NVIC_ICER(n) REG(0xE000E180 + 4 * (n))
#define NVIC_ICPR(n) REG(0xE000E280 + 4 * (n))

static void stop(const char *a, const char *b) {
  fill(0, 0, LCD_W, LCD_H, RGB(0, 0, 0));
  gfx_text(LCD_W / 2, 330, &f_34, 2, RGB(0xF2, 0x38, 0x2F), 0, AL_CENTER, a);
  gfx_text(LCD_W / 2, 380, &f_20, 1, RGB(0xFF, 0xB4, 0x63), 0, AL_CENTER, b);
  gfx_text(LCD_W / 2, 440, &f_20, 1, RGB(0x4D, 0x8B, 0xFF), 0, AL_CENTER, "BACK TO STOCK: POWER ON HOLDING THE MIDDLE KEY");
  gfx_text(LCD_W / 2, 466, &f_20, 1, RGB(0x4D, 0x8B, 0xFF), 0, AL_CENTER, "AND COPY THE STOCK UPDATE.BIN TO THE DRIVE");
  for (;;) delay_ms(100);
}

#ifdef DT_FV2_REVC
/* Rev.C test build: a crash shows a screen instead of hanging (startup.c jumps here) */
void fault_show(void) { stop("FIRMWARE FAULT", "REV.C TEST BUILD " S_DASH " PLEASE REPORT WHAT YOU DID"); }
#endif

int main(void) {
  __asm volatile ("cpsid i");
  for (int n = 0; n < 3; n++) { NVIC_ICER(n) = 0xFFFFFFFF; NVIC_ICPR(n) = 0xFFFFFFFF; }
  SYST_CSR = 0;
  SCB_VTOR = 0x08010000;
  int xtal = hw_clock_init();
  hw_gpio_init();
  lcd_init();
  time_init();
  bat_init();
  touch_init();
  fill(0, 0, LCD_W, LCD_H, RGB(0, 0, 0));
  if (!xtal) stop("CLOCK CRYSTAL NOT RUNNING", "EASYVNA-TNG CANNOT MEASURE WITHOUT IT");
  gfx_text(LCD_W / 2, 380, &f_44, 4, RGB(0xFF, 0x8A, 0x00), 0, AL_CENTER, "EASYVNA-TNG");
  int rf = rf_init();
  if (!(rf & RF_ADC_RUNNING)) stop("RECEIVER SAMPLING DID NOT START", "PLEASE REPORT THIS");
  cfg_load();
  calage_boot();
  prefs_load();
  usb_init();
  input_init();
  if (!cfg.touch_ok) touch_calibrate();
  ui_init();
  for (;;) ui_task();
}
