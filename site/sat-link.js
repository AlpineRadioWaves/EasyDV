// EasyDV site: FM satellites into the radio: orbits (TLE), frequencies, the place and the time
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW
// The radio's side is core/debuglink/debuglink_satellite.c (docs/spec/satellite.md 6)
const CMD = 0x26, BUSY = 3, sleep = ms => new Promise(r => setTimeout(r, ms));
const INFO = 0, LIST = 1, DATA = 3, COMMIT = 4, ABORT = 5, REPLACE = 9, PROFILES = 12, CLOCK = 0x40, PLACE = 0x41;
export const SLOTS = 10;

// Catalog number, name, what the radio receives and sends in Hz, its tone in 0.1 Hz: the firmware's own list
// (core/satellite/frequency.c, from AMSAT's page). The first ten are picked at first
export const SATS = [
	[25544, "ISS", 437800000, 145990000, 670], [27607, "SO-50", 436795000, 145850000, 670], [43017, "AO-91", 145960000, 435250000, 0],
	[61781, "AO-123", 435400000, 145850000, 670], [67291, "RS95S", 436950000, 145920000, 670], [40931, "IO-86", 435880000, 145880000, 885],
	[43678, "PO-101", 145900000, 437500000, 1413], [63217, "TEVEL2-1", 436400000, 145970000, 0], [63219, "TEVEL2-2", 436400000, 145970000, 0],
	[63218, "TEVEL2-3", 436400000, 145970000, 0], [63213, "TEVEL2-4", 436400000, 145970000, 0], [63214, "TEVEL2-5", 436400000, 145970000, 0],
	[63215, "TEVEL2-6", 436400000, 145970000, 0], [63238, "TEVEL2-7", 436400000, 145970000, 0], [63239, "TEVEL2-8", 436400000, 145970000, 0],
	[63237, "TEVEL2-9", 436400000, 145970000, 0], [40908, "LILACSAT-2", 437200000, 144350000, 0],
].map(([id, name, rx, tx, tone]) => ({ id, name, rx, tx, tone }));

const summed = l => l.length === 69 && [...l.slice(0, 68)].reduce((s, c) => s + (c === "-" ? 1 : c >= "0" && c <= "9" ? +c : 0), 0) % 10 === +l[68];
function epochOf(l1) {	// Unix seconds
	const yy = +l1.slice(18, 20), day = +l1.slice(20, 32);
	return Date.UTC(yy < 57 ? 2000 + yy : 1900 + yy, 0, 1) / 1000 + (day - 1) * 86400;
}
// The orbits in a text of any layout, by catalog number; the newest where there are two
export function parse(text) {
	const lines = text.split(/\r?\n/).map(l => l.trimEnd()), found = new Map();
	for (let i = 0; i + 1 < lines.length; i++) {
		const a = lines[i], b = lines[i + 1];
		if (!/^1 [ \d]{5}[UCS] /.test(a) || !/^2 [ \d]{5} /.test(b) || !summed(a) || !summed(b) || a.slice(2, 7) !== b.slice(2, 7)) continue;
		const id = +a.slice(2, 7), epoch = epochOf(a);
		if (!(found.get(id)?.epoch >= epoch)) found.set(id, { id, line1: a, line2: b, epoch });
	}
	return found;
}

// The middle of a locator of 4 or 6 characters, and the locator of a place
export function fromLocator(s) {
	const m = /^([A-R])([A-R])(\d)(\d)(?:([A-X])([A-X]))?$/.exec(s.trim().toUpperCase());
	if (!m) return null;
	const n = (c, z = "A") => c.charCodeAt(0) - z.charCodeAt(0);
	return { lon: n(m[1]) * 20 + +m[3] * 2 - 180 + (m[5] ? (2 * n(m[5]) + 1) / 24 : 1), lat: n(m[2]) * 10 + +m[4] - 90 + (m[6] ? (2 * n(m[6]) + 1) / 48 : .5) };
}
export function toLocator(lat, lon) {
	const o = Math.min(lon + 180, 359.99999), a = Math.min(lat + 90, 179.99999), c = (n, z = 65) => String.fromCharCode(z + Math.floor(n));
	return c(o / 20) + c(a / 10) + c(o % 20 / 2, 48) + c(a % 10, 48) + c(o % 2 * 12) + c(a % 1 * 24);
}
// "JN67sc" or "47.1234, 13.5678"
export function place(s) {
	const d = /^\s*(-?\d+(?:\.\d+)?)\s*[,; ]\s*(-?\d+(?:\.\d+)?)\s*$/.exec(s);
	if (!d) return fromLocator(s);
	return Math.abs(+d[1]) <= 90 && Math.abs(+d[2]) <= 180 ? { lat: +d[1], lon: +d[2] } : null;
}

function crc32(b) {
	let c = ~0;
	for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xEDB88320 : 0); }
	return ~c >>> 0;
}
const le = (...parts) => { const out = []; for (const [v, n] of parts) for (let i = 0; i < n; i++) out.push(Math.floor(v / 2 ** (8 * i)) & 255); return out; };
const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;

export class SatRadio {
	constructor(link) { this.link = link; }
	async ask(op, bytes = []) {
		for (let i = 0; ; i++) {
			try { return await this.link.request(CMD, Uint8Array.from([op, ...bytes])); } catch (e) { if (e.status !== BUSY || i > 40) throw e; }
			await sleep(100);
		}
	}
	async info() { const r = await this.ask(INFO); return { version: r[0], room: r[1] | r[2] << 8, count: r[3] | r[4] << 8 }; }
	async ids() {
		const r = await this.ask(LIST, [0, 0]), m = new Map();
		for (let i = 0; i < r[0]; i++) m.set(u32(r, 1 + 8 * i), u32(r, 5 + 8 * i));
		return m;
	}
	// sats: { id, name, rx, tx, tone, line1, line2 }; they become all there are
	async store(sats, progress = () => {}) {
		const list = [...sats].sort((a, b) => a.id - b.id), enc = new TextEncoder(), all = [];
		for (const s of list) { const n = enc.encode(s.name); all.push(...le([s.id, 4]), n.length, ...n, ...enc.encode(s.line1 + s.line2)); }
		const crc = crc32(all), b = await this.ask(REPLACE, le([list.length, 2], [all.length, 2], [crc, 4])), tr = [b[0], b[1]];
		try {
			for (let at = 0; at < all.length;) {
				const r = await this.ask(DATA, [...tr, ...le([at, 2]), ...all.slice(at, at + 59)]);
				at = r[0] | r[1] << 8;
				progress(at / all.length);
			}
			for (let i = 0; i < list.length; i += 4) {
				const part = list.slice(i, i + 4);
				await this.ask(PROFILES, [...tr, list.length, i, part.length, ...part.flatMap(s => le([s.id, 4], [s.rx, 4], [s.tx, 4], [s.tone, 2]))]);
			}
			await this.ask(COMMIT, [...tr, ...le([crc, 4])]);
		} catch (e) {
			await this.ask(ABORT, tr).catch(() => {});
			throw e;
		}
		const now = await this.ids();	// read back
		if (now.size !== list.length || list.some(s => !now.has(s.id))) throw new Error("verify");
	}
	// The computer's time, sent as a second begins. The seconds the radio is off by afterwards
	async clock() {
		await sleep(1000 - Date.now() % 1000);
		const r = await this.ask(CLOCK, le([Math.round(Date.now() / 1000), 4]));
		return u32(r, 1) - Math.floor(Date.now() / 1000);
	}
	async place(lat, lon, alt = null) {
		const i32 = x => Math.round(x * 1e7) >>> 0;
		await this.ask(PLACE, le([i32(lat), 4], [i32(lon), 4], [(alt ?? -32768) & 0xFFFF, 2]));
	}
	async stored() {
		const r = await this.ask(PLACE), lat = u32(r, 0) | 0, lon = u32(r, 4) | 0;
		return lat || lon ? { lat: lat / 1e7, lon: lon / 1e7 } : null;
	}
}
