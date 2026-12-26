// EasyDV site, codeplug editor: the table's rows and RadioFoundry's codeplug, one into the other
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW; parts from the DM-32UV WaveX Codeplug Editor (OE4JHW) after the RadioFoundry editor
// A row holds what the table shows, and in x the rest of the radio's record as it was read. Writing puts only what differs
// onto the record, so a channel nobody edited stays byte for byte as it is.
import { decode, encode, newChannel, numberAll, validate } from "../flasher/js/codeplug/model.js";
import { setKind, modeAreaUse } from "../flasher/js/codeplug/channelmodes.js";
import { KINDS, kindName } from "../flasher/js/codeplug/modes.js";
import { decodeArea, getValue, setValue, putArea } from "../flasher/js/codeplug/kv.js";
import { LIMITS, FM_SQUELCH_OPEN } from "../flasher/js/codeplug/records.js";

export { LIMITS };
export const tr = (de, en) => (typeof lang === "string" && lang === "de" ? de : en);
export const clone = o => JSON.parse(JSON.stringify(o));
export const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const ALL_ID = 16777215;

// a name as the radio's font takes it: printable ASCII, German letters spelled out, accents dropped
const TRANS = { "ä": "ae", "ö": "oe", "ü": "ue", "Ä": "Ae", "Ö": "Oe", "Ü": "Ue", "ß": "ss", "æ": "ae", "Æ": "AE", "ø": "o", "Ø": "O", "å": "a", "Å": "A", "ł": "l", "Ł": "L", "đ": "d", "Đ": "D", "œ": "oe", "Œ": "OE" };
export function ascii(s, max) {
	s = String(s ?? "").replace(/[äöüÄÖÜßæÆøØåÅłŁđĐœŒ]/g, c => TRANS[c]).normalize("NFD").replace(/[\u0300-\u036f]/g, "")
		.replace(/[\t\r\n]+/g, " ").replace(/[^\x20-\x7e]/g, "").trim();
	return max ? s.slice(0, max).trimEnd() : s;
}

// ---- frequencies and tones ----
export const inBand = hz => (hz >= 136e6 && hz <= 174e6) || (hz >= 400e6 && hz <= 480e6);
export const inAir = hz => hz >= 108e6 && hz < 137e6;
export const fmtMHz = hz => hz ? (hz / 1e6).toFixed(5) : "";
export const trimNum = s => s.replace(/(\.\d*?[1-9])0+$/, "$1").replace(/\.0+$/, ".0");
export function parseMHz(s) {
	s = String(s ?? "").trim().replace(",", ".").replace(/\s*m?hz$/i, "");
	if (!s) return 0;
	if (!/^\d+(\.\d+)?$/.test(s)) throw new Error(tr(`„${s}“ ist keine Frequenz`, `"${s}" is not a frequency`));
	let v = parseFloat(s);
	if (v >= 1e7) v /= 1e6; else if (v >= 1e4) v /= 1e3;	// Hz or kHz typed
	const hz = Math.round(v * 1e5) * 10;	// the record holds steps of 10 Hz
	if (hz < 18e6 || hz >= 1e9) throw new Error(tr(`${s} MHz liegt außerhalb von 18–999 MHz`, `${s} MHz is outside 18–999 MHz`));
	return hz;
}
export const DCS = [0o23, 0o25, 0o26, 0o31, 0o32, 0o36, 0o43, 0o47, 0o51, 0o53, 0o54, 0o65, 0o71, 0o72, 0o73, 0o74, 0o114, 0o115, 0o116, 0o122,
	0o125, 0o131, 0o132, 0o134, 0o143, 0o145, 0o152, 0o155, 0o156, 0o162, 0o165, 0o172, 0o174, 0o205, 0o212, 0o223, 0o225, 0o226, 0o243,
	0o244, 0o245, 0o246, 0o251, 0o252, 0o255, 0o261, 0o263, 0o265, 0o266, 0o271, 0o274, 0o306, 0o311, 0o315, 0o325, 0o331, 0o332, 0o343,
	0o346, 0o351, 0o356, 0o364, 0o365, 0o371, 0o411, 0o412, 0o413, 0o423, 0o431, 0o432, 0o445, 0o446, 0o452, 0o454, 0o455, 0o462, 0o464,
	0o465, 0o466, 0o503, 0o506, 0o516, 0o523, 0o526, 0o532, 0o546, 0o565, 0o606, 0o612, 0o624, 0o627, 0o631, 0o632, 0o654, 0o662, 0o664,
	0o703, 0o712, 0o723, 0o731, 0o732, 0o734, 0o743, 0o754];
export const DCS_SET = new Set(DCS);
export function toneTxt(v) {
	if (!v) return "";
	if (v & 0x8000) return "D" + (v & 0x1FF).toString(8).padStart(3, "0") + (v & 0x4000 ? "I" : "N");
	return (v / 10).toFixed(1);
}
export function toneParse(s) {
	s = String(s ?? "").trim().toUpperCase().replace(",", ".");
	if (!s || /^(OFF|AUS|NONE|KEIN|KEINER|-+|—|0|0\.0|CSQ)$/.test(s)) return 0;
	let m = s.match(/^D(?:CS)?\s*([0-7]{3})\s*([NIR]?)$/);
	if (m && parseInt(m[1], 8) <= 0x1FF) return 0x8000 | parseInt(m[1], 8) | (m[2] === "I" || m[2] === "R" ? 0x4000 : 0);
	m = s.match(/^(\d{2,3}(?:\.\d+)?)\s*(HZ)?$/);
	if (m) { const f = parseFloat(m[1]); if (f >= 50 && f <= 260) return Math.round(f * 10); }
	throw new Error(tr(`Ton „${s}“ ist ungültig (z. B. 88.5, D023N, D023I)`, `Tone "${s}" is invalid (e.g. 88.5, D023N, D023I)`));
}

// ---- modes ----
// the table's mode, the channel kind (modes.js; 0: a plain FM or DMR record)
export const MODES = [["FM", 0], ["AM", 5], ["DMR", 0], ["DSTAR", 9], ["M17", 7], ["NXDN 4800", 4], ["NXDN 9600", 4], ["P25", 2], ["YSF DN", 6], ["YSF VW", 6], ["YSF V/D-1", 6]];
// YSF's data type, sent: DN is V/D mode 2, VW voice full rate, V/D-1 V/D mode 1 (mode_ysf.js DT_*)
const YSF_DT = { "YSF DN": 2, "YSF VW": 3, "YSF V/D-1": 0 };
const ysfMode = dt => dt === 3 ? "YSF VW" : dt === 0 ? "YSF V/D-1" : "YSF DN";
const KIND = new Map(MODES);
export const isOther = c => !KIND.has(c.mode);	// a trunked or scrambled channel: kept, not edited here
export const isFM = c => c.mode === "FM";
export const isAM = c => c.mode === "AM";
export const isDMR = c => c.mode === "DMR";
export const isNXDN = c => c.mode.startsWith("NXDN ");
export const isYSF = c => c.mode.startsWith("YSF ");
export const hasTG = c => isDMR(c) || isNXDN(c) || c.mode === "P25";
export const hasList = c => isDMR(c) || c.mode === "P25";
export const hasCode = c => ["P25", "M17"].includes(c.mode) || isNXDN(c) || isYSF(c);
export const hasTo = c => ["DSTAR", "M17"].includes(c.mode) || isYSF(c);
export const CODE_NAME = { P25: "NAC", YSF: "DG-ID", M17: "CAN", "NXDN 4800": "RAN", "NXDN 9600": "RAN" };
const CODE0 = { P25: "293", YSF: "0", M17: "0", "NXDN 4800": "0", "NXDN 9600": "0" };
const TO0 = { YSF: "ALL", M17: "ALL" };
export const TO_MAX = { DSTAR: 8, YSF: 10, M17: 9 };
for (const m of Object.keys(YSF_DT)) { CODE_NAME[m] = "DG-ID"; CODE0[m] = "0"; TO0[m] = "ALL"; TO_MAX[m] = 10; }
// M17 and YSF: an empty destination is everybody; DSTAR: an empty URCALL is CQCQCQ
export function parseTo(mode, s) {
	const t = ascii(s).toUpperCase();
	if (!t || (mode === "DSTAR" && /^CQCQCQ$/.test(t))) return TO0[mode] ?? "";
	if (t.length > TO_MAX[mode]) throw new Error(tr(`Ziel: höchstens ${TO_MAX[mode]} Zeichen`, `Destination: at most ${TO_MAX[mode]} characters`));
	if (mode === "M17" && !/^[A-Z0-9\-/. ]*$/.test(t)) throw new Error(tr("Ziel: nur A–Z, 0–9, - / .", "Destination: only A–Z, 0–9, - / ."));
	if (mode === "DSTAR" && !/^[A-Z0-9/ ]*$/.test(t)) throw new Error(tr("URCALL: nur A–Z, 0–9, / und Leerzeichen", "URCALL: only A–Z, 0–9, / and space"));
	return t;
}
export function parseRpt(s, what) {
	const t = ascii(s).toUpperCase().replace(/\s+/g, " ");
	if (!t) return "";
	const m = t.match(/^([A-Z0-9]{3,7}) ?([A-Z])$/);
	if (!m || m[1].length > 7 || (!t.includes(" ") && t.length < 8)) throw new Error(tr(`${what}: Rufzeichen und Modul, z. B. OE4XUB B`, `${what}: call sign and module, e.g. OE4XUB B`));
	return m[1].padEnd(7) + m[2];
}

// RX code, or RX/TX where they differ. A TX code the radio takes by itself is left out
const CODES = {
	P25: { max: 0xFFF, hex: 1, rx: "rxNac", tx: "txNac", same: r => r === 0xF7E ? 0x293 : r },
	YSF: { max: 127, rx: "rxDgid", tx: "txDgid", same: r => r },
	M17: { max: 15, rx: "can" },
	NXDN: { max: 63, rx: "rxRan", tx: "txRan", same: r => r || 1 },
};
const codeOf = mode => CODES[mode.split(" ")[0]];
function codeText(mode, p) {
	const k = codeOf(mode), f = v => k.hex ? v.toString(16).toUpperCase().padStart(3, "0") : String(v);
	const rx = p[k.rx];
	return k.tx && p[k.tx] !== k.same(rx) ? `${f(rx)}/${f(p[k.tx])}` : f(rx);
}
function codeValues(mode, s) {
	const k = codeOf(mode), name = CODE_NAME[mode], t = String(s ?? "").trim().toUpperCase() || CODE0[mode];
	const parts = t.split("/").map(x => x.trim());
	if (parts.length > (k.tx ? 2 : 1) || !parts.every(x => (k.hex ? /^[0-9A-F]{1,3}$/ : /^\d{1,3}$/).test(x) && parseInt(x, k.hex ? 16 : 10) <= k.max))
		throw new Error(tr(`${name} „${t}“: ${k.hex ? "000–FFF" : "0–" + k.max}${k.tx ? ", oder Empfang/Senden, z. B. " + (k.hex ? "293/F01" : "1/2") : ""}`,
			`${name} "${t}": ${k.hex ? "000–FFF" : "0–" + k.max}${k.tx ? ", or receive/transmit, e.g. " + (k.hex ? "293/F01" : "1/2") : ""}`));
	const v = parts.map(x => parseInt(x, k.hex ? 16 : 10)), tx = v[1] ?? k.same?.(v[0]);
	if (k.hex && (v[0] === 0xF7F || tx === 0xF7E || tx === 0xF7F))
		throw new Error(tr("NAC F7E heißt beim Empfang „jeder“; zum Senden und F7F gehen nicht", "NAC F7E is \"any\" on receive; not to transmit, and not F7F"));
	return { [k.rx]: v[0], ...(k.tx ? { [k.tx]: tx } : {}) };
}
export function parseCode(mode, s) {
	const v = codeValues(mode, s);
	return codeText(mode, v);
}

export const newCh = (o = {}) => Object.assign({ name: "", rx: 0, tx: 0, mode: "FM", wide: false, rt: 0, tt: 0, tg: 0, call: "G", cc: 1, ts: 1, rxl: 0,
	code: "", to: "", r1: "", r2: "", sq: 0, pw: 0, skip: false, n: 0, x: null }, o);
export const newTg = (o = {}) => Object.assign({ name: "", id: 0, call: "G", ts: 0, n: 0 }, o);
const newList = () => ({ name: "", tg: [] });
export const ME = { name: "", id: "", nx: "", p25: "", m17: "", ysf: "", l1: "", l2: "" };
// The radio's other settings in the codeplug: DMR hang times (in 0.5 s, 0 the radio's own), the signaling tones, and
// EasyDV's mic gain of each mode (1-9, the side menu's order: DMR, DSTAR, FM, M17, NXDN, P25, YSF). null: as the radio has it
export const TONES = ["callEndTone", "totWarnTone", "batteryTone", "txDenyTone"];
export const MIC_MODES = ["DMR", "DSTAR", "FM", "M17", "NXDN", "P25", "YSF"];
const MIC_KEY = 0x7E05;
export const RS = { gh: null, ph: null, callEndTone: null, totWarnTone: null, batteryTone: null, txDenyTone: null, mic: null, fm: null, air: null, theme: null, quick: null };
// EasyDV's CUSTOM theme (ui_side.h SIDE_THEME_KEY): the version (1), then eight RGB565 colors, little endian, in this
// order. As eight "#rrggbb"; null: as the radio has them (white on black until set). SET > THEME > CUSTOM shows them
export const THEME_ROLES = ["bg", "text", "panel", "gray", "accent", "soft", "red", "green"];
const THEME_KEY = 0x7E07, THEME_LEN = 17;
export const THEME_PRESETS = {
	whiteOnBlack: ["#000000", "#ffffff", "#202020", "#b0b0b0", "#ffffff", "#505050", "#ff6050", "#50e070"],
	orange: ["#000000", "#f8f4f0", "#202020", "#b0b0b0", "#ff9a1f", "#402800", "#ff6050", "#50e070"],
	blue: ["#000814", "#eef4ff", "#13203a", "#9fb2cc", "#3fa9ff", "#0c2a4a", "#ff6050", "#50e070"],
	green: ["#000000", "#e8ffe8", "#102010", "#9cc49c", "#40e060", "#0c3010", "#ff6050", "#ffd040"],
	night: ["#000000", "#ff8a70", "#200800", "#a04030", "#ff3020", "#380800", "#ff3020", "#c06030"],
};
export const to565 = hex => { const n = parseInt(hex.slice(1), 16); return (n >> 19 & 31) << 11 | (n >> 10 & 63) << 5 | (n >> 3 & 31); };
export const from565 = v => "#" + [[v >> 11 & 31, 31], [v >> 5 & 63, 63], [v & 31, 31]].map(([x, m]) => Math.round(x * 255 / m).toString(16).padStart(2, "0")).join("");
function themeOf(bytes) {
	const v = bytes ? getValue(decodeArea(bytes).entries, THEME_KEY) : null;
	return v && v.length >= THEME_LEN && v[0] === 1 ? THEME_ROLES.map((_, i) => from565(v[1 + 2 * i] | v[2 + 2 * i] << 8)) : null;
}
function themeValue(colors) {
	const v = new Uint8Array(THEME_LEN);
	v[0] = 1;
	colors.forEach((c, i) => { const x = to565(c); v[1 + 2 * i] = x & 0xFF; v[2 + 2 * i] = x >> 8; });
	return v;
}
export const themeOk = t => Array.isArray(t) && t.length === 8 && t.every(c => /^#[0-9a-f]{6}$/i.test(c));
// EasyDV's FM RADIO and AIR BAND stations (ui_side.h SIDE_FM_KEY / SIDE_AIR_KEY): the version, how many, flags (the FM
// one's are SET settings: kept), 0, then 20 rows of the frequency and the name, sorted by frequency. FM in 10 kHz with 8
// characters, the air band as the channel is called in 5 kHz (118.705 is 23741) with 10. As lists of { f: kHz, name };
// null: as the radio has them
export const STATIONS = {
	fm: { key: 0x7E03, row: 10, name: 8, unit: 10, lo: 64000, hi: 108000, max: 20 },
	air: { key: 0x7E04, row: 12, name: 10, unit: 5, lo: 108000, hi: 136995, max: 20 },
};
const stationLen = s => 4 + s.max * s.row;
function stationsOf(bytes, kind) {
	const s = STATIONS[kind], v = bytes ? getValue(decodeArea(bytes).entries, s.key) : null;
	if (!v || v.length < stationLen(s) || v[0] !== 1 || v[1] > s.max) return bytes ? [] : null;
	return Array.from({ length: v[1] }, (_, i) => {
		const o = 4 + i * s.row, f = (v[o] | v[o + 1] << 8) * s.unit;
		return { f, name: String.fromCharCode(...v.subarray(o + 2, o + s.row)).replace(/\0+$/, "").trimEnd() };
	});
}
// the stations as the radio's value: sorted, the names in capitals, the flags of old (or 0)
function stationsValue(kind, list, old) {
	const s = STATIONS[kind], v = new Uint8Array(stationLen(s));
	const rows = list.filter(x => x.f >= s.lo && x.f <= s.hi).sort((a, b) => a.f - b.f).slice(0, s.max);
	v[0] = 1; v[1] = rows.length; v[2] = old && old.length >= 4 ? old[2] : 0;
	rows.forEach((x, i) => {
		const o = 4 + i * s.row, u = Math.round(x.f / s.unit);
		v[o] = u & 0xFF; v[o + 1] = u >> 8;
		const n = ascii(x.name, s.name).toUpperCase();
		for (let j = 0; j < n.length; j++) v[o + 2 + j] = n.charCodeAt(j);
	});
	return v;
}
// EasyDV's quick texts for the messenger (ui_chat.h SIDE_QUICK_KEY): the version (1), how many, 0, 0, then ten texts of 24
// characters, 0 padded. As a list of strings; null: as the radio has them (its own eight until set)
export const QUICK = { key: 0x7E08, max: 10, text: 24 };
export const QUICK_OWN = ["QRV?", "73", "QRX 5 min", "On my way", "Call me", "Where are you?", "OK", "Thanks"];
const QUICK_LEN = 4 + QUICK.max * QUICK.text;
function quickOf(bytes) {
	const v = bytes ? getValue(decodeArea(bytes).entries, QUICK.key) : null;
	if (!v || v.length < QUICK_LEN || v[0] !== 1 || v[1] > QUICK.max) return null;
	return Array.from({ length: v[1] }, (_, i) => String.fromCharCode(...v.subarray(4 + i * QUICK.text, 4 + (i + 1) * QUICK.text)).replace(/\0+$/, "").trimEnd()).filter(Boolean);
}
function quickValue(list) {
	const v = new Uint8Array(QUICK_LEN), rows = list.map(x => ascii(x, QUICK.text).trim()).filter(Boolean).slice(0, QUICK.max);
	v[0] = 1; v[1] = rows.length;
	rows.forEach((t, i) => { for (let j = 0; j < t.length; j++) v[4 + i * QUICK.text + j] = t.charCodeAt(j); });
	return v;
}
export const stationOk = (kind, f) => Number.isFinite(f) && f >= STATIONS[kind].lo && f <= STATIONS[kind].hi;
function micOf(bytes) {
	const v = bytes ? getValue(decodeArea(bytes).entries, MIC_KEY) : null;
	return v && v.length >= 8 && v[0] === 1 ? [...v.subarray(1, 8)].map(x => x >= 1 && x <= 9 ? x : 5) : null;
}
export const emptyState = () => ({ zones: [{ name: "Zone 1", ch: [] }], lists: Array.from({ length: LIMITS.rxLists }, newList), tgs: [], me: { ...ME }, rs: { ...RS } });

// Another mode: the fields only the old one had go back to what a new channel has
export function switchMode(c, mode) {
	if (c.mode === mode) return;
	const was = { am: isAM(c), tg: hasTG(c) };
	c.mode = mode;
	if (isAM(c)) c.tx = 0;
	else if (was.am) c.tx = c.rx;
	c.code = CODE0[mode] ?? "";
	c.to = TO0[mode] ?? "";
	c.r1 = c.r2 = "";
	if (!isFM(c)) { c.rt = c.tt = c.sq = 0; c.wide = false; }
	if (!isDMR(c)) c.cc = c.ts = 1;
	if (!hasList(c)) c.rxl = 0;
	if (!was.tg || !hasTG(c)) { c.tg = 0; c.call = "G"; }
}

// ---- a record as a row ----
const CALL = { group: "G", private: "P", all: "A" }, TYPE = { G: "group", P: "private", A: "all" };
export const POWER = [0, 1, 3, 6, 8, 10];	// radio default, L-, L, M, M+, H on the record's scale of ten (power_from_byte)
const powerLevel = n => n ? Math.floor((Math.min(n - 1, 9) * 4 + 4) / 9) + 1 : 0;
const sqLevel = s => !s ? 0 : s >= FM_SQUELCH_OPEN ? 1 : Math.min(9, Math.ceil(s / 2)) + 1;
const params = c => c.params ?? {};

function modeOf(c) {
	if (c.kind === 4) return params(c).rate9600 ? "NXDN 9600" : "NXDN 4800";
	if (c.kind === 6) return ysfMode(params(c).dt);
	if (c.kind) return MODES.find(m => m[1] === c.kind)?.[0] ?? `*${kindName(c.kind)}`;
	return c.mode === "dmr" ? "DMR" : "FM";
}
function toRow(c) {
	const r = newCh(), p = params(c), t = typeof c.contact === "object" ? c.contact : null;
	r.name = c.name; r.rx = c.rxHz; r.mode = modeOf(c);
	r.tx = (c.kind ? c.tagTx : !c.rxOnly) && !isAM(r) ? c.txHz : 0;
	if (isFM(r)) { r.wide = c.bw === 25; r.rt = toneParse(c.rxTone); r.tt = toneParse(c.txTone); r.sq = sqLevel(c.squelch); }
	if (hasTG(r) && t) { r.tg = t.type === "all" ? ALL_ID : t.id; r.call = CALL[t.type]; }
	if (isDMR(r)) { r.cc = c.colorCode; r.ts = c.timeslot; }
	if (hasList(r)) r.rxl = c.rxList?.number ?? 0;
	if (hasCode(r)) r.code = codeText(r.mode, p);
	if (r.mode === "DSTAR") { r.to = p.ur.trimEnd(); r.r1 = p.rpt1; r.r2 = p.rpt2; }
	else if (hasTo(r)) r.to = p.dest;
	r.pw = powerLevel(c.power);
	r.skip = c.allSkip || c.zoneSkip;
	return r;
}
const refOut = x => x == null ? null : typeof x === "object" ? x.number : x;
function rest(c, row) {	// the record without what the row says for sure, refs as numbers
	const d = newChannel(), x = {};
	for (const [k, v0] of Object.entries(c)) {
		if (["number", "name", "rxHz", "tagRaw"].includes(k) || (k === "txHz" && (row.tx || v0 === c.rxHz))) continue;
		const v = ["contact", "rxList", "aprs", "system", "fallback"].includes(k) ? refOut(v0) : v0;
		if (v !== undefined && JSON.stringify(v) !== JSON.stringify(d[k])) x[k] = v;
	}
	return Object.keys(x).length ? x : null;
}

export function toState(m) {
	const st = emptyState(), used = new Set(), rows = new Map();
	for (const c of m.channels) { const r = toRow(c); r.n = c.number; r.x = rest(c, r); rows.set(c, r); }
	st.zones = m.zones.map(z => ({ name: z.name, ch: z.channels.filter(c => rows.has(c)).map(c => { used.add(c); return clone(rows.get(c)); }) }));
	const loose = m.channels.filter(c => !used.has(c)).map(c => clone(rows.get(c)));
	if (loose.length) st.zones.push({ name: "", loose: true, ch: loose });
	for (const l of m.rxLists) st.lists[l.number - 1] = { name: l.name, tg: l.contacts.filter(c => typeof c === "object").map(c => c.type === "private" ? -c.id : c.type === "all" ? ALL_ID : c.id) };
	st.tgs = m.contacts.map(c => newTg({ name: c.name, id: c.type === "all" ? ALL_ID : c.id, call: CALL[c.type], ts: c.timeslot || 0, n: c.number }));
	const g = m.general, s = m.modeSettings, num = v => v ? String(v) : "";
	st.me = { name: g.radioName, id: num(g.dmrId), nx: num(s[4].unitId), p25: num(s[2].unitId), m17: s[7].src, ysf: s[6].src, l1: g.bootLine1, l2: g.bootLine2 };
	st.rs = { gh: g.groupHang ?? null, ph: g.privateHang ?? null, mic: micOf(m.base?.bytes),
		fm: stationsOf(m.base?.bytes, "fm"), air: stationsOf(m.base?.bytes, "air"), theme: themeOf(m.base?.bytes), quick: quickOf(m.base?.bytes) };
	for (const k of TONES) st.rs[k] = typeof g[k] === "boolean" ? g[k] : null;
	st.rs0 = clone(st.rs);	// as the radio had them: only what is edited here goes back (rsEdited)
	return st;
}

// ---- rows onto a codeplug ----
// image: the radio's codeplug now; the state's channels, zones, lists and talk groups take the place of its own
function putRow(m, c, row, res) {
	const is = toRow(c), p = () => c.params;
	if (row.mode !== is.mode) {
		const kind = KIND.get(row.mode);
		if (kind !== undefined) {
			setKind(m, c, kind, isDMR(row) ? "dmr" : "fm");
			if (isNXDN(row)) p().rate9600 = row.mode === "NXDN 9600";
			if (isYSF(row)) p().dt = YSF_DT[row.mode];
		}
	}
	const at = toRow(c), diff = k => row[k] !== at[k];
	c.name = row.name;
	if (diff("rx")) { if (!row.tx) c.txHz = row.rx; c.rxHz = row.rx; }
	const on = !!row.tx && !isAM(row);
	if (c.kind) c.tagTx = on; else c.rxOnly = !on;
	if (on) c.txHz = row.tx;
	if (isFM(row)) {
		if (diff("wide")) c.bw = row.wide ? 25 : 12.5;
		if (diff("rt")) c.rxTone = toneTxt(row.rt);
		if (diff("tt")) c.txTone = toneTxt(row.tt);
		if (diff("sq")) c.squelch = !row.sq ? 0 : row.sq === 1 ? FM_SQUELCH_OPEN : (row.sq - 1) * 2;
	}
	if (hasTG(row) && (diff("tg") || diff("call"))) c.contact = row.tg || row.call === "A" ? res.contact(row.tg, row.call) : null;
	if (isDMR(row)) { c.colorCode = row.cc; c.timeslot = row.ts; }
	if (hasList(row) && diff("rxl")) c.rxList = res.list(row.rxl);
	if (hasCode(row) && diff("code")) Object.assign(p(), codeValues(row.mode, row.code));
	if (row.mode === "DSTAR") { if (diff("to")) p().ur = row.to; if (diff("r1")) p().rpt1 = row.r1; if (diff("r2")) p().rpt2 = row.r2; }
	else if (hasTo(row) && diff("to")) p().dest = row.to;
	if (diff("pw")) c.power = POWER[row.pw];
	if (diff("skip")) c.allSkip = c.zoneSkip = row.skip;
}

export const contentKey = c => JSON.stringify(Object.keys(newCh()).filter(k => k !== "n").map(k => k === "x" && c.x ? Object.entries(c.x).sort((a, b) => a[0] < b[0] ? -1 : 1) : c[k]));

// The different channels of a state. A channel in several zones is one; a copy that was changed is another with a number
// of its own. Gives the list and, for every row in order, which of them it is
export function unite(st) {
	const list = [], byNum = new Map(), byKey = new Map(), of = new Map();
	const rows = st.zones.flatMap(z => z.ch), keys = new Map(rows.map(r => [r, contentKey(r)]));
	const add = (row, n) => { const e = { row, n }; list.push(e); return e; };
	for (const r of rows) {
		if (!(r.n >= 1 && r.n <= LIMITS.channels)) continue;
		const k = keys.get(r), at = byNum.get(r.n);
		if (!at) { const e = add(r, r.n); byNum.set(r.n, { k, e }); of.set(r, e); if (!byKey.has(k)) byKey.set(k, e); }
		else if (at.k === k) of.set(r, at.e);
	}
	for (const r of rows) {
		if (of.has(r)) continue;
		const k = keys.get(r);
		if (!byKey.has(k)) byKey.set(k, add(r, null));
		of.set(r, byKey.get(k));
	}
	return { list, of };
}

export class CodeplugError extends Error {}
const OWN = [[0x7E01, 123], [0x7E02, 123], [0x7E03, 204], [0x7E04, 244], [0x7E05, 8], [0x7E06, 162], [THEME_KEY, THEME_LEN], [QUICK.key, QUICK_LEN]];
const OWN_NAME = { 0x7E01: () => tr("VFO-Werte", "the VFOs' values"), 0x7E02: () => tr("VFO-B-Werte", "VFO B's values"), 0x7E03: () => tr("UKW-Radiosender", "the FM radio stations"),
	0x7E04: () => tr("Flugfunk-Stationen", "the air band stations"), 0x7E05: () => tr("Mic-Gain je Betriebsart", "each mode's mic gain"), 0x7E06: () => tr("Lautstärke je Station", "each station's volume"),
	[THEME_KEY]: () => tr("Farben des Themes CUSTOM", "the CUSTOM theme's colors"), [QUICK.key]: () => tr("Kurztexte des Messengers", "the messenger's quick texts") };	// EasyDV: the side menu's VFOs, the FM and the air band stations, the modes' mic gains, the stations' volumes

// The radio-wide settings of a stored state or a file, checked
function sanRs(r) {
	const hang = v => Number.isInteger(v) && v >= 0 && v <= 40 ? v : null;
	const rs = { ...RS, gh: hang(r?.gh), ph: hang(r?.ph) };
	for (const k of TONES) rs[k] = typeof r?.[k] === "boolean" ? r[k] : null;
	if (themeOk(r?.theme)) rs.theme = r.theme.map(c => c.toLowerCase());
	if (Array.isArray(r?.quick)) rs.quick = r.quick.filter(x => typeof x === "string").map(x => ascii(x, QUICK.text).trim()).filter(Boolean).slice(0, QUICK.max);
	if (Array.isArray(r?.mic) && r.mic.length === 7 && r.mic.every(x => Number.isInteger(x) && x >= 1 && x <= 9)) rs.mic = [...r.mic];
	for (const kind of ["fm", "air"]) if (Array.isArray(r?.[kind]))
		rs[kind] = r[kind].filter(x => stationOk(kind, +x?.f)).slice(0, STATIONS[kind].max)
			.map(x => ({ f: Math.round(+x.f / STATIONS[kind].unit) * STATIONS[kind].unit, name: ascii(x?.name, STATIONS[kind].name).toUpperCase() }));
	return rs;
}
// Edited here since the radio was read: else the radio's own value stays (it may have changed there since)
const rsEdited = (st, k) => !st.rs0 || JSON.stringify(st.rs?.[k] ?? null) !== JSON.stringify(st.rs0[k] ?? null);

export function apply(st, image) {
	const m = decode(image);
	const { list, of } = unite(st);
	if (list.length > LIMITS.channels) throw new CodeplugError(tr(`${list.length} Kanäle, das Gerät fasst ${LIMITS.channels}`, `${list.length} channels, the radio holds ${LIMITS.channels}`));

	// my radio: only what is filled in
	const me = st.me ?? ME, g = m.general;
	const set = (o, k, v) => { if (v !== "" && v != null && o && o[k] !== v) o[k] = v; };
	set(g, "radioName", me.name); set(g, "bootLine1", me.l1); set(g, "bootLine2", me.l2);
	if (+me.id) set(g, "dmrId", +me.id);
	if (+me.nx) set(m.modeSettings[4], "unitId", +me.nx);
	if (+me.p25) set(m.modeSettings[2], "unitId", +me.p25);
	set(m.modeSettings[7], "src", me.m17); set(m.modeSettings[6], "src", me.ysf);
	const rs = st.rs ?? RS;
	if (rs.gh != null && rsEdited(st, "gh")) g.groupHang = rs.gh;
	if (rs.ph != null && rsEdited(st, "ph")) g.privateHang = rs.ph;
	for (const k of TONES) if (rs[k] != null && rsEdited(st, k)) g[k] = rs[k];

	// talk groups and other contacts
	const key = (id, call) => call === "A" ? "A" : `${call}${id}`, byId = new Map(), byNo = new Map();
	const contacts = st.tgs.filter(t => t.id || t.call === "A").map(t => {
		const old = m.contacts.find(c => c.number === t.n);
		const c = { number: t.n || null, name: t.name || `${t.call === "P" ? "ID" : "TG"} ${t.id}`, id: t.call === "A" ? (old?.type === "all" ? old.id : ALL_ID) : t.id, type: TYPE[t.call], timeslot: t.ts };
		if (c.number && byNo.has(c.number)) c.number = null;
		if (c.number) byNo.set(c.number, c);
		if (!byId.has(key(c.id, t.call))) byId.set(key(c.id, t.call), c);
		return c;
	});
	const contact = (id, call) => {
		const k = key(id, call);
		if (!byId.has(k)) {
			const c = { number: null, name: call === "A" ? "All Call" : `${call === "P" ? "ID" : "TG"} ${id}`, id: call === "A" ? ALL_ID : id, type: TYPE[call], timeslot: 0 };
			byId.set(k, c); contacts.push(c);
		}
		return byId.get(k);
	};

	// RX lists: the row is the list's number; one that says what the radio's says keeps the radio's members
	const oldLists = new Map(m.rxLists.map(l => [l.number, l])), lists = [];
	const member = c => c.type === "private" ? -c.id : c.type === "all" ? ALL_ID : c.id;
	st.lists.forEach((l, i) => {
		if (!l.name && !l.tg.length) return;
		const was = oldLists.get(i + 1)?.contacts.filter(c => typeof c === "object") ?? [];
		lists.push({ number: i + 1, name: l.name || `List ${i + 1}`, contacts: l.tg.map((id, j) => {
			const o = was[j] && member(was[j]) === id ? byNo.get(was[j].number) : null;
			return o && member(o) === id ? o : contact(Math.abs(id), id < 0 ? "P" : id === ALL_ID ? "A" : "G");
		}) });
	});
	const listAt = n => lists.find(l => l.number === n) ?? null;

	// channels
	const res = { contact, list: listAt }, recs = new Map();
	for (const e of list) {
		const c = Object.assign(newChannel(), e.row.x ? clone(e.row.x) : null, { number: e.n, rxHz: e.row.rx });
		if (!e.row.x?.txHz) c.txHz = e.row.tx || e.row.rx;
		if (typeof c.contact === "number") c.contact = byNo.get(c.contact) ?? null;
		if (typeof c.rxList === "number") c.rxList = listAt(c.rxList);
		putRow(m, c, e.row, res);
		recs.set(e, c);
	}
	for (const v of m.vfo) if (v) {	// the VFOs keep their talk group and list where those still exist
		if (typeof v.contact === "object" && v.contact) v.contact = byNo.get(v.contact.number) ?? byId.get(key(v.contact.id, CALL[v.contact.type])) ?? null;
		if (typeof v.rxList === "object" && v.rxList) v.rxList = listAt(v.rxList.number);
	}
	m.contacts = contacts;
	m.rxLists = lists;
	m.channels = [...recs.values()];
	m.zones = st.zones.filter(z => !z.loose).map((z, i) => ({ name: z.name || `Zone ${i + 1}`, channels: z.ch.map(r => recs.get(of.get(r))) }));

	const bad = validate(m).find(p => p.level === "error");
	if (bad) throw new CodeplugError(problemText(bad));
	numberAll(m);
	const use = modeAreaUse(m, image.bytes, () => new Map()), area = decodeArea(image.bytes).entries;
	if (use.used > use.max) throw new CodeplugError(tr(`Zu viele digitale Kanäle: Ihre Einstellungen brauchen ${use.used} Bytes, Platz ist für ${use.max}. FM- und DMR-Kanäle zählen hier nicht.`,
		`Too many digital channels: their settings need ${use.used} bytes, there is room for ${use.max}. FM and DMR channels don't count here.`));
	// What EasyDV stores there itself and doesn't have yet: the radio keeps what fits and goes without the rest, as
	// with any other editor's codeplug. Said, not refused
	let free = use.max - use.used;
	const left = [];
	for (const [k, size] of OWN) {
		if (getValue(area, k) || (k === MIC_KEY && rs.mic) || (k === THEME_KEY && rs.theme) || (k === STATIONS.fm.key && rs.fm) || (k === STATIONS.air.key && rs.air) || (k === QUICK.key && rs.quick)) continue;
		if (free >= size + 4) free -= size + 4;
		else left.push(OWN_NAME[k]());
	}
	const out = encode(m);
	if (rs.mic && rs.mic.length === 7 && rsEdited(st, "mic")) {	// EasyDV's own key: the radio reads it at the next start
		const now = micOf(out.bytes);
		if (!now || now.some((x, i) => x !== rs.mic[i])) {
			try {
				putArea(out.bytes, setValue(decodeArea(out.bytes).entries, MIC_KEY, Uint8Array.from([1, ...rs.mic])));
			} catch {
				left.push(OWN_NAME[MIC_KEY]());
			}
		}
	}
	for (const kind of ["fm", "air"]) {	// EasyDV's own keys too: read at the next start
		if (!rs[kind] || !rsEdited(st, kind)) continue;
		const s = STATIONS[kind], old = getValue(decodeArea(out.bytes).entries, s.key), want = stationsValue(kind, rs[kind], old);
		if (old && old.length === want.length && old.every((x, i) => x === want[i])) continue;
		try {
			putArea(out.bytes, setValue(decodeArea(out.bytes).entries, s.key, want));
		} catch {
			left.push(OWN_NAME[s.key]());
		}
	}
	if (themeOk(rs.theme) && rsEdited(st, "theme")) {	// EasyDV's own key: read at the next start, and when the theme is chosen
		const old = getValue(decodeArea(out.bytes).entries, THEME_KEY), want = themeValue(rs.theme);
		if (!old || old.length !== want.length || old.some((x, i) => x !== want[i])) {
			try {
				putArea(out.bytes, setValue(decodeArea(out.bytes).entries, THEME_KEY, want));
			} catch {
				left.push(OWN_NAME[THEME_KEY]());
			}
		}
	}
	if (Array.isArray(rs.quick) && rsEdited(st, "quick")) {	// EasyDV's own key: the messenger reads it when its quick texts open
		const old = getValue(decodeArea(out.bytes).entries, QUICK.key), want = quickValue(rs.quick);
		if (!old || old.length !== want.length || old.some((x, i) => x !== want[i])) {
			try {
				putArea(out.bytes, setValue(decodeArea(out.bytes).entries, QUICK.key, want));
			} catch {
				left.push(OWN_NAME[QUICK.key]());
			}
		}
	}
	if (left.length) out.warning = tr(`Der Speicher für die Einstellungen digitaler Kanäle ist fast voll. Das Funkgerät kann daher nicht speichern: ${left.join(", ")}. Alles andere geht. Mit weniger digitalen Kanälen wird wieder Platz frei.`,
		`The memory for the digital channels' settings is nearly full, so the radio cannot store: ${left.join(", ")}. Everything else works. Fewer digital channels make room again.`);
	return out;
}
function problemText(p) {
	const what = p.item?.name || p.record?.name || p.table || "", f = [p.table, p.field, p.code].filter(Boolean).join(" / ");
	return `${what}: ${f}${p.params?.max ? ` (max. ${p.params.max})` : ""}`;
}

// st added to what a radio has: zones of the same name are replaced, the rest of the radio stays
export function addTo(radio, st) {
	const out = clone(radio), src = clone(st), map = new Map([[0, 0]]);
	src.lists.forEach((l, i) => {
		if (!l.name && !l.tg.length) return;
		const same = (o) => o.name === l.name && o.tg.join() === l.tg.join();
		let at = out.lists.findIndex(same);
		if (at < 0) at = out.lists.findIndex(o => l.name && o.name === l.name);
		if (at < 0) at = out.lists.findIndex(o => !o.name && !o.tg.length);
		if (at < 0) throw new CodeplugError(tr("Im Gerät ist kein Platz für weitere RX-Listen", "No room for more RX lists in the radio"));
		out.lists[at] = l;
		map.set(i + 1, at + 1);
	});
	for (const t of src.tgs) if (!out.tgs.some(o => o.id === t.id && o.call === t.call)) out.tgs.push({ ...t, n: 0 });
	for (const z of src.zones) {
		for (const c of z.ch) {
			c.n = 0; c.rxl = map.get(c.rxl) ?? 0;
			for (const k of ["contact", "rxList", "aprs", "system", "fallback"]) if (c.x) delete c.x[k];
		}
		const at = out.zones.findIndex(o => z.loose ? o.loose : !o.loose && o.name.toLowerCase() === z.name.toLowerCase());
		if (z.loose && at >= 0) out.zones[at].ch.push(...z.ch);
		else if (at >= 0) out.zones[at].ch = z.ch;
		else if (z.loose || !out.zones.at(-1)?.loose) out.zones.push(z);
		else out.zones.splice(-1, 0, z);
	}
	for (const [k, v] of Object.entries(src.me)) if (v !== "") out.me[k] = v;
	for (const k of Object.keys(RS)) if (src.rs && rsEdited(src, k)) out.rs[k] = clone(src.rs[k] ?? null);	// what was edited here
	return out;
}

// ---- a project from a file or the browser's store: only what a state may hold ----
function sanCh(c) {
	const d = newCh();
	if (!c || typeof c !== "object") return d;
	for (const k of Object.keys(d)) if (k !== "x" && typeof c[k] === typeof d[k]) d[k] = c[k];
	if (c.x && typeof c.x === "object" && !Array.isArray(c.x)) d.x = clone(c.x);
	d.name = ascii(d.name, LIMITS.name);
	const other = /^\*/.test(d.mode) && d.x?.kind && KINDS.some(k => k.id === d.x.kind);
	if (d.mode === "YSF") d.mode = "YSF DN";	// saved before the data type had its own modes
	if (!KIND.has(d.mode) && !other) d.mode = "FM";
	d.rx = clamp(Math.round(d.rx), 0, 999999990); d.tx = clamp(Math.round(d.tx), 0, 999999990);
	d.rt &= 0xFFFF; d.tt &= 0xFFFF; d.tg = clamp(Math.round(d.tg), 0, ALL_ID);
	if (!CALL_OK.has(d.call)) d.call = "G";
	d.cc = clamp(d.cc | 0, 0, 15); d.ts = d.ts === 2 ? 2 : 1;
	d.rxl = clamp(d.rxl | 0, 0, LIMITS.rxLists); d.sq = clamp(d.sq | 0, 0, 10); d.pw = clamp(d.pw | 0, 0, 5); d.n = clamp(d.n | 0, 0, LIMITS.channels);
	const safe = (k, f, v0) => { try { d[k] = f(d[k]); } catch { d[k] = v0; } };
	if (hasCode(d)) safe("code", s => parseCode(d.mode, s), CODE0[d.mode]); else d.code = "";
	if (hasTo(d)) safe("to", s => parseTo(d.mode, s), TO0[d.mode] ?? ""); else d.to = "";
	for (const k of ["r1", "r2"]) if (d.mode === "DSTAR") safe(k, s => parseRpt(s, k), ""); else d[k] = "";
	return d;
}
const CALL_OK = new Set(["G", "P", "A"]);
export function sanitize(j) {
	const st = emptyState(), arr = a => Array.isArray(a) ? a : [];
	let loose = null;
	st.zones = [];
	for (const z of arr(j.zones)) {
		const ch = arr(z?.ch).map(sanCh);
		if (z?.loose) (loose ??= { name: "", loose: true, ch: [] }).ch.push(...ch);
		else st.zones.push({ name: ascii(z?.name, LIMITS.name) || `Zone ${st.zones.length + 1}`, ch });
	}
	if (loose) st.zones.push(loose);
	arr(j.lists ?? j.rxg).slice(0, LIMITS.rxLists).forEach((l, i) => {	// rxg: a project of the WaveX editor
		st.lists[i] = { name: ascii(l?.name, LIMITS.name), tg: arr(l?.tg).map(Number).filter(v => Number.isInteger(v) && v && Math.abs(v) <= ALL_ID).slice(0, LIMITS.rxListContacts) };
	});
	st.tgs = arr(j.tgs).slice(0, LIMITS.contacts).map(t => newTg({ name: ascii(t?.name, LIMITS.name), id: clamp(Math.round(+t?.id || 0), 0, ALL_ID), call: CALL_OK.has(t?.call) ? t.call : "G", ts: [1, 2].includes(t?.ts) ? t.ts : 0, n: clamp(t?.n | 0, 0, LIMITS.contacts) }));
	for (const k of Object.keys(ME)) if (typeof j.me?.[k] === "string") st.me[k] = ascii(j.me[k], k === "name" ? LIMITS.radioName : 16);
	st.rs = sanRs(j.rs);
	if (j.rs0 && typeof j.rs0 === "object") st.rs0 = sanRs(j.rs0);	// none: an older store or a file, all of it counts
	return st;
}
// a project of the WaveX editor: the mode names it has and this one has not
export function fromWavex(j) {
	const names = { "D-STAR": "DSTAR", NXDN: "NXDN 4800", YSF: "YSF DN" }, out = clone(j);
	let left = 0;
	for (const z of out.zones ?? []) z.ch = (z.ch ?? []).filter(c => {
		c.mode = names[c.mode] ?? c.mode;
		if (!KIND.has(c.mode)) { left++; return false; }
		c.rxl = c.rxg ?? 0;
		c.pw = [0, 2, 3, 5][c.pw] ?? 0;
		return true;
	});
	return { state: sanitize(out), left };
}
