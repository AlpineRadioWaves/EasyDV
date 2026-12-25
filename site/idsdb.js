// EasyDV site: a RadioID file (DMR or NXDN) as {id, call, first, country}, and the radio's ID database made from it
// SPDX-License-Identifier: GPL-3.0-or-later
import { CodeplugImage } from "../flasher/js/codeplug/image.js";
import * as iddb from "../flasher/js/codeplug/iddb.js?v=easydv-calls1";

export const TEXT_MAX = 16;	// what the radio's screens show of a name (CODEPLUG_NAME_LEN)

const COLUMNS = {
	id: ["radio_id", "id", "dmr_id", "radio id", "dmr id", "dmrid", "nxdn_id", "nxdn id", "nxdnid"],
	call: ["callsign", "call", "call_sign", "call sign"],
	first: ["first_name", "fname", "first name", "firstname", "name"],
	country: ["country"],
};

function fields(line, sep) {
	if (!line.includes('"')) return line.split(sep);
	const out = [];
	let f = "", quoted = false;
	for (let i = 0; i < line.length; i++) {
		const c = line[i];
		if (c === '"') {
			if (quoted && line[i + 1] === '"') { f += c; i++; } else quoted = !quoted;
		} else if (c === sep && !quoted) { out.push(f); f = ""; } else f += c;
	}
	out.push(f);
	return out;
}

// Users of RadioID's user.csv and nxdn.csv, or of any CSV with these columns. Without a header row: ID, call sign, first name, last
// name, city, state, country
export function parse(text) {
	const lines = String(text).replace(/^\uFEFF/, "").split(/\r?\n/);
	const sep = (lines[0].match(/;/g) || []).length > (lines[0].match(/,/g) || []).length ? ";" : ",";
	let at = { id: 0, call: 1, first: 2, country: 6 }, start = 0;
	const head = fields(lines[0], sep).map(s => s.trim().toLowerCase());
	if (!/^\d+$/.test(head[0])) {
		at = Object.fromEntries(Object.entries(COLUMNS).map(([k, names]) => [k, head.findIndex(h => names.includes(h))]));
		if (at.id < 0 || at.call < 0) return [];
		start = 1;
	}
	const seen = new Set(), out = [];
	for (let i = start; i < lines.length; i++) {
		const f = fields(lines[i], sep), s = (f[at.id] || "").trim();
		const id = /^\d{1,8}$/.test(s) ? Number(s) : 0, call = (f[at.call] || "").trim().toUpperCase();
		if (!id || id > 0xFFFFFF || !call || seen.has(id)) continue;
		seen.add(id);
		out.push({ id, call, first: (f[at.first] || "").trim().split(/\s+/)[0], country: (f[at.country] || "").trim() });
	}
	return out;
}

// What a file holds. NXDN IDs have 16 bits, a person's DMR ID has seven digits: the two never meet in one database
export const NXDN_MAX = 0xFFFF;
export const kindOf = users => users.filter(u => u.id <= NXDN_MAX).length * 2 > users.length ? "nxdn" : "dmr";

export function countries(users) {
	const n = new Map();
	for (const u of users) n.set(u.country, (n.get(u.country) || 0) + 1);
	return [...n].sort((a, b) => a[0].localeCompare(b[0]));
}

// Only the call sign and the first name go in
export const entries = (users, picked) => users.filter(u => picked.has(u.country))
	.map(u => ({ id: u.id, text: iddb.clean(`${u.call} ${u.first}`).slice(0, TEXT_MAX).trim() }));

export function write(list, end) {
	const image = CodeplugImage.from(new Uint8Array(0));
	return { image, ...iddb.write(image, list, { format: "C", end, fresh: true }) };
}

// The bytes the database has up to the image address end (area 1, then area 2 to the end), and about how many entries
// that is: RadioFoundry's compact format took 12 bytes an entry for 300,000 DMR IDs with call sign and first name, and
// EasyDV's call sign index (names for D-STAR, M17 and YSF) 6 more
export const room = end => iddb.AREA1_SIZE + Math.max(0, end - iddb.AREA2);
export const BYTES_PER_ID = 18;

export const iddbSize = ({ image }) => iddb.readHeader(image.bytes)?.size || 0;
