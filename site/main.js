// EasyDV site: tabs, languages and the start of the web flasher
// SPDX-License-Identifier: GPL-3.0-or-later
"use strict";
const $ = id => document.getElementById(id);
const TABS = ["home", "use", "flasher", "codeplug", "ids", "satellites", "mirror", "credits", "projects"];
const FLASHER_LANGS = ["de", "en", "es", "ru", "ja", "ko"];
let release = null, flasher = null;	// flasher: the language it was started in
let releases = [];

// The web flasher's sidebar: which radio its tasks are for. The flasher asks easydvRadio() and redraws its start page on
// "easydv-radio"; a task under way keeps its radio
const RADIOS = [
  { id: "dm32", name: "Baofeng DM-32UV", pic: "flasher/static/img/radios/dm32.svg" },
  { id: "dm36", name: "Baofeng DM-36", pic: "flasher/static/img/radios/dm36.svg" },
  { id: "db25d", name: "Radioddity DB25-D PRO", pic: "flasher/static/img/radios/db25d.svg" },
];
let radio = (() => {
  const sim = /(?:^#|&)(?:sim|radio)=(\w+?)(?:-\w+)?(?:&|$)/.exec(location.hash);
  let r = sim && sim[1];
  if (!r) try { r = localStorage.getItem("easydv-radio"); } catch (e) {}
  return RADIOS.some(x => x.id === r) ? r : "dm32";
})();
window.easydvRadio = () => radio;

function drawRadios() {
  for (const list of document.querySelectorAll("[data-side] .fl-radio-list")) list.replaceChildren(...RADIOS.map(r => {
    const rel = releases.find(x => x.board === r.id);
    const b = document.createElement("button");
    b.type = "button";
    b.className = "fl-radio" + (r.id === radio ? " on" : "");
    b.setAttribute("aria-pressed", r.id === radio);
    const img = document.createElement("img");
    img.src = r.pic;
    img.alt = "";
    const txt = document.createElement("span");
    const n = document.createElement("strong");
    n.textContent = r.name;
    const v = document.createElement("small");
    v.textContent = rel ? `EasyDV ${rel.version}` : "";
    txt.append(n, v);
    b.append(img, txt);
    b.onclick = () => {
      if (r.id === radio || document.querySelector(".fl .stepper")) return;	// not in the middle of a task
      radio = r.id;
      try { localStorage.setItem("easydv-radio", radio); } catch (e) {}
      drawRadios();
      window.dispatchEvent(new Event("easydv-radio"));
    };
    return b;
  }));
  for (const e of document.querySelectorAll("[data-radio]")) e.hidden = !e.dataset.radio.split(" ").includes(radio);
  const db = radio === "db25d", dm36 = radio === "dm36";
  $("fl-lead").dataset.t = db ? "fl_lead_db25d" : dm36 ? "fl_lead_dm36" : "fl_lead";
  $("fl-warn").dataset.t = db ? "fl_warn_db25d" : dm36 ? "fl_warn_dm36" : "fl_warn";
  $("fl-lead").textContent = t($("fl-lead").dataset.t);
  $("fl-warn").textContent = t($("fl-warn").dataset.t);
  $("fl-channels").hidden = $("fl-codec").hidden = db || dm36;
  $("fl-db25d").hidden = !db;
}

function applyLang() {
  document.documentElement.lang = lang;
  document.querySelectorAll("[data-t]").forEach(e => { e.textContent = t(e.dataset.t); });
  LANGS.forEach(l => {
    $("l-" + l).classList.toggle("on", lang === l);
    $("l-" + l).setAttribute("aria-pressed", lang === l);
  });
  $("fl-english").hidden = FLASHER_LANGS.includes(lang);
  drawRadios();
  if (release) $("version").textContent = `EasyDV ${release.version} · ${Math.round(release.size / 1024)} KB · Baofeng DM-32UV`;
  const db = releases.find(x => x.board === "db25d");
  if (db) $("version-db25d").textContent = `EasyDV ${db.version} · ${Math.round(db.size / 1024)} KB · Radioddity DB25-D PRO`;
  const d36 = releases.find(x => x.board === "dm36");
  if (d36) $("version-dm36").textContent = `EasyDV ${d36.version} · ${Math.round(d36.size / 1024)} KB · Baofeng DM-36`;
}

// The flasher reads its texts once, when it starts
const flasherLang = () => FLASHER_LANGS.includes(lang) ? lang : "en";

async function startFlasher() {
  if (flasher) return;
  flasher = flasherLang();
  const box = $("flasher");
  box.textContent = "…";
  try {
    const get = l => fetch(`flasher/i18n/${l}.json?v=10`).then(r => { if (!r.ok) throw new Error(`HTTP ${r.status}`); return r.json(); });
    const [en, own] = await Promise.all([get("en"), flasher === "en" ? {} : get(flasher)]);
    const s = document.createElement("script");
    s.type = "application/json";
    s.id = "i18n";
    s.textContent = JSON.stringify(Object.assign(en, own));
    document.body.append(s);
    await import("../flasher/js/flasher/app.js?v=13");
  } catch (e) {
    flasher = null;
    box.textContent = t("fl_fail", e.message);
  }
}

let editor = null;	// the language the codeplug editor was started in: like the flasher, it reads its texts once
async function startCodeplug() {
  if (editor) return;
  editor = lang;
  const box = document.querySelector("#t-codeplug .ced");
  box.textContent = "…";
  try { await import("./codeplug.js?v=10"); } catch (e) { editor = null; box.textContent = t("cp_fail", e.message); }
}

LANGS.forEach(l => {
  const b = document.createElement("button");
  b.id = "l-" + l;
  b.type = "button";
  b.textContent = l.toUpperCase();
  b.onclick = () => {
    lang = l;
    try { localStorage.setItem("easydv-lang", l); } catch (e) {}
    applyLang();
    // a started flasher takes the new language with a reload, but never in the middle of a task
    if (editor && editor !== lang && !document.querySelector(".fl .stepper")) location.reload();
    if (flasher && flasher !== flasherLang() && !document.querySelector(".fl .stepper")) location.reload();
  };
  $("langs").appendChild(b);
});

let shown = null;
function showTab() {
  let tab = location.hash.slice(1).split("&")[0] || "home";
  if (!TABS.includes(tab)) tab = "home";
  if (tab === "flasher") startFlasher();
  if (tab === "codeplug") startCodeplug();
  if (tab === "satellites") import("./satellites.js?v=2");
  if (tab === "mirror") import("./mirror.js?v=1");
  if (tab === "ids") import("./ids.js?v=5");
  if (tab === shown) return;
  shown = tab;
  for (const s of TABS) $("t-" + s).hidden = s !== tab;
  // the top of the tab: "#flasher" is also the flasher's own box, which the browser scrolls to after the hash changes
  window.scrollTo(0, 0);
  requestAnimationFrame(() => window.scrollTo(0, 0));
  document.querySelectorAll(".tabs a").forEach(a => {
    a.classList.toggle("on", a.dataset.tab === tab);
    if (a.dataset.tab === tab) a.setAttribute("aria-current", "page"); else a.removeAttribute("aria-current");
  });
}
window.addEventListener("hashchange", showTab);
window.addEventListener("popstate", showTab);

fetch("flasher/data/releases.json", {cache: "no-cache"}).then(r => r.json()).then(j => {
  releases = j.releases;
  release = j.releases.find(x => x.board === "dm32") || j.releases[0];
  $("dl").href = "flasher/" + release.image;
  const db = releases.find(x => x.board === "db25d");
  if (db) $("dl-db25d").href = "flasher/" + db.image;
  const d36 = releases.find(x => x.board === "dm36");
  if (d36) $("dl-dm36").href = "flasher/" + d36.image;
  applyLang();
}).catch(() => {});
applyLang();
showTab();

// The site as an app (sw.js, tools/make_sw.py): the web flasher, the codeplug editor and the manual also offline
let installPrompt = null;
window.addEventListener("beforeinstallprompt", e => { e.preventDefault(); installPrompt = e; $("app-install").hidden = false; });
window.addEventListener("appinstalled", () => { installPrompt = null; $("app-install").hidden = true; });
$("app-install").onclick = async () => {
  if (!installPrompt) return;
  installPrompt.prompt();
  await installPrompt.userChoice.catch(() => {});
  installPrompt = null;
  $("app-install").hidden = true;
};
if ("serviceWorker" in navigator && location.protocol !== "file:") {
  navigator.serviceWorker.register("sw.js").then(() => navigator.serviceWorker.ready).then(() => { $("app-ok").hidden = false; }).catch(() => {});
}
