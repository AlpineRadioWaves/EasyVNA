// EasyVNA Web App: screen mirror and measurements in the browser (Web Serial)
// Same protocol as EasyVNA Desktop (desktop/easyvna_desktop/device.py).
// EasyVNA by OE4JHW, GPL v3
"use strict";
const WEBAPP_VERSION = "2026-12-16c";            // shown in the status line, to tell a cached copy

// ============================================================================ RF
const Z0 = 50;
const HAM_BANDS = [
  ["2.2km", 135700, 137800], ["630m", 472000, 479000], ["160m", 1810000, 2000000],
  ["80m", 3500000, 3800000], ["60m", 5351500, 5366500], ["40m", 7000000, 7200000],
  ["30m", 10100000, 10150000], ["20m", 14000000, 14350000], ["17m", 18068000, 18168000],
  ["15m", 21000000, 21450000], ["12m", 24890000, 24990000], ["11m", 26965000, 27405000],
  ["10m", 28000000, 29700000], ["6m", 50000000, 52000000], ["2m", 144000000, 146000000],
  ["70cm", 430000000, 440000000],
];
const band = name => HAM_BANDS.find(b => b[0] === name);
function bandRange(name) { const [, lo, hi] = band(name); const m = Math.floor((hi - lo) / 8); return [lo - m, hi + m]; }

const absG = (re, im) => Math.hypot(re, im);
function swr(re, im) { const a = Math.min(absG(re, im), 0.999999); return (1 + a) / (1 - a); }
const rloss = (re, im) => -20 * Math.log10(Math.max(absG(re, im), 1e-9));
function zOf(re, im) {                       // Z0 (1+G)/(1-G)
  const dr = 1 - re, di = -im, d = Math.max(dr * dr + di * di, 1e-24);
  const nr = 1 + re, ni = im;
  return [Z0 * (nr * dr + ni * di) / d, Z0 * (ni * dr - nr * di) / d];
}
const phaseDeg = (re, im) => Math.atan2(im, re) * 180 / Math.PI;
const gainDb = (re, im) => 20 * Math.log10(Math.max(absG(re, im), 1e-9));

function fmtFreq(f) {
  if (f >= 1e9) return (f / 1e9).toFixed(6) + " GHz";
  if (f >= 1e6) return (f / 1e6).toFixed(4) + " MHz";
  if (f >= 1e3) return (f / 1e3).toFixed(3) + " kHz";
  return f.toFixed(0) + " Hz";
}
function fmtSI(v, unit, d = 4) {
  if (!isFinite(v)) return "—";
  if (v === 0) return "0 " + unit;
  const p = [[1e9, "G"], [1e6, "M"], [1e3, "k"], [1, ""], [1e-3, "m"], [1e-6, "µ"], [1e-9, "n"], [1e-12, "p"]];
  for (const [k, s] of p) if (Math.abs(v) >= k) return +(v / k).toPrecision(d) + " " + s + unit;
  return +(v / 1e-12).toPrecision(d) + " p" + unit;
}
function parseFreq(text) {
  let s = String(text).trim().toLowerCase().replace(/hz/g, "").replace(/\s/g, "").replace(",", ".");
  let m = 1;
  if (/[kmg]$/.test(s)) { m = {k: 1e3, m: 1e6, g: 1e9}[s.slice(-1)]; s = s.slice(0, -1); }
  const v = parseFloat(s);
  if (!isFinite(v) || !/^[0-9.]+$/.test(s)) throw new Error("bad frequency");
  return Math.round(v * m);
}
function lcText(x, f) {
  if (f <= 0 || !x) return "";
  const w = 2 * Math.PI * f;
  return x > 0 ? fmtSI(x / w, "H") : fmtSI(-1 / (w * x), "F");
}

// data: {f: Float64Array, s11: [re[], im[]], s21: [re[], im[]], has21}
function minIndex(d) {
  let best = 0, bv = Infinity;
  for (let i = 0; i < d.f.length; i++) { const a = absG(d.s11r[i], d.s11i[i]); if (a < bv) { bv = a; best = i; } }
  return best;
}
function bandwidth(d, limit = 2) {
  const i = minIndex(d), s = j => swr(d.s11r[j], d.s11i[j]);
  if (s(i) > limit) return null;
  let lo = i, hi = i;
  while (lo > 0 && s(lo - 1) <= limit) lo--;
  while (hi < d.f.length - 1 && s(hi + 1) <= limit) hi++;
  return [d.f[lo], d.f[hi]];
}
function antennaHint(name, d) {             // same rule as the firmware HAM screen
  const b = band(name);
  if (!b) return null;
  const [, lo, hi] = b, i = minIndex(d), fc = (lo + hi) / 2, fr = d.f[i], q = (hi - lo) / 4;
  const dev = fr / fc - 1, edge = i === 0 || i === d.f.length - 1;
  if (!edge && fr >= lo + q && fr <= hi - q) return ["OK", true];
  let txt = dev < 0 ? "too long, shorten" : "too short, lengthen";
  if (!edge) txt += ` by ${(Math.abs(dev) * 100).toFixed(1)}%`;
  return [txt, false];
}

// ============================================================================ byte queue
class ByteQueue {
  constructor() { this.data = new Uint8Array(65536); this.head = 0; this.tail = 0; }
  get length() { return this.tail - this.head; }
  push(chunk) {
    if (this.tail + chunk.length > this.data.length) {
      const n = this.length, need = n + chunk.length;
      const nd = need > this.data.length / 2 ? new Uint8Array(Math.max(need * 2, this.data.length)) : this.data;
      if (nd === this.data) this.data.copyWithin(0, this.head, this.tail);
      else nd.set(this.data.subarray(this.head, this.tail));
      this.data = nd; this.head = 0; this.tail = n;
    }
    this.data.set(chunk, this.tail);
    this.tail += chunk.length;
  }
  find(marker) {
    const d = this.data, m = marker, end = this.tail - m.length;
    outer: for (let i = this.head; i <= end; i++) {
      for (let k = 0; k < m.length; k++) if (d[i + k] !== m[k]) continue outer;
      return i - this.head;
    }
    return -1;
  }
  take(n) { const out = this.data.slice(this.head, this.head + n); this.head += n; return out; }
  clear() { this.head = this.tail = 0; }
}

class DeviceError extends Error {}
const enc = new TextEncoder(), dec = new TextDecoder();
const PROMPT = enc.encode("ch> "), CRLF = enc.encode("\r\n");
const SEGMENT = 101;
const sleep = ms => new Promise(r => setTimeout(r, ms));

// ============================================================================ serial device
class NanoVNA {
  constructor(port) {
    this.port = port; this.q = new ByteQueue(); this.waiter = null; this.closed = false;
    this.info = {easy: false, ecap: false, tng: false, version: "", board: "", width: 320, height: 240};
    this.frameNo = null; this.lock = Promise.resolve();
    this.model = "auto";                    // the user's choice in the Device list
  }
  // all device access goes through here, one after the other
  run(fn) { const p = this.lock.then(fn, fn); this.lock = p.catch(() => {}); return p; }

  async open() {
    await this.port.open({baudRate: 115200, bufferSize: 65536});
    this.writer = this.port.writable.getWriter();
    this.reader = this.port.readable.getReader();
    this.readLoop();
    await this.sync();
    await this.identify();
    return this.info;
  }
  async readLoop() {
    try {
      while (true) {
        const {value, done} = await this.reader.read();
        if (done) break;
        if (value && value.length) { this.q.push(value); if (this.waiter) { const w = this.waiter; this.waiter = null; w(true); } }
      }
    } catch (e) { /* port lost */ }
    this.closed = true;
    if (this.waiter) { const w = this.waiter; this.waiter = null; w(false); }
    if (this.onlost) this.onlost();
  }
  async close() {
    this.closed = true;
    try { await this.reader.cancel(); } catch (e) {}
    try { this.reader.releaseLock(); } catch (e) {}
    try { this.writer.releaseLock(); } catch (e) {}
    try { await this.port.close(); } catch (e) {}
  }
  waitData(ms) {               // true when new data arrived, false after ms without data
    if (this.closed) return Promise.resolve(false);
    return new Promise(res => {
      const timer = setTimeout(() => { if (this.waiter === done) this.waiter = null; res(false); }, ms);
      const done = ok => { clearTimeout(timer); res(ok); };
      this.waiter = done;
    });
  }
  async write(s) { await this.writer.write(enc.encode(s)); }

  async readUntil(marker, idle) {
    for (;;) {
      const i = this.q.find(marker);
      if (i >= 0) return this.q.take(i + marker.length);
      if (!await this.waitData(idle)) throw new DeviceError("no answer from device");
    }
  }
  async readExact(n, idle) {
    while (this.q.length < n) if (!await this.waitData(idle)) throw new DeviceError(`screen data incomplete (${this.q.length} of ${n} bytes)`);
    return this.q.take(n);
  }
  async readRLE(npix, idle) {   // unpack "ecap" data -> big endian RGB565 bytes
    const out = new Uint8Array(npix * 2);
    let o = 0, got = 0;
    const q = this.q;
    while (got < npix) {
      const avail = q.length;
      if (avail >= 1) {
        const c = q.data[q.head], need = c & 0x80 ? 3 : 1 + 2 * (c + 1);
        if (avail >= need) {
          const n = c & 0x80 ? (c & 0x7f) + 1 : c + 1;
          if (got + n > npix) throw new DeviceError("screen data damaged");
          if (c & 0x80) {
            const a = q.data[q.head + 1], b = q.data[q.head + 2];
            for (let k = 0; k < n; k++) { out[o++] = a; out[o++] = b; }
          } else { out.set(q.data.subarray(q.head + 1, q.head + need), o); o += 2 * n; }
          q.head += need; got += n;
          continue;
        }
      }
      if (!await this.waitData(idle)) throw new DeviceError(`screen data incomplete (${got} of ${npix} pixels)`);
    }
    return out;
  }
  async drain(quiet = 300, limit = 15000) {
    const end = Date.now() + limit;
    this.q.clear();
    while (Date.now() < end && await this.waitData(quiet)) this.q.clear();
    this.q.clear();
  }
  async sync() {
    await this.drain();
    for (let i = 0; i < 3; i++) {
      await this.write("\r");
      try { await this.readUntil(PROMPT, 2000); await this.drain(50, 1000); return; } catch (e) { await this.drain(); }
    }
    throw new DeviceError("the NanoVNA does not answer");
  }
  async send(cmd) {
    await this.write(cmd + "\r");
    const echo = dec.decode(await this.readUntil(CRLF, 2000));
    if (!echo.includes(cmd)) throw new DeviceError("unexpected echo " + JSON.stringify(echo));
  }
  async command(cmd, idle = 10000) {
    await this.send(cmd);
    const out = await this.readUntil(PROMPT, idle);
    return dec.decode(out.subarray(0, out.length - PROMPT.length)).split(/\r?\n/).filter(l => l.trim());
  }
  async identify() {
    const i = this.info;
    try { const v = await this.command("version"); i.version = (v[0] || "").trim(); } catch (e) {}
    let text = "";
    try {
      const lines = await this.command("info");
      const b = lines.find(l => /^board/i.test(l));
      if (b) i.board = b.split(":").slice(1).join(":").trim();
      text = lines.join(" ");
    } catch (e) {}
    const easy = await this.command("easy");
    const t = easy[0] && easy[0].match(/EasyVNA-TNG (\S+) (\d+) (\d+)/);
    const m = !t && easy[0] && easy[0].match(/EasyVNA (\S+) (\d+) (\d+)/);
    if (t || this.model === "tng") {         // EasyVNA TNG on the NanoVNA-F V2: 480 x 800 portrait
      i.easy = i.ecap = i.tng = true;
      if (t) i.version = t[1];
      const tv = (i.version || "0").split(".").map(Number);
      i.bands = !!t && (tv[0] * 10000 + tv[1] * 100 + (tv[2] || 0)) >= 204;   // "ecapb": the screen in checked bands
      i.width = t ? +t[2] : 480; i.height = t ? +t[3] : 800;
      i.title = `EasyVNA TNG ${i.version}` + (i.board ? ` – ${i.board}` : "");
      if (!t) i.old = true;                  // chosen by hand but the firmware does not say so: 0.2.2 or older
    } else if (this.model === "other320" || this.model === "other480") {
      i.easy = i.ecap = false;
      i.width = this.model === "other480" ? 480 : 320; i.height = this.model === "other480" ? 320 : 240;
      i.title = i.version || i.board || "NanoVNA";
    } else if (m) {
      i.easy = true; i.version = m[1]; i.width = +m[2]; i.height = +m[3];
      const v = i.version.split(".").map(Number);
      i.ecap = (v[0] * 10000 + v[1] * 100 + (v[2] || 0)) >= 601;
      i.title = `EasyVNA ${i.version}` + (i.board ? ` (${i.board})` : "");
    } else {
      const big = this.model === "h4" || (this.model !== "h" && /H4|H 4/.test(text));
      i.width = big ? 480 : 320; i.height = big ? 320 : 240;
      i.title = i.version || i.board || "NanoVNA";
    }
  }
  // screen as RGBA ImageData, or null when unchanged
  async capture() {
    const {width: w, height: h} = this.info;
    if (this.info.nomirror) return null;
    if (this.info.bands) return this.captureBands();
    let raw;
    if (this.info.ecap) {
      await this.send(this.frameNo === null ? "ecap" : "ecap " + this.frameNo);
      const line = dec.decode(await this.readUntil(CRLF, 10000)).trim(), head = line.split(/\s+/);
      if (head.length !== 2 || !/^\d+$/.test(head[0])) {
        if (/^ecap\?/.test(line)) {               // firmware without the screen copy
          this.info.ecap = false; this.info.nomirror = true;
          throw new DeviceError(this.info.tng ? "this EasyVNA TNG firmware has no screen copy yet – please flash 0.2.3 or later (measuring works)"
                                              : "this firmware has no ecap command");
        }
        throw new DeviceError("unexpected answer to ecap: " + JSON.stringify(line.slice(0, 60)));
      }
      if (head[1] === "0") { await this.readUntil(PROMPT, 3000); return null; }
      raw = await this.readRLE(w * h, 3000);
      await this.readUntil(PROMPT, 3000);
      this.frameNo = +head[0];
    } else {
      await this.send("capture");
      raw = await this.readExact(w * h * 2, 3000);
      await this.readUntil(PROMPT, 3000);
    }
    return rgb565ToImage(raw, w, h);
  }
  // EasyVNA TNG 0.2.4+: the screen in bands of rows, each row with its length; a band that does
  // not come through whole is asked for again
  async captureBands() {
    const {width: w, height: h} = this.info, BAND = 100;
    const raw = new Uint8Array(w * h * 2);
    let frame = null;
    for (let y0 = 0; y0 < h; y0 += BAND) {
      const n = Math.min(BAND, h - y0);
      for (let tries = 0; ; tries++) {
        try {
          await this.send(`ecapb ${y0 === 0 && this.frameNo !== null ? this.frameNo : -1} ${y0} ${n}`);
          const line = dec.decode(await this.readUntil(CRLF, 10000)).trim(), head = line.split(/\s+/);
          if (head.length !== 2 || !/^\d+$/.test(head[0])) throw new DeviceError("unexpected answer to ecapb: " + JSON.stringify(line.slice(0, 60)));
          if (head[1] === "0") { await this.readUntil(PROMPT, 3000); return null; }
          if (y0 === 0) frame = +head[0];
          for (let r = 0; r < n; r++) {
            const lb = await this.readExact(2, 3000), len = (lb[0] << 8) | lb[1];
            if (len < 3 || len > w * 3) throw new DeviceError(`screen row ${y0 + r} damaged (length ${len})`);
            const row = await this.readExact(len, 3000);
            if (!unpackRow(row, raw, (y0 + r) * w * 2, w)) throw new DeviceError(`screen row ${y0 + r} damaged`);
          }
          await this.readUntil(PROMPT, 3000);
          break;
        } catch (e) {
          if (!(e instanceof DeviceError) || tries >= 2 || this.closed) throw e;
          await this.sync();                       // throw away what is left, then this band again
        }
      }
    }
    this.frameNo = frame;
    return rgb565ToImage(raw, w, h);
  }
  async tap(x, y, ms) { if (this.info.easy) await this.command(`etap ${x | 0} ${y | 0} ${ms | 0}`); }
  async key(name) { if (this.info.easy) await this.command("ekey " + name); }
  async scan(start, stop, points, s21, progress) {
    let saved = "";
    try { const s = await this.command("sweep"); if (s[0] && s[0].trim().split(/\s+/).length === 3) saved = s[0].trim(); } catch (e) {}
    try {
      return await this.scanRaw(start, stop, points, s21, progress);
    } finally {
      try { if (saved) await this.command("sweep " + saved); await this.command("resume"); } catch (e) {}
    }
  }
  async scanRaw(start, stop, points, s21, progress) {
    const f = [], ar = [], ai = [], br = [], bi = [];
    const mask = s21 ? 7 : 3;
    for (let i = 0; i < points; i += SEGMENT) {
      let i0 = i, i1 = Math.min(points, i + SEGMENT) - 1;
      if (i1 === i0) i0 = i0 - 1;
      const fa = Math.round(start + (stop - start) * i0 / (points - 1));
      const fb = Math.round(start + (stop - start) * i1 / (points - 1));
      const lines = await this.command(`scan ${fa} ${fb} ${i1 - i0 + 1} ${mask}`, 30000);
      for (const ln of lines) {
        const v = ln.trim().split(/\s+/).map(Number);
        if (v.length < 3 || v.some(x => !isFinite(x))) continue;
        if (f.length && v[0] <= f[f.length - 1]) continue;
        f.push(v[0]); ar.push(v[1]); ai.push(v[2]);
        br.push(s21 && v.length >= 5 ? v[3] : 0); bi.push(s21 && v.length >= 5 ? v[4] : 0);
      }
      if (progress) progress(Math.min(points, i + SEGMENT) / points);
    }
    if (!f.length) throw new DeviceError("no measurement data received");
    return mkData(f, ar, ai, br, bi, s21);
  }
}

function mkData(f, ar, ai, br, bi, has21) {
  return {f: Float64Array.from(f), s11r: Float64Array.from(ar), s11i: Float64Array.from(ai),
          s21r: Float64Array.from(br), s21i: Float64Array.from(bi), has21: !!has21};
}
// one PackBits row into out at offset o; false if it does not give exactly w pixels
function unpackRow(d, out, o, w) {
  let i = 0, got = 0;
  while (i < d.length) {
    const c = d[i];
    if (c & 0x80) {
      const n = (c & 0x7f) + 1;
      if (i + 3 > d.length || got + n > w) return false;
      for (let k = 0; k < n; k++) { out[o++] = d[i + 1]; out[o++] = d[i + 2]; }
      i += 3; got += n;
    } else {
      const n = c + 1;
      if (i + 1 + 2 * n > d.length || got + n > w) return false;
      out.set(d.subarray(i + 1, i + 1 + 2 * n), o); o += 2 * n;
      i += 1 + 2 * n; got += n;
    }
  }
  return got === w;
}
function rgb565ToImage(raw, w, h) {
  const img = new ImageData(w, h), p = img.data;
  for (let i = 0, j = 0; i < w * h; i++, j += 4) {
    const v = (raw[2 * i] << 8) | raw[2 * i + 1];
    p[j] = ((v >> 11) & 31) * 255 / 31; p[j + 1] = ((v >> 5) & 63) * 255 / 63; p[j + 2] = (v & 31) * 255 / 31; p[j + 3] = 255;
  }
  return img;
}

// ============================================================================ demo device
const DEMO_DIR = "desktop/easyvna_desktop/demo/";
const DEMO_PAGES = ["menu_swr", "menu_tools", "menu_cable", "menu_extra", "menu_setup"];
const DEMO_TILES = {
  menu_swr: ["single_1", "multi", "ham", "free"], menu_tools: ["bound", "tdr", "rx", "rloss"],
  menu_cable: ["stubt", "clen", "cimp", "closs"], menu_extra: ["smith", "s21", "zabs", "phase"],
  menu_setup: ["calib_1", "memory", "config", "info"],
};
class DemoVNA {
  constructor() {
    this.info = {easy: true, ecap: true, version: "0.6.3", board: "demo", width: 240, height: 320, title: "EasyVNA 0.6.3 (demo device)"};
    this.page = 0; this.screen = "splash"; this.frame = 1; this.sent = 0; this.cache = {};
    this.lock = Promise.resolve(); this.boot = Date.now();
  }
  run(fn) { const p = this.lock.then(fn, fn); this.lock = p.catch(() => {}); return p; }
  async open() { return this.info; }
  async close() {}
  go(s) { if (s !== this.screen) { this.screen = s; this.frame++; } }
  async image(name) {
    if (this.cache[name]) return this.cache[name];
    const im = new Image();
    im.src = DEMO_DIR + name + ".png";
    await im.decode();
    const c = document.createElement("canvas"); c.width = 240; c.height = 320;
    const g = c.getContext("2d"); g.drawImage(im, 0, 0);
    return (this.cache[name] = g.getImageData(0, 0, 240, 320));
  }
  async capture() {
    if (this.screen === "splash" && Date.now() - this.boot > 3000) this.go(DEMO_PAGES[this.page]);
    if (this.sent === this.frame) { await sleep(20); return null; }
    this.sent = this.frame;
    return this.image(this.screen);
  }
  async tap(x, y) {
    if (this.screen === "splash") return this.go(DEMO_PAGES[this.page]);
    if (DEMO_PAGES.includes(this.screen)) {
      if (y >= 270) {
        if (x < 60) this.page = (this.page + 4) % 5; else if (x > 180) this.page = (this.page + 1) % 5;
        this.go(DEMO_PAGES[this.page]);
      } else if (y >= 26) this.go(DEMO_TILES[DEMO_PAGES[this.page]][(y >= 148) * 2 + (x >= 120)]);
    } else if (y >= 270 && x < 80) this.go(DEMO_PAGES[this.page]);
  }
  async key(name) {
    if (name === "back") this.go(DEMO_PAGES[this.page]);
    else if ((name === "left" || name === "right") && DEMO_PAGES.includes(this.screen)) {
      this.page = (this.page + (name === "right" ? 1 : 4)) % 5; this.go(DEMO_PAGES[this.page]);
    }
  }
  async scan(start, stop, points, s21, progress) {
    const f = [], ar = [], ai = [], br = [], bi = [];
    for (let i = 0; i < points; i++) {
      const fr = Math.round(start + (stop - start) * i / (points - 1));
      // 40 m dipole a bit too long, second resonance near 21 MHz
      const [f0, q, r] = fr > 14e6 ? [21.3e6, 14, 95] : [6.96e6, 9, 58];
      const zr = r, zi = 50 * q * (fr / f0 - f0 / fr);
      const dr = zr + 50, d = dr * dr + zi * zi;
      let gr = ((zr - 50) * dr + zi * zi) / d, gi = (zi * dr - (zr - 50) * zi) / d;
      const ph = -2 * Math.PI * fr * 2e-10, c = Math.cos(ph), s = Math.sin(ph);
      [gr, gi] = [gr * c - gi * s + (Math.random() - 0.5) * 0.004, gr * s + gi * c + (Math.random() - 0.5) * 0.004];
      f.push(fr); ar.push(gr); ai.push(gi);
      const x = fr / 30e6, dd = 1 + x * x;           // low pass on port 2
      br.push(0.9 / dd); bi.push(-0.9 * x / dd);
      if (progress && i % SEGMENT === 0) progress(i / points);
    }
    await sleep(Math.min(1500, points * 2));
    if (progress) progress(1);
    return mkData(f, ar, ai, br, bi, s21);
  }
}

// ============================================================================ charts
const COL = {or: "#ff9a1f", cy: "#3fc6ff", grid: "#2b2b2b", axis: "#9a9a9a", ref: "#8a8a8a", bg: "#101010"};
function niceTicks(lo, hi, n = 6) {
  if (!(hi > lo)) { hi = lo + 1; }
  const raw = (hi - lo) / n, p = Math.pow(10, Math.floor(Math.log10(raw)));
  const step = [1, 2, 2.5, 5, 10].map(m => m * p).find(s => s >= raw) || 10 * p;
  const out = [];
  for (let v = Math.ceil(lo / step) * step; v <= hi + step * 1e-9; v += step) out.push(+v.toPrecision(12));
  return out;
}
function fmtTick(v) { const a = Math.abs(v); return a >= 1e4 || (a < 1e-2 && a) ? v.toExponential(1) : +v.toPrecision(6) + ""; }

class Chart {
  constructor(canvas, onMarker) {
    this.c = canvas; this.onMarker = onMarker; this.series = []; this.refs = []; this.marker = null; this.band = null;
    this.ylabel = ""; this.yfix = null;
    canvas.addEventListener("pointerdown", e => this.click(e));
    new ResizeObserver(() => this.draw()).observe(canvas);
  }
  set(opts) { Object.assign(this, opts); this.draw(); }
  geom() {
    const r = this.c.getBoundingClientRect(), dpr = window.devicePixelRatio || 1;
    return {W: r.width, H: r.height, dpr, L: 62, R: 14, T: 30, B: 40};
  }
  click(e) {
    if (!this.series.length || !this.series[0].x.length) return;
    const g = this.geom(), r = this.c.getBoundingClientRect(), x = e.clientX - r.left;
    if (x < g.L || x > g.W - g.R) return;
    const xs = this.series[0].x, x0 = xs[0], x1 = xs[xs.length - 1];
    this.onMarker((x0 + (x - g.L) / (g.W - g.L - g.R) * (x1 - x0)) * 1e6);
    const move = ev => { const xx = ev.clientX - r.left; this.onMarker((x0 + Math.min(Math.max(xx - g.L, 0), g.W - g.L - g.R) / (g.W - g.L - g.R) * (x1 - x0)) * 1e6); };
    const up = () => { window.removeEventListener("pointermove", move); window.removeEventListener("pointerup", up); };
    window.addEventListener("pointermove", move); window.addEventListener("pointerup", up);
  }
  draw() {
    const g = this.geom(), c = this.c;
    if (!g.W || !g.H) return;
    c.width = Math.round(g.W * g.dpr); c.height = Math.round(g.H * g.dpr);
    const x = c.getContext("2d");
    x.setTransform(g.dpr, 0, 0, g.dpr, 0, 0);
    x.fillStyle = COL.bg; x.fillRect(0, 0, g.W, g.H);
    const pw = g.W - g.L - g.R, ph = g.H - g.T - g.B;
    if (!this.series.length || !this.series[0].x.length) {
      x.fillStyle = "#777"; x.font = "14px system-ui"; x.textAlign = "center";
      x.fillText("no data – press Sweep", g.W / 2, g.H / 2); return;
    }
    const xs = this.series[0].x, x0 = xs[0], x1 = xs[xs.length - 1];
    let y0 = Infinity, y1 = -Infinity;
    for (const s of this.series.concat(this.refs)) for (const v of s.y) if (isFinite(v)) { if (v < y0) y0 = v; if (v > y1) y1 = v; }
    if (this.yfix) [y0, y1] = this.yfix(y0, y1);
    if (!(y1 > y0)) { y0 -= 1; y1 += 1; }
    const pad = (y1 - y0) * 0.05; if (!this.yfix) { y0 -= pad; y1 += pad; }
    const X = v => g.L + (v - x0) / (x1 - x0 || 1) * pw, Y = v => g.T + (1 - (v - y0) / (y1 - y0)) * ph;
    // band
    if (this.band) {
      const a = Math.max(X(this.band[0] / 1e6), g.L), b = Math.min(X(this.band[1] / 1e6), g.L + pw);
      if (b > a) { x.fillStyle = "rgba(255,154,31,0.10)"; x.fillRect(a, g.T, b - a, ph); }
    }
    // grid and ticks
    x.font = "11px system-ui"; x.lineWidth = 1;
    x.fillStyle = COL.axis; x.strokeStyle = COL.grid;
    x.textAlign = "center"; x.textBaseline = "top";
    for (const v of niceTicks(x0, x1, Math.max(3, pw / 90))) {
      const px = Math.round(X(v)) + 0.5; x.beginPath(); x.moveTo(px, g.T); x.lineTo(px, g.T + ph); x.stroke();
      x.fillText(fmtTick(v), px, g.T + ph + 6);
    }
    x.textAlign = "right"; x.textBaseline = "middle";
    for (const v of niceTicks(y0, y1, Math.max(3, ph / 50))) {
      const py = Math.round(Y(v)) + 0.5; x.beginPath(); x.moveTo(g.L, py); x.lineTo(g.L + pw, py); x.stroke();
      x.fillText(fmtTick(v), g.L - 6, py);
    }
    x.strokeStyle = "#555"; x.strokeRect(g.L + 0.5, g.T + 0.5, pw, ph);
    x.textAlign = "center"; x.textBaseline = "bottom"; x.fillText("MHz", g.L + pw / 2, g.H - 2);
    x.save(); x.translate(12, g.T + ph / 2); x.rotate(-Math.PI / 2); x.textBaseline = "middle"; x.fillText(this.ylabel, 0, 0); x.restore();
    // traces
    x.save(); x.beginPath(); x.rect(g.L, g.T, pw, ph); x.clip();
    const line = (s, color, w, dash) => {
      x.strokeStyle = color; x.lineWidth = w; x.setLineDash(dash || []); x.beginPath();
      for (let i = 0; i < s.x.length; i++) { const px = X(s.x[i]), py = Y(s.y[i]); i ? x.lineTo(px, py) : x.moveTo(px, py); }
      x.stroke(); x.setLineDash([]);
    };
    for (const s of this.refs) line(s, COL.ref, 1, [5, 4]);
    for (const s of this.series) line(s, s.color, 2);
    if (this.marker !== null) {
      const px = X(this.marker / 1e6);
      x.strokeStyle = "#fff"; x.lineWidth = 1; x.beginPath(); x.moveTo(px, g.T); x.lineTo(px, g.T + ph); x.stroke();
    }
    x.restore();
    // legend
    let lx = g.L + pw - 6; x.textAlign = "right"; x.textBaseline = "middle"; x.font = "12px system-ui";
    for (const s of this.series.slice().reverse()) {
      const w = x.measureText(s.name).width;
      x.fillStyle = "#ddd"; x.fillText(s.name, lx, g.T - 14);
      x.fillStyle = s.color; x.fillRect(lx - w - 18, g.T - 15, 12, 3); lx -= w + 30;
    }
  }
}

class SmithChart {
  constructor(canvas) { this.c = canvas; this.tr = null; this.ref = null; this.dot = null; new ResizeObserver(() => this.draw()).observe(canvas); }
  set(o) { Object.assign(this, o); this.draw(); }
  draw() {
    const c = this.c, r = c.getBoundingClientRect(), dpr = window.devicePixelRatio || 1;
    if (!r.width || !r.height) return;
    c.width = Math.round(r.width * dpr); c.height = Math.round(r.height * dpr);
    const x = c.getContext("2d"); x.setTransform(dpr, 0, 0, dpr, 0, 0);
    x.fillStyle = COL.bg; x.fillRect(0, 0, r.width, r.height);
    const R = Math.min(r.width, r.height) / 2 - 16, cx = r.width / 2, cy = r.height / 2;
    const P = (gr, gi) => [cx + gr * R, cy - gi * R];
    x.save(); x.beginPath(); x.arc(cx, cy, R, 0, 2 * Math.PI); x.clip();
    x.strokeStyle = "#353535"; x.lineWidth = 1;
    for (const rr of [0.2, 0.5, 1, 2, 5]) { x.beginPath(); x.arc(cx + R * rr / (1 + rr), cy, R / (1 + rr), 0, 2 * Math.PI); x.stroke(); }
    for (const xx of [0.2, 0.5, 1, 2, 5]) for (const s of [1, -1]) { x.beginPath(); x.arc(cx + R, cy - s * R / xx, R / xx, 0, 2 * Math.PI); x.stroke(); }
    x.beginPath(); x.moveTo(cx - R, cy); x.lineTo(cx + R, cy); x.stroke();
    const trace = (d, color, w, dash) => {
      if (!d) return;
      x.strokeStyle = color; x.lineWidth = w; x.setLineDash(dash || []); x.beginPath();
      for (let i = 0; i < d.f.length; i++) { const [px, py] = P(d.s11r[i], d.s11i[i]); i ? x.lineTo(px, py) : x.moveTo(px, py); }
      x.stroke(); x.setLineDash([]);
    };
    x.restore();
    x.strokeStyle = "#777"; x.lineWidth = 1.5; x.beginPath(); x.arc(cx, cy, R, 0, 2 * Math.PI); x.stroke();
    trace(this.ref, COL.ref, 1, [5, 4]);
    trace(this.tr, COL.or, 2);
    if (this.dot) { const [px, py] = P(this.dot[0], this.dot[1]); x.fillStyle = "#fff"; x.strokeStyle = COL.or; x.lineWidth = 2; x.beginPath(); x.arc(px, py, 5, 0, 2 * Math.PI); x.fill(); x.stroke(); }
  }
}

// ============================================================================ app
const app = {dev: null, data: null, ref: null, marker: null, running: false, cont: false, mirrorBusy: false, frames: []};
const st = (k, d) => { try { const v = localStorage.getItem("evna-" + k); return v === null ? d : v; } catch (e) { return d; } };
const sv = (k, v) => { try { localStorage.setItem("evna-" + k, v); } catch (e) {} };

const CHARTS = [
  {id: "swr", name: "SWR", ylabel: "SWR", series: [["SWR", COL.or, (d, i) => swr(d.s11r[i], d.s11i[i])]],
   yfix: (a, b) => [1, Math.min(Math.max(b, 2), 10)]},
  {id: "rl", name: "Return loss", ylabel: "dB", series: [["Return loss", COL.or, (d, i) => rloss(d.s11r[i], d.s11i[i])]]},
  {id: "rx", name: "R + jX", ylabel: "Ω", series: [["R", COL.or, (d, i) => zOf(d.s11r[i], d.s11i[i])[0]],
                                                     ["X", COL.cy, (d, i) => zOf(d.s11r[i], d.s11i[i])[1]]]},
  {id: "z", name: "|Z|", ylabel: "Ω", series: [["|Z|", COL.or, (d, i) => Math.hypot(...zOf(d.s11r[i], d.s11i[i]))]]},
  {id: "phase", name: "Phase", ylabel: "°", series: [["Phase S11", COL.or, (d, i) => phaseDeg(d.s11r[i], d.s11i[i])]]},
  {id: "smith", name: "Smith"},
  {id: "s21", name: "S21", ylabel: "dB", series: [["S21 gain", COL.or, (d, i) => gainDb(d.s21r[i], d.s21i[i])]]},
];
let chartObjs = {};

function appStatus(msg, cls) { const s = $("a-status"); s.removeAttribute("data-t"); s.textContent = msg; s.className = "a-status " + (cls || ""); }

function appInit() {
  // ---------- connect bar
  $("a-connect").onclick = () => app.dev ? disconnect() : connectSerial();
  $("a-demo").onclick = () => app.dev ? null : connectDev(new DemoVNA());
  const ms = $("a-model"); ms.value = st("model", "auto"); if (!ms.value) ms.value = "auto";
  ms.onchange = () => { sv("model", ms.value); if (app.dev && !(app.dev instanceof DemoVNA)) appStatus("Device type changed: disconnect and connect again to use it."); };
  if (!("serial" in navigator)) { $("a-noserial").hidden = false; $("a-connect").disabled = true; }
  else navigator.serial.addEventListener("disconnect", () => { if (app.dev && !(app.dev instanceof DemoVNA)) lost("USB disconnected"); });
  // ---------- sub tabs
  document.querySelectorAll(".subtab").forEach(b => b.onclick = () => subTab(b.dataset.s));
  subTab(st("sub", "mirror"));
  // ---------- mirror
  const z = $("a-zoom"); z.value = st("zoom", "2"); z.onchange = () => { sv("zoom", z.value); sizeScreen(); };
  $("a-live").checked = true;
  $("a-live").onchange = () => scheduleFrame(50);
  $("a-save").onclick = saveScreen; $("a-copy").onclick = copyScreen;
  document.querySelectorAll("[data-key]").forEach(b => b.onclick = () => sendKey(b.dataset.key));
  const cv = $("a-screen");
  cv.addEventListener("pointerdown", e => {
    if (!app.dev || !app.dev.info.easy) return;
    e.preventDefault(); cv.setPointerCapture(e.pointerId);
    app.press = {t: performance.now(), ...devXY(e)};
    ring(e, true);
  });
  cv.addEventListener("pointerup", e => {
    if (!app.press) return;
    const p = app.press; app.press = null; ring(e, false);
    const ms = Math.max(60, Math.min(6000, performance.now() - p.t));
    if (p.x >= 0) devCall(d => d.tap(p.x, p.y, ms));
  });
  cv.addEventListener("wheel", e => { if (app.dev && app.dev.info.easy) { e.preventDefault(); sendKey(e.deltaY < 0 ? "plus" : "minus"); } }, {passive: false});
  document.addEventListener("keydown", e => {
    if (currentTab() !== "app" || $("p-mirror").hidden || /INPUT|SELECT|TEXTAREA/.test(document.activeElement.tagName)) return;
    const k = {ArrowLeft: "left", ArrowRight: "right", ArrowUp: "plus", ArrowDown: "minus", "+": "plus", "-": "minus",
               Enter: "ok", " ": "ok", Escape: "back", Backspace: "back"}[e.key];
    if (k && app.dev && app.dev.info.easy) { e.preventDefault(); sendKey(k); }
  });
  sizeScreen();
  blankScreen("connect a NanoVNA");
  // ---------- measure
  const bandSel = $("m-band");
  bandSel.add(new Option("Custom", "Custom"));
  for (const [n] of HAM_BANDS) bandSel.add(new Option(n, n));
  $("m-start").value = st("start", "1M"); $("m-stop").value = st("stop", "30M");
  $("m-points").value = st("points", "201"); $("m-s21").checked = st("s21", "0") === "1";
  bandSel.value = st("band", "Custom");
  bandSel.onchange = () => {
    sv("band", bandSel.value);
    if (bandSel.value !== "Custom") { const [a, b] = bandRange(bandSel.value); $("m-start").value = fmtFreq(a).replace(" ", ""); $("m-stop").value = fmtFreq(b).replace(" ", ""); }
    redraw();
  };
  for (const id of ["m-start", "m-stop"]) $(id).onchange = () => { if (bandSel.value !== "Custom") { bandSel.value = "Custom"; sv("band", "Custom"); redraw(); } };
  $("m-sweep").onclick = () => sweep();
  $("m-cont").onclick = () => { app.cont = !app.cont; $("m-cont").classList.toggle("on", app.cont); if (app.cont) sweep(); };
  $("m-min").onclick = markerToMin; $("m-off").onclick = () => setMarker(null);
  $("m-keep").onclick = () => { if (app.data) { app.ref = app.data; redraw(); } };
  $("m-clear").onclick = () => { app.ref = null; redraw(); };
  for (const [id, fn] of [["m-s1p", () => save("s1p")], ["m-s2p", () => save("s2p")], ["m-csv", () => save("csv")], ["m-png", saveChart]]) $(id).onclick = fn;
  $("m-open").onclick = () => $("m-file").click();
  $("m-file").onchange = openFile;
  const tabs = $("m-charts");
  for (const c of CHARTS) {
    const b = document.createElement("button"); b.textContent = c.name; b.dataset.c = c.id; b.onclick = () => chartTab(c.id); tabs.appendChild(b);
  }
  chartObjs.smith = new SmithChart($("m-canvas-smith"));
  chartObjs.xy = new Chart($("m-canvas-xy"), f => setMarker(f));
  chartTab(st("chart", "swr"));
  setConnected(false);
}

function currentTab() { return (location.hash || "#home").slice(1); }
function subTab(s) {
  sv("sub", s);
  document.querySelectorAll(".subtab").forEach(b => b.classList.toggle("on", b.dataset.s === s));
  $("p-mirror").hidden = s !== "mirror"; $("p-measure").hidden = s !== "measure";
  if (s === "mirror") scheduleFrame(50); else redraw();
}
function chartTab(id) {
  sv("chart", id); app.chart = id;
  document.querySelectorAll("#m-charts button").forEach(b => b.classList.toggle("on", b.dataset.c === id));
  $("m-canvas-xy").hidden = id === "smith"; $("m-canvas-smith").hidden = id !== "smith";
  redraw();
}

// ---------------------------------------------------------------- connection
async function connectSerial() {
  let port;
  try { port = await navigator.serial.requestPort({filters: [{usbVendorId: 0x0483, usbProductId: 0x5740}]}); }
  catch (e) { return; }                                   // chooser closed
  const dev = new NanoVNA(port);
  dev.model = $("a-model").value;
  connectDev(dev);
}
async function connectDev(dev) {
  $("a-connect").disabled = $("a-demo").disabled = true;
  appStatus("Connecting …");
  try {
    await dev.open();
  } catch (e) {
    try { await dev.close(); } catch (e2) {}
    appStatus("No connection: " + (e.message || e) + " – is the device on, not in DFU mode, and no other program using it?", "err");
    $("a-connect").disabled = !("serial" in navigator); $("a-demo").disabled = false;
    return;
  }
  app.dev = dev;
  dev.onlost = () => lost("connection lost");
  setConnected(true);
  if (dev.info.tng && dev.info.old)
    appStatus("Connected as EasyVNA TNG, but the firmware does not report itself: screen mirror and remote control need EasyVNA TNG 0.2.3 or later. Measuring works.", "err");
  else appStatus(dev.info.easy ? "Connected: " + dev.info.title + (dev.info.tng ? (dev.info.bands ? " · screen in checked bands" : " · firmware without checked screen bands: please flash 0.2.4") : "") + " · Web App " + WEBAPP_VERSION
                          : "Connected. This firmware is not EasyVNA 0.6.3+: screen only, no remote control.", dev.info.easy ? "ok" : "");
  scheduleFrame(200);
}
async function disconnect() {
  const d = app.dev; app.dev = null; app.cont = false; $("m-cont").classList.remove("on");
  setConnected(false);
  if (d) await d.close();
  appStatus("Disconnected");
}
function lost(why) {
  if (!app.dev) return;
  const d = app.dev; app.dev = null; app.cont = false; $("m-cont").classList.remove("on");
  setConnected(false); d.close();
  appStatus("Connection lost: " + why + ". Connect again.", "err");
}
function setConnected(on) {
  $("a-connect").textContent = on ? "Disconnect" : "Connect";
  $("a-connect").disabled = !on && !("serial" in navigator);
  $("a-demo").disabled = on;
  $("a-device").textContent = on ? app.dev.info.title : "not connected";
  const remote = on && app.dev.info.easy;
  document.querySelectorAll("[data-key]").forEach(b => b.disabled = !remote);
  $("a-screen").classList.toggle("remote", remote);
  // EasyVNA TNG has three keys: left, middle (short / long) and right
  const tng = on && app.dev.info.tng;
  const lab = tng ? {left: "◀", ok: "MIDDLE", right: "▶", back: "MIDDLE LONG"} : {left: "◀", ok: "OK", right: "▶", back: "BACK"};
  document.querySelectorAll("[data-key]").forEach(b => {
    const k = b.dataset.key;
    if (lab[k]) b.textContent = lab[k];
    b.hidden = tng && (k === "minus" || k === "plus");
  });
  $("a-keys-h").textContent = tng ? "Device keys" : "Stick keys";
  $("a-keys-p").innerHTML = tng ? "Click = tap, hold = press and hold (2 s = favourite).<br>Keys: arrows, Enter = middle, Esc = middle long (main menu)"
                                : "Click = tap, hold = press and hold, wheel = + / −.<br>Keys: arrows, Enter = OK, Esc = BACK";
  if (tng && +$("a-zoom").value > 1) $("a-zoom").value = "1";   // 480 x 800 is big enough at 1×
  $("m-sweep").disabled = !on || app.running; $("m-cont").disabled = !on;
  if (!on) { app.running = false; $("m-bar").style.width = "0"; }
  if (on) sizeScreen();
}
async function devCall(fn) {
  const d = app.dev;
  if (!d) return;
  try { return await d.run(() => fn(d)); }
  catch (e) {
    if (e instanceof DeviceError) {
      appStatus(String(e.message), "err");
      try { await d.run(() => d.sync && d.sync()); } catch (e2) { lost(e2.message); }
    } else lost(e.message || String(e));
  }
}
const sendKey = k => devCall(d => d.key(k));

// ---------------------------------------------------------------- mirror
function sizeScreen() {
  const z = +$("a-zoom").value, i = app.dev ? app.dev.info : {width: 240, height: 320};
  const cv = $("a-screen");
  if (cv.width !== i.width || cv.height !== i.height) { cv.width = i.width; cv.height = i.height; blankScreen(""); }
  cv.style.width = i.width * z + "px"; cv.style.height = i.height * z + "px";
}
function blankScreen(text) {
  const cv = $("a-screen"), g = cv.getContext("2d");
  g.fillStyle = "#000"; g.fillRect(0, 0, cv.width, cv.height);
  if (text) { g.fillStyle = "#888"; g.font = "13px system-ui"; g.textAlign = "center"; g.fillText(text, cv.width / 2, cv.height / 2); }
}
function devXY(e) {
  const cv = $("a-screen"), r = cv.getBoundingClientRect();
  const x = Math.floor((e.clientX - r.left) / r.width * cv.width), y = Math.floor((e.clientY - r.top) / r.height * cv.height);
  return x >= 0 && y >= 0 && x < cv.width && y < cv.height ? {x, y} : {x: -1, y: -1};
}
function ring(e, on) {
  const el = $("a-ring"), box = $("a-screenbox").getBoundingClientRect();
  if (on) {
    el.style.left = (e.clientX - box.left) + "px"; el.style.top = (e.clientY - box.top) + "px";
    el.className = "ring hold";
  } else { el.className = "ring fade"; }
}
function scheduleFrame(ms) {
  clearTimeout(app.ftimer);
  app.ftimer = setTimeout(mirrorTick, ms);
}
async function mirrorTick() {
  if (!app.dev || !$("a-live").checked) return;
  if (currentTab() !== "app" || $("p-mirror").hidden || document.hidden) return scheduleFrame(500);
  if (app.mirrorBusy) return scheduleFrame(100);
  app.mirrorBusy = true;
  let next = 1000;
  try {
    const dev = app.dev;
    const img = await dev.run(() => dev.capture());
    if (img) {
      $("a-screen").getContext("2d").putImageData(img, 0, 0); next = 350;
      const now = performance.now(); app.frames = app.frames.filter(t0 => now - t0 < 2000).concat(now);
      if (app.frames.length > 1) $("a-fps").textContent = ((app.frames.length - 1) * 1000 / (app.frames.at(-1) - app.frames[0])).toFixed(1) + " pictures/s";
    } else next = 150;
  } catch (e) {
    if (e instanceof DeviceError && app.dev) {
      appStatus("Screen: " + e.message + " – " + app.dev.info.title, "err");
      try { await app.dev.run(() => app.dev.sync()); } catch (e2) { lost(e2.message); }
    } else lost(e.message || String(e));
  }
  app.mirrorBusy = false;
  if (app.dev) scheduleFrame(next);
}
function scaledScreen() {
  const cv = $("a-screen"), z = +$("a-zoom").value, c = document.createElement("canvas");
  c.width = cv.width * z; c.height = cv.height * z;
  const g = c.getContext("2d"); g.imageSmoothingEnabled = false; g.drawImage(cv, 0, 0, c.width, c.height);
  return c;
}
const stamp = () => new Date().toISOString().replace(/[-:]/g, "").replace("T", "_").slice(0, 15);
function download(blob, name) { const a = document.createElement("a"); a.href = URL.createObjectURL(blob); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000); }
function saveScreen() { scaledScreen().toBlob(b => download(b, `EasyVNA_${stamp()}.png`)); }
function copyScreen() {
  scaledScreen().toBlob(async b => {
    try { await navigator.clipboard.write([new ClipboardItem({"image/png": b})]); appStatus("Screen copied to the clipboard", "ok"); }
    catch (e) { appStatus("Copy not allowed by the browser: " + e.message, "err"); }
  });
}

// ---------------------------------------------------------------- measure
async function sweep() {
  if (!app.dev || app.running) return;
  let a, b;
  try { a = parseFreq($("m-start").value); b = parseFreq($("m-stop").value); }
  catch (e) { appStatus("Start/stop frequency not understood. Examples: 7.1M  7100k  145M", "err"); app.cont = false; $("m-cont").classList.remove("on"); return; }
  if (!(a >= 1000 && a < b && b <= 6e9)) { appStatus("Start must be lower than stop.", "err"); app.cont = false; $("m-cont").classList.remove("on"); return; }
  const pts = Math.max(11, Math.min(2001, parseInt($("m-points").value) || 201));
  $("m-points").value = pts;
  sv("start", $("m-start").value); sv("stop", $("m-stop").value); sv("points", pts); sv("s21", $("m-s21").checked ? "1" : "0");
  app.running = true; $("m-sweep").disabled = true; $("m-bar").style.width = "0";
  const dev = app.dev;
  try {
    const d = await dev.run(() => dev.scan(a, b, pts, $("m-s21").checked, p => { $("m-bar").style.width = (p * 100).toFixed(0) + "%"; }));
    showData(d);
  } catch (e) {
    app.cont = false; $("m-cont").classList.remove("on");
    if (e instanceof DeviceError) { appStatus("Sweep failed: " + e.message, "err"); try { await dev.run(() => dev.sync && dev.sync()); } catch (e2) { lost(e2.message); } }
    else lost(e.message || String(e));
  }
  app.running = false; $("m-sweep").disabled = !app.dev;
  if (app.cont && app.dev) setTimeout(sweep, 10);
}
function showData(d) {
  const first = !app.data;
  app.data = d;
  if (first || app.marker === null || app.marker < d.f[0] || app.marker > d.f[d.f.length - 1]) app.marker = d.f[minIndex(d)];
  setMarker(app.marker);
  summary();
}
function markerToMin() { if (app.data) setMarker(app.data.f[minIndex(app.data)]); }
function setMarker(freq) {
  const d = app.data;
  if (!d || freq === null) { app.marker = null; $("m-readout").innerHTML = "–"; redraw(); return; }
  let i = 0, best = Infinity;
  for (let k = 0; k < d.f.length; k++) { const v = Math.abs(d.f[k] - freq); if (v < best) { best = v; i = k; } }
  app.marker = d.f[i]; app.mi = i;
  const gr = d.s11r[i], gi = d.s11i[i], [zr, zi] = zOf(gr, gi);
  const rows = [["Frequency", fmtFreq(d.f[i])], ["SWR", swr(gr, gi).toFixed(3)], ["Return loss", rloss(gr, gi).toFixed(2) + " dB"],
    ["Z", `${zr.toFixed(2)} ${zi >= 0 ? "+" : "−"} j${Math.abs(zi).toFixed(2)} Ω`], ["|Z|", Math.hypot(zr, zi).toFixed(2) + " Ω"],
    [zi ? "L / C" : "", lcText(zi, d.f[i])], ["Phase", phaseDeg(gr, gi).toFixed(1) + "°"], ["|Γ|", absG(gr, gi).toFixed(4)]];
  if (d.has21) rows.push(["S21", `${gainDb(d.s21r[i], d.s21i[i]).toFixed(2)} dB  ${phaseDeg(d.s21r[i], d.s21i[i]).toFixed(1)}°`]);
  $("m-readout").innerHTML = "<table>" + rows.filter(r => r[0]).map(([k, v]) => `<tr><td>${k}</td><td><b>${v}</b></td></tr>`).join("") + "</table>";
  redraw();
}
function summary() {
  const d = app.data, i = minIndex(d), out = [];
  out.push(`Minimum SWR <b>${swr(d.s11r[i], d.s11i[i]).toFixed(2)}</b> at <b>${fmtFreq(d.f[i])}</b>`);
  const bw = bandwidth(d);
  if (bw) out.push(`SWR &lt; 2: ${fmtFreq(bw[0])} … ${fmtFreq(bw[1])} (${fmtSI(bw[1] - bw[0], "Hz", 3)})`);
  const h = antennaHint($("m-band").value, d);
  if (h) out.push(`<span class="${h[1] ? "good" : "hint"}"><b>Antenna: ${h[0]}</b></span>`);
  out.push(`<span class="mut">${d.f.length} points, ${new Date().toLocaleTimeString()}</span>`);
  $("m-summary").innerHTML = out.join("<br>");
}
function redraw() {
  const d = app.data, id = app.chart || "swr", c = CHARTS.find(c => c.id === id);
  if (id === "smith") {
    chartObjs.smith.set({tr: d, ref: app.ref, dot: d && app.marker !== null ? [d.s11r[app.mi], d.s11i[app.mi]] : null});
    return;
  }
  if (!chartObjs.xy) return;
  const mk = dd => c.series.map(([name, color, fn]) => ({name, color, x: Array.from(dd.f, v => v / 1e6), y: Array.from(dd.f, (_, i) => fn(dd, i))}));
  const b = band($("m-band").value);
  chartObjs.xy.set({series: d ? mk(d) : [], refs: app.ref ? mk(app.ref) : [], ylabel: c.ylabel, yfix: c.yfix || null,
                    marker: d ? app.marker : null, band: b ? [b[1], b[2]] : null});
}

// ---------------------------------------------------------------- files
function header(kind) { return `! EasyVNA Web App ${kind}  ${new Date().toISOString()}\n`; }
function save(kind) {
  const d = app.data;
  if (!d) { appStatus("Nothing measured yet.", "err"); return; }
  const g = v => (+v).toPrecision(9).replace(/\.?0+(e|$)/, "$1");
  let s = "";
  if (kind === "s1p") {
    s = header("S1P") + "# Hz S RI R 50\n";
    for (let i = 0; i < d.f.length; i++) s += `${d.f[i].toFixed(0)} ${g(d.s11r[i])} ${g(d.s11i[i])}\n`;
  } else if (kind === "s2p") {
    s = header("S2P") + "# Hz S RI R 50\n";
    for (let i = 0; i < d.f.length; i++)   // NanoVNA measures S11 and S21 only: S12 = S21, S22 = 0
      s += `${d.f[i].toFixed(0)} ${g(d.s11r[i])} ${g(d.s11i[i])} ${g(d.s21r[i])} ${g(d.s21i[i])} ${g(d.s21r[i])} ${g(d.s21i[i])} 0 0\n`;
  } else {
    s = "freq_hz;s11_re;s11_im;swr;return_loss_db;r_ohm;x_ohm;z_abs_ohm;phase_deg;s21_re;s21_im;s21_db\n";
    for (let i = 0; i < d.f.length; i++) {
      const [zr, zi] = zOf(d.s11r[i], d.s11i[i]);
      s += [d.f[i], d.s11r[i], d.s11i[i], swr(d.s11r[i], d.s11i[i]), rloss(d.s11r[i], d.s11i[i]), zr, zi, Math.hypot(zr, zi),
            phaseDeg(d.s11r[i], d.s11i[i]), d.s21r[i], d.s21i[i], gainDb(d.s21r[i], d.s21i[i])].map(v => +(+v).toPrecision(6)).join(";") + "\n";
    }
  }
  download(new Blob([s], {type: "text/plain"}), `EasyVNA_${stamp()}.${kind}`);
}
async function openFile() {
  const file = $("m-file").files[0];
  if (!file) return;
  $("m-file").value = "";
  try {
    const text = await file.text();
    let unit = 1, fmt = "MA";
    const mult = {hz: 1, khz: 1e3, mhz: 1e6, ghz: 1e9};
    const f = [], ar = [], ai = [], br = [], bi = [];
    let two = false;
    const cp = (a, b) => fmt === "RI" ? [a, b] : (m => [m * Math.cos(b * Math.PI / 180), m * Math.sin(b * Math.PI / 180)])(fmt === "DB" ? Math.pow(10, a / 20) : a);
    for (let ln of text.split(/\r?\n/)) {
      ln = ln.split("!")[0].trim();
      if (!ln) continue;
      if (ln.startsWith("#")) {
        for (const tok of ln.slice(1).toLowerCase().split(/\s+/)) { if (tok in mult) unit = mult[tok]; else if (["ri", "ma", "db"].includes(tok)) fmt = tok.toUpperCase(); }
        continue;
      }
      const v = ln.split(/\s+/).map(Number);
      if (v.length < 3 || v.some(x => !isFinite(x))) continue;
      f.push(v[0] * unit);
      const a = cp(v[1], v[2]); ar.push(a[0]); ai.push(a[1]);
      if (v.length >= 5) { two = true; const b = cp(v[3], v[4]); br.push(b[0]); bi.push(b[1]); } else { br.push(0); bi.push(0); }
    }
    if (f.length < 2) throw new Error("no data");
    $("m-band").value = "Custom"; sv("band", "Custom");
    $("m-start").value = fmtFreq(f[0]).replace(" ", ""); $("m-stop").value = fmtFreq(f[f.length - 1]).replace(" ", "");
    app.marker = null; app.data = null;
    showData(mkData(f, ar, ai, br, bi, two));
    appStatus("Opened " + file.name, "ok");
  } catch (e) { appStatus("Could not read the file: " + e.message, "err"); }
}
function saveChart() {
  const id = app.chart, c = $(id === "smith" ? "m-canvas-smith" : "m-canvas-xy");
  c.toBlob(b => download(b, `EasyVNA_${CHARTS.find(x => x.id === id).name.replace(/[^A-Za-z0-9]/g, "")}_${stamp()}.png`));
}
