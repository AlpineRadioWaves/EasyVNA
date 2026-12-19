// EasyVNA site: tabs and languages
"use strict";
const $ = id => document.getElementById(id);

function applyLang() {
  document.documentElement.lang = lang;
  document.querySelectorAll("[data-t]").forEach(e => { e.textContent = t(e.dataset.t); });
  LANGS.forEach(l => $("l-" + l).classList.toggle("on", lang === l));
  const man = "https://github.com/AlpineRadioWaves/EasyVNA/blob/main/docs/" + (lang === "de" ? "HANDBUCH.md" : "MANUAL.md");
  document.querySelectorAll("a.manual").forEach(a => { a.href = man; });
  const manT = "https://github.com/AlpineRadioWaves/EasyVNA/blob/main/tng/docs/" + (lang === "de" ? "HANDBUCH.md" : "MANUAL.md");
  document.querySelectorAll("a.manual-tng").forEach(a => { a.href = manT; });
  flasherApplyLang();
  if (manifest) { $("ov-version").textContent = t("version", "Classic " + manifest.version); $("hm-version").textContent = t("version", "Classic " + manifest.version); }
}

LANGS.forEach(l => {
  const b = document.createElement("button");
  b.id = "l-" + l;
  b.textContent = l.toUpperCase();
  b.onclick = () => {
    lang = l;
    try { localStorage.setItem("easyvna-lang", l); } catch (e) {}
    applyLang();
  };
  $("langs").appendChild(b);
});

function showTab() {
  let tab = (location.hash || "#home").slice(1);
  const TABS = ["home", "h", "xp", "tng", "flasher", "app", "projects"];
  if (!TABS.includes(tab)) tab = "home";
  for (const s of TABS) $("t-" + s).hidden = s !== tab;
  window.scrollTo(0, 0);
  document.querySelectorAll(".tabs a").forEach(a => a.classList.toggle("on", a.dataset.tab === tab));
  document.body.classList.toggle("wide", tab === "app");
  if (tab === "app") { scheduleFrame(50); redraw(); }
}
window.addEventListener("hashchange", showTab);
document.addEventListener("visibilitychange", () => { if (!document.hidden) scheduleFrame(50); });

applyLang();
flasherInit();
$("tng-revc-jump").onclick = () => $("tng-revc").scrollIntoView({behavior: "smooth", block: "start"});
$("xp-to-flasher").onclick = () => {
  document.querySelector("input[name=dev][value=h]").checked = true; flasherDevice();
  document.querySelector("input[name=fw][value=XP]").checked = true;
};
$("tng-to-flasher").onclick = () => { document.querySelector("input[name=dev][value=tng]").checked = true; flasherDevice(); };
appInit();
showTab();
