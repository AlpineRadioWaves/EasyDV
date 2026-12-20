// EasyDV site: the Satellites tab
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW
import { SATS, SLOTS, SatRadio, parse, place, toLocator } from "./sat-link.js?v=2";
import { SerialStream, Link, knownRadioPort, serialSupported } from "../flasher/js/flasher/link.js";
import { serialApi } from "../flasher/js/flasher/usbserial.js";
import { CABLES } from "../flasher/js/flasher/adapter.js";

// The first is fetched once a day by .github/workflows/orbits.yml, so that nobody's visit loads AMSAT's or CelesTrak's server
const SOURCES = ["https://raw.githubusercontent.com/AlpineRadioWaves/EasyDV/orbits/fm.txt", "https://celestrak.org/NORAD/elements/gp.php?GROUP=amateur&FORMAT=tle"];
const $ = id => document.getElementById("sa-" + id), KEY = "easydv-sat";
let orbits = new Map(), busy = false, text = [""], saved = {};
try { saved = JSON.parse(localStorage.getItem(KEY)) || {}; } catch { /* none */ }
let picked = new Set(Array.isArray(saved.ids) ? saved.ids.filter(i => SATS.some(s => s.id === i)).slice(0, SLOTS) : SATS.slice(0, SLOTS).map(s => s.id));

const keep = () => { try { localStorage.setItem(KEY, JSON.stringify({ ids: [...picked], place: $("place").value, alt: $("alt").value })); } catch { /* not kept */ } };
const say = (key = "", bad = false, ...a) => { text = [key, bad, ...a]; $("state").textContent = key ? t(key, ...a) : ""; $("state").className = bad ? "err" : "mut"; };
const mhz = hz => (hz / 1e6).toFixed(3), days = o => Math.max(0, (Date.now() / 1000 - o.epoch) / 86400);
const chosen = () => SATS.filter(s => picked.has(s.id) && orbits.has(s.id)).map(s => ({ ...s, ...orbits.get(s.id) }));

function show() {
	const box = $("list");
	box.textContent = "";
	for (const s of SATS) {
		const l = document.createElement("label"), c = document.createElement("input"), o = orbits.get(s.id), el = (cls, txt) => Object.assign(document.createElement("span"), { className: cls, textContent: txt });
		c.type = "checkbox"; c.checked = picked.has(s.id); c.disabled = !c.checked && picked.size >= SLOTS;
		c.onchange = () => { c.checked ? picked.add(s.id) : picked.delete(s.id); keep(); show(); };
		l.append(c, el("sa-name", s.name), el("mut", `▼ ${mhz(s.rx)}  ▲ ${mhz(s.tx)}${s.tone ? "  " + (s.tone / 10).toFixed(1) + " Hz" : ""}`),
			el(o && days(o) < 14 ? "mut" : "err", !orbits.size ? "" : o ? t("sa_age", Math.round(days(o))) : t("sa_none")));
		box.append(l);
	}
	$("count").textContent = t("sa_count", picked.size, SLOTS);
	buttons();
}
function where() {
	const v = $("place").value.trim(), p = v ? place(v) : null;
	$("place-state").textContent = !v ? "" : p ? `${toLocator(p.lat, p.lon)} · ${p.lat.toFixed(4)}, ${p.lon.toFixed(4)}` : t("sa_badplace");
	$("place-state").className = v && !p ? "err" : "mut";
	return { v, p };
}
function buttons() {
	const w = where();
	$("write").disabled = busy || !chosen().length || (w.v && !w.p);
	$("time").disabled = busy;
}
function take(txt) {
	const found = parse(txt);
	if (!SATS.some(s => found.has(s.id))) return false;
	orbits = found;
	show();
	say("sa_loaded", false, SATS.filter(s => found.has(s.id)).length);
	return true;
}
async function load() {
	say("sa_loading");
	for (const url of SOURCES) {
		try { const r = await fetch(url, { cache: "no-cache" }); if (r.ok && take(await r.text())) return; } catch { /* the next one */ }
	}
	say("sa_noload", true);
}
async function run(sats) {
	if (busy) return;
	if (!serialSupported()) return say("ide_browser", true);
	busy = true; buttons();
	let stream = null;
	try {
		say("mi_connect");
		const known = await knownRadioPort(CABLES, p => !!p.board);
		stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
		const link = new Link(stream, { timeout: 2000 }), v = await link.version().catch(() => null);
		if (!v) return say("ide_silent", true);
		if (v.programming_locked === "1") return say("ide_locked", true);
		const radio = new SatRadio(link);
		try { await radio.info(); } catch (e) { if (e.status) return say("sa_old", true); throw e; }
		const { p } = where(), alt = $("alt").value.trim();
		if (p) await radio.place(p.lat, p.lon, alt === "" ? null : Math.max(-500, Math.min(9000, Math.round(+alt) || 0)));
		if (sats) { $("bar").hidden = false; say("sa_writing"); await radio.store(sats, x => { $("bar").value = x; }); }
		await radio.clock();
		say(sats ? "sa_done" : "sa_timed", false, sats?.length);
	} catch (e) {
		if (e?.name === "NotFoundError") say();	// no port picked
		else say("ide_failed", true, e.message);
	} finally {
		try { await stream?.close(); } catch { /* gone */ }
		$("bar").hidden = true;
		busy = false; buttons();
	}
}

$("place").value = saved.place || ""; $("alt").value = saved.alt || "";
$("place").oninput = $("alt").oninput = () => { keep(); buttons(); };
$("write").onclick = () => run(chosen());
$("time").onclick = () => run(null);
$("load").onclick = load;
$("file").onchange = async e => { const f = e.target.files[0]; if (f && !take(await f.text())) say("sa_badfile", true); e.target.value = ""; };
window.addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });
new MutationObserver(() => { show(); if (text[0]) say(...text); }).observe(document.documentElement, { attributes: true, attributeFilter: ["lang"] });
show();
load();
