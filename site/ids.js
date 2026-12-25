// EasyDV site: call sign and first name per DMR and NXDN ID, from the RadioID files into the radio
// SPDX-License-Identifier: GPL-3.0-or-later
// The files are read in this page and nothing is uploaded. The database is RadioFoundry's compact format (iddb.js); only
// its own area of the radio's memory is written: the channels, contacts and settings are never touched.
import { write, iddbSize, parse, countries, entries, kindOf, room, BYTES_PER_ID } from "./idsdb.js?v=4";
import { CpsSerial, estimate } from "../flasher/js/codeplug/transport.js";
import { SerialStream, knownRadioPort, serialSupported } from "../flasher/js/flasher/link.js";
import { serialApi } from "../flasher/js/flasher/usbserial.js";
import { CABLES } from "../flasher/js/flasher/adapter.js";

// The Radioddity DB25-D PRO, which the web flasher's catalog (radios.json) doesn't have yet: its map's openfw_eeprom and
// openfw_end (boards/db25d/nand_db25d.c)
export const DB25D = { id: "db25d", codeplug: { base: 0, end: 0x1120000, names: ["DB25-D", "DB25-D PRO", "db25d"] } };

// The radio's codeplug interface with every range but the ID database's taken out of it
export class IdWriter extends CpsSerial {
	get regions() { return []; }

	// The database into the radio, checked by reading back. make(end) gives its image for the room the radio has, up to the
	// image address end. steps: "connect", "building", "write", "verify"
	async store(make, radios, progress = () => {}) {
		progress("connect", 0, 1);
		await this.identify(radios);
		if (!this.compact) throw new Error("old_firmware");
		if (this.probe.version?.programming_locked === "1") throw new Error("locked");
		if ((await this.storage())?.region === "foreign") throw new Error("foreign");
		progress("building", 0, 1);
		await new Promise(r => setTimeout(r, 30));	// the page shows the step first
		const image = make(this.end);
		const { plan } = await this.write(image, null, { iddb: true, progress: (a, b) => progress("write", a, b) });
		await this.verify(image, plan, { progress: (a, b) => progress("verify", a, b) });
		await this.finish();
		return plan.length;
	}
	// The room for the database in the radio on the line: its name and the image address the database may reach
	async ask(radios) {
		await this.identify(radios);
		if (!this.compact) throw new Error("old_firmware");
		const name = this.probe.board || this.radio.id;
		await this.finish();
		return { name, end: this.end };
	}
}

const $ = id => document.getElementById(id);
const files = { dmr: [], nxdn: [] };	// one list of each kind; both go into the radio together
let users = [], picked = new Set(), built = null, radios = null, busy = false;

const say = (key, ...a) => { $("id-state").textContent = key ? t(key, ...a) : ""; $("id-state").className = key?.startsWith("ide_") ? "err" : "mut"; };

function sizes() {
	built = null;
	const list = entries(users, picked);
	$("id-write").disabled = busy || !list.length;
	if (!users.length) return;
	const n = kind => files[kind].filter(u => picked.has(u.country)).length;
	say("id_count", ...[list.length, n("dmr"), n("nxdn")].map(x => x.toLocaleString(lang)));
}

function showCountries() {
	const box = $("id-countries");
	box.textContent = "";
	const count = { dmr: new Map(countries(files.dmr)), nxdn: new Map(countries(files.nxdn)) };
	for (const [name] of countries(users)) {
		const n = ["dmr", "nxdn"].filter(k => count[k].has(name)).map(k => `${count[k].get(name).toLocaleString(lang)} ${k.toUpperCase()}`);
		const l = document.createElement("label"), c = document.createElement("input");
		c.type = "checkbox";
		c.checked = picked.has(name);
		c.onchange = () => { c.checked ? picked.add(name) : picked.delete(name); sizes(); };
		l.append(c, ` ${name || "?"} `, Object.assign(document.createElement("span"), { className: "mut", textContent: n.join(" · ") }));
		box.append(l);
	}
	$("id-pick").hidden = !users.length;
	$("id-wait").hidden = !!users.length;
}

// A file of a kind that is there already takes its place; the countries stay picked as they are
async function load(list) {
	if (busy || !list.length) return;
	busy = true;
	$("id-write").disabled = true;
	const bad = [];
	for (const file of list) {
		say("id_reading");
		await new Promise(r => setTimeout(r, 30));
		const got = parse(await file.text().catch(() => ""));
		if (!got.length) { bad.push(file.name); continue; }
		const kind = kindOf(got), known = new Set(countries(users).map(([name]) => name));
		files[kind] = got;
		users = [...files.dmr, ...files.nxdn];
		for (const [name] of countries(got)) if (!known.has(name)) picked.add(name);
		const tile = $("id-" + kind);
		tile.classList.add("ok");
		tile.querySelector(".id-n").textContent = got.length.toLocaleString(lang);
		const label = tile.querySelector(".id-name");
		label.removeAttribute("data-t");	// the site's language switch leaves it alone
		label.textContent = "✓ " + file.name;
	}
	busy = false;
	showCountries();
	sizes();
	$("id-bad").textContent = bad.length ? `${bad.join(", ")}: ${t("ide_file")}` : "";
	if (!users.length) say("");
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
		const names = radios.flatMap(r => r.codeplug.names);
		const known = await knownRadioPort(CABLES, p => names.includes(p.board));
		stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
		bar.hidden = false;
		let min = 1;
		const make = end => {
			if (built?.end !== end) built = { end, ...write(entries(users, picked), end) };
			const size = iddbSize(built);
			min = Math.max(1, Math.round(estimate(size, true, size / 4096) / 60));
			return built.image;
		};
		await new IdWriter(stream, { cable: true }).store(make, radios, (step, a, b) => {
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

// How much the radio on the cable holds, and how much of the selection fits there
async function ask() {
	if (busy) return;
	if (!serialSupported()) return say("ide_browser");
	busy = true;
	$("id-ask").disabled = $("id-write").disabled = true;
	let stream = null;
	try {
		const names = radios.flatMap(r => r.codeplug.names);
		const known = await knownRadioPort(CABLES, p => names.includes(p.board));
		stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
		say("id_asking");
		const { name, end } = await new IdWriter(stream, { cable: true }).ask(radios);
		const bytes = room(end);
		let text = t("id_room", name, (bytes / 1048576).toLocaleString(lang, { maximumFractionDigits: 1 }),
			(Math.floor(bytes / BYTES_PER_ID / 1000) * 1000).toLocaleString(lang));
		const list = entries(users, picked);
		if (list.length) {
			built = { end, ...write(list, end) };
			text += " " + t("id_room_fit", built.count.toLocaleString(lang), list.length.toLocaleString(lang));
		}
		$("id-state").textContent = text;
		$("id-state").className = "mut";
	} catch (e) {
		const key = { old_firmware: "ide_old", locked: "ide_locked", no_answer: "ide_silent", no_answer_cable: "ide_silent",
			not_rfoundry: "ide_other", openfw: "ide_other", unknown_radio: "ide_other" }[e.code || e.message];
		if (e?.name === "NotFoundError") say("");
		else say(key || "ide_failed", e.message);
	} finally {
		try { await stream?.close(); } catch { /* gone */ }
		busy = false;
		$("id-ask").disabled = false;
		$("id-write").disabled = !entries(users, picked).length;
	}
}

if (globalThis.document) {
	radios = (await (await fetch("flasher/data/radios.json")).json()).radios.concat(DB25D);
	$("id-file").onchange = async e => { await load([...e.target.files]); e.target.value = ""; };
	$("id-choose").onclick = () => $("id-file").click();
	const tab = $("t-ids"), drop = $("id-drop");	// a file dropped beside the field counts too, and never leaves the page
	tab.ondragover = e => { e.preventDefault(); drop.classList.add("over"); };
	tab.ondragleave = e => { if (!tab.contains(e.relatedTarget)) drop.classList.remove("over"); };
	tab.ondrop = e => { e.preventDefault(); drop.classList.remove("over"); load([...e.dataTransfer.files]); };
	$("id-all").onclick = () => { picked = new Set(countries(users).map(([n]) => n)); showCountries(); sizes(); };
	$("id-none").onclick = () => { picked.clear(); showCountries(); sizes(); };
	$("id-write").onclick = store;
	$("id-ask").onclick = ask;
	window.addEventListener("beforeunload", e => { if (busy) e.preventDefault(); });
}
