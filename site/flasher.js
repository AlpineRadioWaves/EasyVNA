// EasyVNA web flasher (WebUSB DFU, uses flasher/dfu.js and flasher/dfuse.js from webdfu, ISC)
"use strict";
let manifest = null;

function flasherApplyLang() {
  const x = manifest && manifest.files.XP, x4 = manifest && manifest.files.XP_H4;
  if (x) $("fw-XP").textContent = `EasyVNA XP – ${t("fw_xp_auto")} – ${x.file}` + (x4 ? ` / ${x4.file}` : "");
  if (manifest) $("version").textContent = t("version", "Classic " + manifest.version + (manifest.files.XP ? " · XP " + manifest.files.XP.version : ""));
  if (manifest && manifest.files.TNG) $("tng-version").textContent = "EasyVNA TNG " + manifest.files.TNG.version + " – " + manifest.files.TNG.file;
}

function log(msg) { const l = $("log"); l.textContent += msg + "\n"; l.scrollTop = l.scrollHeight; }
function status(msg, cls) { const s = $("status"); s.textContent = msg; s.className = cls || ""; }
function progress(done, total) { $("bar").style.width = (total ? 100 * done / total : 0).toFixed(1) + "%"; }

async function loadManifest() {
  try {
    const r = await fetch("firmware/firmware.json", {cache: "no-store"});
    manifest = await r.json();
    for (const k of ["H", "H4"]) {
      const f = manifest.files[k];
      $("fw-" + k).textContent = `EasyVNA Classic – ${f.name} (${f.cpu}) – ${f.file}`;
    }
    const x = manifest.files.XP, x4 = manifest.files.XP_H4;
    if (x) {
      $("xp-dl").href = "firmware/" + x.file;
      $("xp-version").textContent = `EasyVNA XP ${x.version} – ${x.file}` + (x4 ? `, ${x4.file}` : "");
      $("hm-xp-version").textContent = (x4 ? "NanoVNA-H & H4" : x.name) + ` · ${x.version}`;
      if (x4) $("xp-dl-h4").href = "firmware/" + x4.file; else $("xp-dl-h4").hidden = true;
    } else document.querySelector("input[name=fw][value=XP]").parentElement.hidden = true;
  } catch (e) { log("firmware.json: " + e); }
  applyLang();
}

// DFU functional descriptor (from webdfu dfu-util.js)
async function dfuProperties(device) {
  const data = await device.readConfigurationDescriptor(0);
  const conf = dfu.parseConfigurationDescriptor(data);
  for (const d of conf.descriptors)
    if (d.bDescriptorType == 0x21 && d.hasOwnProperty("bcdDFUVersion"))
      return {manifestationTolerant: (d.bmAttributes & 0x04) != 0, transferSize: d.wTransferSize, version: d.bcdDFUVersion};
  return {manifestationTolerant: false, transferSize: 1024, version: 0x011a};
}

// Fill in interface names that the browser did not read (from webdfu dfu-util.js)
async function fixInterfaceNames(usbDevice, interfaces) {
  if (!interfaces.some(i => i.name == null)) return;
  const tmp = new dfu.Device(usbDevice, interfaces[0]);
  await tmp.device_.open();
  await tmp.device_.selectConfiguration(1);
  const map = await tmp.readInterfaceNames();
  await tmp.close();
  for (const i of interfaces)
    if (i.name === null)
      i.name = map[i.configuration.configurationValue][i["interface"].interfaceNumber][i.alternate.alternateSetting];
}

// Bring the bootloader to dfuIDLE: clear an error state left by an earlier attempt
async function toIdle(dev) {
  try {
    let st = await dev.getStatus();
    log(`DFU state ${st.state}, status ${st.status}`);
    if (st.state == dfu.dfuERROR) { await dev.clearStatus(); st = await dev.getStatus(); }
    if (st.state != dfu.dfuIDLE) { await dev.abortToIdle(); st = await dev.getStatus(); }
    log(`DFU state ${st.state} (2 = idle)`);
  } catch (e) { log("toIdle: " + e); }
}

async function getFirmware(kind) {   // kind: H or H4 (detected)
  const sel = document.querySelector("input[name=fw]:checked").value;
  if (sel === "file") {
    const f = $("file").files[0];
    if (!f) throw new Error(t("e_nofile"));
    return {name: f.name, data: await f.arrayBuffer()};
  }
  if (sel === "XP") {                       // EasyVNA XP: file by the processor
    const k = kind === "H4" ? "XP_H4" : "XP";
    if (!manifest.files[k]) throw new Error(t("e_xp_h", manifest.files[kind].cpu));
    kind = k;
  } else if (sel !== "auto" && sel !== kind)
    throw new Error(t("e_mismatch", manifest.files[sel].name, manifest.files[kind].name));
  const file = manifest.files[kind].file;
  status(t("st_load", file));
  const r = await fetch("firmware/" + file, {cache: "no-store"});
  if (!r.ok) throw new Error(file + ": HTTP " + r.status);
  return {name: file, data: await r.arrayBuffer()};
}

async function flash() {
  $("flash").disabled = true;
  $("log").textContent = "";
  progress(0, 1);
  let device = null;
  try {
    status(t("st_select"));
    let usb;
    try {
      usb = await navigator.usb.requestDevice({filters: [{vendorId: 0x0483, productId: 0xdf11}]});
    } catch (e) { throw new Error(t("e_nodev")); }
    status(t("st_connect"));
    const interfaces = dfu.findDeviceDfuInterfaces(usb);
    await fixInterfaceNames(usb, interfaces);
    interfaces.forEach(i => log(`alt ${i.alternate.alternateSetting}: ${i.name}`));
    const intf = interfaces.find(i => i.name && i.name.includes("Internal Flash"));
    if (!intf) throw new Error(t("e_noflash"));

    device = new dfu.Device(usb, intf);
    await device.open();
    const props = await dfuProperties(device);
    device = new dfuse.Device(device.device_, device.settings);   // same open USB device
    if (!device.memoryInfo) throw new Error(t("e_noflash"));
    const flashBytes = device.memoryInfo.segments.reduce((s, g) => s + (g.end - g.start), 0);
    const kb = Math.round(flashBytes / 1024);
    const kind = kb > 128 ? "H4" : "H";
    status(t("st_detect", manifest.files[kind].cpu, kb));
    log(t("st_detect", manifest.files[kind].cpu, kb));

    const fw = await getFirmware(kind);
    log(`${fw.name}: ${fw.data.byteLength} bytes`);
    if (fw.data.byteLength > flashBytes) throw new Error(t("e_big"));

    let phase = "";
    device.logDebug = () => {};
    device.logInfo = m => {
      log(m);
      if (/Erasing/.test(m)) { phase = "erase"; status(t("st_erase")); progress(0, 1); }
      if (/Copying/.test(m)) { phase = "write"; status(t("st_write")); }
    };
    device.logWarning = m => log("! " + m);
    device.logError = m => log("ERROR " + m);
    device.logProgress = (done, total) => {
      // erase: 0..20 %, write: 20..100 %
      if (phase === "erase") progress(0.2 * done, total);
      else progress(0.2 * total + 0.8 * done, total);
    };
    device.startAddress = 0x08000000;
    const xfer = props.transferSize || 2048;
    log(`transfer size ${xfer}, manifestation tolerant ${props.manifestationTolerant}`);
    await toIdle(device);
    try {
      await device.do_download(xfer, fw.data, props.manifestationTolerant);
    } catch (e) {
      // second attempt after clearing the error state
      log("retry after: " + e);
      await toIdle(device);
      await device.do_download(xfer, fw.data, props.manifestationTolerant);
    }
    progress(1, 1);
    status(t("st_done"), "ok");
    log(t("st_done"));
  } catch (e) {
    status(t("e_fail", e.message || e), "err");
    log(String(e));
  } finally {
    try { if (device) await device.close(); } catch (e) {}
    $("flash").disabled = false;
  }
}

// ---- EasyVNA TNG (NanoVNA-F V2): its bootloader shows a USB drive and takes a file update.bin.
// The browser cannot reach the drive by WebUSB, so the file is saved onto it with the save dialog
// (File System Access API, Chrome / Edge), or downloaded as update.bin to be copied by hand.
function tngStatus(msg, cls) { const s = $("tng-status"); s.textContent = msg; s.className = cls || ""; }
async function tngWrite() {
  const btn = $("tng-write");
  btn.disabled = true;
  $("tng-bar").style.width = "0";
  try {
    if (!manifest || !manifest.files.TNG) throw new Error("firmware.json");
    const file = manifest.files.TNG.file;
    tngStatus(t("st_load", file));
    const r = await fetch("firmware/" + file, {cache: "no-store"});
    if (!r.ok) throw new Error(file + ": HTTP " + r.status);
    const data = await r.arrayBuffer();
    $("tng-bar").style.width = "30%";
    if ("showSaveFilePicker" in window) {
      let h;
      try {
        h = await window.showSaveFilePicker({suggestedName: "update.bin", types: [{description: "Firmware", accept: {"application/octet-stream": [".bin"]}}]});
      } catch (e) { tngStatus(t("tst_cancel")); return; }
      if (h.name !== "update.bin") throw new Error(t("tst_name", h.name));
      const w = await h.createWritable();
      await w.write(data);
      await w.close();
      $("tng-bar").style.width = "100%";
      tngStatus(t("tst_saved"), "ok");
    } else {
      const a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([data], {type: "application/octet-stream"}));
      a.download = "update.bin";
      document.body.appendChild(a); a.click(); a.remove();
      $("tng-bar").style.width = "100%";
      tngStatus(t("tst_dl"), "ok");
    }
  } catch (e) {
    tngStatus(t("e_fail", e.message || e), "err");
  } finally { btn.disabled = false; }
}
function flasherDevice() {
  const tng = document.querySelector("input[name=dev]:checked").value === "tng";
  $("fl-dfu").hidden = tng;
  $("fl-tng").hidden = !tng;
}

function flasherInit() {
  $("tng-write").onclick = tngWrite;
  document.querySelectorAll("input[name=dev]").forEach(r => { r.onchange = flasherDevice; });
  flasherDevice();
  $("flash").onclick = flash;
  $("file").onchange = () => { document.querySelector("input[value=file]").checked = true; };
  if (!("usb" in navigator)) { $("nousb").hidden = false; $("flash").disabled = true; }
  loadManifest();
}
