// EasyDV site: tabs, languages and the start of the web flasher
// SPDX-License-Identifier: GPL-3.0-or-later
"use strict";
const $ = id => document.getElementById(id);
const TABS = ["home", "use", "flasher", "codeplug", "ids", "satellites", "mirror", "credits", "projects"];
const FLASHER_LANGS = ["de", "en", "es", "ru", "ja", "ko"];
let release = null, flasher = null;	// flasher: the language it was started in

function applyLang() {
  document.documentElement.lang = lang;
  document.querySelectorAll("[data-t]").forEach(e => { e.textContent = t(e.dataset.t); });
  LANGS.forEach(l => {
    $("l-" + l).classList.toggle("on", lang === l);
    $("l-" + l).setAttribute("aria-pressed", lang === l);
  });
  $("fl-english").hidden = FLASHER_LANGS.includes(lang);
  if (release) $("version").textContent = `EasyDV ${release.version} · ${Math.round(release.size / 1024)} KB · Baofeng DM-32UV`;
}

// The flasher reads its texts once, when it starts
const flasherLang = () => FLASHER_LANGS.includes(lang) ? lang : "en";

async function startFlasher() {
  if (flasher) return;
  flasher = flasherLang();
  const box = $("flasher");
  box.textContent = "…";
  try {
    const get = l => fetch(`flasher/i18n/${l}.json?v=3`).then(r => { if (!r.ok) throw new Error(`HTTP ${r.status}`); return r.json(); });
    const [en, own] = await Promise.all([get("en"), flasher === "en" ? {} : get(flasher)]);
    const s = document.createElement("script");
    s.type = "application/json";
    s.id = "i18n";
    s.textContent = JSON.stringify(Object.assign(en, own));
    document.body.append(s);
    await import("../flasher/js/flasher/app.js?v=4");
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
  try { await import("./codeplug.js?v=3"); } catch (e) { editor = null; box.textContent = t("cp_fail", e.message); }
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
  if (tab === "satellites") import("./satellites.js?v=1");
  if (tab === "mirror") import("./mirror.js?v=1");
  if (tab === "ids") import("./ids.js?v=1");
  if (tab === shown) return;
  shown = tab;
  for (const s of TABS) $("t-" + s).hidden = s !== tab;
  window.scrollTo(0, 0);
  document.querySelectorAll(".tabs a").forEach(a => {
    a.classList.toggle("on", a.dataset.tab === tab);
    if (a.dataset.tab === tab) a.setAttribute("aria-current", "page"); else a.removeAttribute("aria-current");
  });
}
window.addEventListener("hashchange", showTab);
window.addEventListener("popstate", showTab);

fetch("flasher/data/releases.json", {cache: "no-cache"}).then(r => r.json()).then(j => {
  release = j.releases[0];
  $("dl").href = "flasher/" + release.image;
  applyLang();
}).catch(() => {});
applyLang();
showTab();
