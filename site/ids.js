// EasyDV site: call sign and first name per DMR ID, from a RadioID file into the radio
// SPDX-License-Identifier: GPL-3.0-or-later
// The file is read in this page and nothing is uploaded. The database is RadioFoundry's compact format (iddb.js); only
// its own area of the radio's memory is written: the channels, contacts and settings are never touched.
import { write, iddbSize, parse, countries, entries } from "./idsdb.js";
import { CpsSerial, estimate } from "../flasher/js/codeplug/transport.js";
import { SerialStream, knownRadioPort, serialSupported } from "../flasher/js/flasher/link.js";
import { serialApi } from "../flasher/js/flasher/usbserial.js";
import { CABLES } from "../flasher/js/flasher/adapter.js";

// The radio's codeplug interface with every range but the ID database's taken out of it
export class IdWriter extends CpsSerial {
	get regions() { return []; }

	// entries into the radio, checked by reading back. steps: "connect", "write", "verify"
	async store(image, radios, progress = () => {}) {
		progress("connect", 0, 1);
		await this.identify(radios);
		if (!this.compact) throw new Error("old_firmware");
		if (this.probe.version?.programming_locked === "1") throw new Error("locked");
		if ((await this.storage())?.region === "foreign") throw new Error("foreign");
		const { plan } = await this.write(image, null, { iddb: true, progress: (a, b) => progress("write", a, b) });
		await this.verify(image, plan, { progress: (a, b) => progress("verify", a, b) });
		await this.finish();
		return plan.length;
	}
}

const $ = id => document.getElementById(id);
let users = [], picked = new Set(), built = null, radios = null, busy = false;

const say = (key, ...a) => { $("id-state").textContent = key ? t(key, ...a) : ""; $("id-state").className = key?.startsWith("ide_") ? "err" : "mut"; };
const room = () => radios[0].codeplug.end - radios[0].codeplug.base;

function sizes() {
	built = null;
	const list = entries(users, picked);
	$("id-write").disabled = busy || !list.length;
	if (!users.length) return;
	say("id_count", list.length.toLocaleString(lang), users.length.toLocaleString(lang));
}

function showCountries() {
	const box = $("id-countries");
	box.textContent = "";
	for (const [name, n] of countries(users)) {
		const l = document.createElement("label"), c = document.createElement("input");
		c.type = "checkbox";
		c.checked = picked.has(name);
		c.onchange = () => { c.checked ? picked.add(name) : picked.delete(name); sizes(); };
		l.append(c, ` ${name || "?"} `, Object.assign(document.createElement("span"), { className: "mut", textContent: n.toLocaleString(lang) }));
		box.append(l);
	}
	$("id-pick").hidden = !users.length;
}

async function load(file) {
	if (!file) return;
	say("id_reading");
	await new Promise(r => setTimeout(r, 30));
	users = parse(await file.text());
	picked = new Set(countries(users).map(([name]) => name));
	showCountries();
	if (users.length) sizes();
	else { $("id-write").disabled = true; say("ide_file"); }
}

async function store() {
	if (busy) return;
	if (!serialSupported()) return say("ide_browser");
	busy = true;
	$("id-write").disabled = true;
	const bar = $("id-bar");
	let stream = null;
	try {
		// the port first: the browser's chooser opens only right after the click
		const names = radios[0].codeplug.names;
		const known = await knownRadioPort(CABLES, p => names.includes(p.board));
		stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
		say("id_building");
		await new Promise(r => setTimeout(r, 30));
		built ??= write(entries(users, picked), room());
		bar.hidden = false;
		const size = iddbSize(built);
		const min = Math.max(1, Math.round(estimate(size, true, size / 4096) / 60));
		await new IdWriter(stream, { cable: true }).store(built.image, radios, (step, a, b) => {
			bar.value = b ? a / b : 0;
			say(step === "write" ? "id_write_run" : "id_" + step, min);
		});
		say("id_done", built.count.toLocaleString(lang));
		if (built.dropped) $("id-state").textContent += " " + t("id_dropped", built.dropped.toLocaleString(lang));
	} catch (e) {
		const key = { old_firmware: "ide_old", locked: "ide_locked", foreign: "ide_foreign", no_answer: "ide_silent",
			no_answer_cable: "ide_silent", not_rfoundry: "ide_other", openfw: "ide_other", unknown_radio: "ide_other" }[e.code || e.message];
		if (e?.name === "NotFoundError") say("");	// no port picked
		else say(key || "ide_failed", e.message);
	} finally {
		bar.hidden = true;
		try { await stream?.close(); } catch { /* gone */ }
		busy = false;
		$("id-write").disabled = !entries(users, picked).length;
	}
}

if (globalThis.document) {
	radios = (await (await fetch("flasher/data/radios.json")).json()).radios;
	$("id-file").onchange = e => load(e.target.files[0]);
	$("id-all").onclick = () => { picked = new Set(countries(users).map(([n]) => n)); showCountries(); sizes(); };
	$("id-none").onclick = () => { picked.clear(); showCountries(); sizes(); };
	$("id-write").onclick = store;
	window.addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });
}
