// EasyDV site, codeplug editor: the columns of the tables, and CSV files in and out
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW; from the DM-32UV WaveX Codeplug Editor
import { tr, ascii, clamp, LIMITS, ALL_ID, inBand, inAir, fmtMHz, trimNum, parseMHz, DCS, DCS_SET, toneTxt, toneParse, MODES, CODE_NAME, isOther, isFM, isAM, isDMR,
	hasTG, hasList, hasCode, hasTo, parseCode, parseTo, parseRpt, newCh, switchMode } from "./cps-model.js?v=10";
import { NOTE, parseDelimited } from "./cps-grid.js?v=7";

export const ctx = { lists: () => [], tgs: () => new Map(), use: () => [], tgUse: () => new Map() };	// what the cells need from the project

function setRx(c, hz) {	// a new RX keeps simplex simplex and a repeater shift a shift
	const old = c.rx; c.rx = hz;
	if (isAM(c)) c.tx = 0;
	else if (c.tx === old) c.tx = hz;
	else if (c.tx && old && hz) c.tx = Math.max(0, c.tx + hz - old);
}
const RXONLY = /^(nur ?rx|nur empfang|rx ?only|rx|off|aus|0|0\.0+|-|—)$/;
export function parseTx(c, s) {
	const t = String(s ?? "").trim().toLowerCase();
	if (!t || t === "=" || t === "simplex") return c.rx;
	if (RXONLY.test(t)) return 0;
	if (/^[+-]/.test(t)) return offsetTx(c, t);
	return parseMHz(t);
}
export function offsetTx(c, t) {
	t = t.replace(",", ".").replace(/\s*m?hz$/, "");
	if (!/^[+-]?\d+(\.\d+)?$/.test(t)) throw new Error(tr(`Ablage „${t}“ ist ungültig (z. B. +0.6, -7.6)`, `Offset "${t}" is invalid (e.g. +0.6, -7.6)`));
	let v = parseFloat(t); if (Math.abs(v) >= 100) v /= 1000;	// kHz typed
	if (!c.rx) throw new Error(tr("Bitte zuerst die RX-Frequenz eingeben", "Enter the RX frequency first"));
	const tx = c.rx + Math.round(v * 1e5) * 10;
	if (tx < 18e6 || tx >= 1e9) throw new Error(tr("TX-Frequenz außerhalb des Bereichs", "TX frequency out of range"));
	return tx;
}
function offTxt(c) {
	if (!c.tx || !c.rx || c.tx === c.rx) return "";
	const d = c.tx - c.rx;
	return (d > 0 ? "+" : "-") + trimNum((Math.abs(d) / 1e6).toFixed(5));
}
function parseOff(c, s) {
	const t = String(s ?? "").trim().toLowerCase();
	if (!t) return c.tx;	// empty: TX stays as it is (a pasted TX column next to an empty offset column wins)
	if (t === "0" || t === "simplex") return c.rx;
	if (RXONLY.test(t)) return 0;
	return offsetTx(c, /^[+-]/.test(t) ? t : "+" + t);
}
// select fields: options [value, label]; a typed or pasted text is matched against both, then aliases
function pick(opts, s, alias, what) {
	const t = String(s ?? "").trim().toLowerCase();
	for (const [v, l] of opts) if (String(l).toLowerCase() === t || String(v).toLowerCase() === t) return v;
	const r = alias?.(t);
	if (r !== undefined) return r;
	throw new Error(tr(`${what}: „${s}“ ist unbekannt`, `${what}: "${s}" unknown`));
}
const MODE_OPTS = MODES.map(m => [m[0], m[0]]);
const MODE_ALIAS = { "": "FM", fm: "FM", nfm: "FM", wfm: "FM", analog: "FM", analogue: "FM", a: "FM", am: "AM", dmr: "DMR", digital: "DMR", d: "DMR", tdma: "DMR",
	nxdn: "NXDN 4800", nxdn48: "NXDN 4800", nxdn4800: "NXDN 4800", nxdn96: "NXDN 9600", nxdn9600: "NXDN 9600", p25: "P25", apco25: "P25",
	ysf: "YSF DN", dn: "YSF DN", ysfdn: "YSF DN", c4fm: "YSF DN", fusion: "YSF DN", vw: "YSF VW", ysfvw: "YSF VW", "ysfv/d1": "YSF V/D-1", ysfvd1: "YSF V/D-1", "v/d1": "YSF V/D-1", vd1: "YSF V/D-1", m17: "M17", dstar: "DSTAR", dv: "DSTAR" };
export function setMode(c, s) {
	const t = String(s ?? "").trim().toLowerCase().replace(/[\s_-]+/g, ""), a = MODE_ALIAS[t];
	if (!a) throw new Error(tr(`Betriebsart „${s}“ gibt es hier nicht`, `Mode "${s}" is not available here`));
	switchMode(c, a);
	if (t === "nfm") c.wide = false;
	if (t === "wfm") c.wide = true;
}
export function parseWide(s) {
	const t = String(s ?? "").trim().toLowerCase().replace(/\s/g, "");
	if (["breit", "w", "wide", "1", "true", "ja", "yes", "y", "x", "25", "25k", "25khz", "20k", "fm", "wfm"].includes(t)) return true;
	if (["", "schmal", "n", "narrow", "0", "false", "nein", "no", "12.5", "12,5", "12.5k", "12,5k", "12.5khz", "nfm"].includes(t)) return false;
	throw new Error(tr(`Bandbreite „${s}“ ist unbekannt (25 oder 12.5)`, `Bandwidth "${s}" unknown (25 or 12.5)`));
}
export function parseInt0(s, max, what) {
	const t = String(s ?? "").trim();
	if (!t) return 0;
	if (!/^\d+$/.test(t)) throw new Error(tr(`${what}: „${t}“ ist keine Zahl`, `${what}: "${t}" is not a number`));
	const v = parseInt(t, 10);
	if (v > max) throw new Error(tr(`${what}: höchstens ${max}`, `${what}: at most ${max}`));
	return v;
}
const DFLT = /^(|radio|default|standard|gerät|geraet)$/;
export function parsePower(s) {
	const t = String(s ?? "").trim().toLowerCase().replace(/\s/g, "").replace("−", "-");
	if (DFLT.test(t)) return 0;
	const i = ["l-", "l", "m", "m+", "h"].indexOf(t);
	if (i >= 0) return i + 1;
	if (/^(min|minimum|verylow)$/.test(t)) return 1;
	if (/^(low|niedrig|lo)$/.test(t)) return 2;
	if (/^(mid|middle|mittel|medium|med)$/.test(t)) return 3;
	if (/^(high|hoch|hi|max|maximum|turbo)$/.test(t)) return 5;
	const w = parseFloat(t.replace(",", "."));
	if (/^\d+([.,]\d+)?w$/.test(t) && w > 0) return w >= 4 ? 5 : w >= 3 ? 4 : w >= 2 ? 3 : w >= 1 ? 2 : 1;
	throw new Error(tr(`Leistung „${s}“ ist unbekannt (Gerät, L-, L, M, M+, H)`, `Power "${s}" unknown (Radio, L-, L, M, M+, H)`));
}
export function parseSq(s) {
	const t = String(s ?? "").trim().toLowerCase();
	if (DFLT.test(t)) return 0;
	if (/^\d$/.test(t)) return +t + 1;
	throw new Error(tr(`SQ „${s}“: Gerät oder 0–9`, `SQ "${s}": Radio or 0–9`));
}
export function parseListRef(s) {
	const t = String(s ?? "").trim().toLowerCase();
	if (!t || /^(—|-|0|none|keine|alle|all)$/.test(t)) return 0;
	const i = ctx.lists().findIndex(l => l.name && l.name.toLowerCase() === t);
	if (i >= 0) return i + 1;
	const m = t.match(/^(\d+)(:|$)/);
	if (m && +m[1] >= 1 && +m[1] <= LIMITS.rxLists) return +m[1];
	throw new Error(tr(`RX-Liste „${s}“ gibt es nicht`, `RX list "${s}" unknown`));
}
// a list of talk groups; P in front of a number: a private ID
export function parseTgList(s) {
	const out = [];
	for (const p of String(s ?? "").split(/[\s,;]+/).filter(Boolean)) {
		const m = p.match(/^(P|ID)?(\d+)$/i), v = m ? +m[2] : 0;
		if (!m || v < 1 || v > ALL_ID) throw new Error(tr(`Talkgroup „${p}“: 1–16777215, einzelne ID mit P davor`, `Talk group "${p}": 1–16777215, a single ID with P in front`));
		if (!out.includes(m[1] ? -v : v)) out.push(m[1] ? -v : v);
	}
	if (out.length > LIMITS.rxListContacts) throw new Error(tr(`Höchstens ${LIMITS.rxListContacts} Talkgroups pro Liste`, `At most ${LIMITS.rxListContacts} talk groups per list`));
	return out;
}
export const listText = tg => tg.map(v => v < 0 ? "P" + -v : String(v)).join(", ");
const listLabel = n => n ? `${n}: ${ctx.lists()[n - 1]?.name || tr("Liste ", "List ") + n}` : "—";

const CTCSS = [670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109, 1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462, 1500,
	1567, 1598, 1622, 1655, 1679, 1713, 1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291, 2336, 2418, 2503, 2541];
const OFF = tr("Aus", "Off"), RADIO = tr("Gerät", "Radio"), YES = tr("Ja", "Yes"), NO = tr("Nein", "No");
const TONE_OPTS = [["0", "", OFF, ""], ...CTCSS.map(v => [String(v), toneTxt(v), null, "CTCSS"]),
	...DCS.map(c => [String(0x8000 | c), toneTxt(0x8000 | c), null, tr("DCS normal", "DCS normal")]), ...DCS.map(c => [String(0xC000 | c), toneTxt(0xC000 | c), null, tr("DCS invertiert", "DCS inverted")])];
const toneIssue = v => (v & 0x8000) && !DCS_SET.has(v & 0x1FF) ? ["warn", tr("Kein üblicher DCS-Code", "Not a standard DCS code")] : null;
const naFM = c => !isFM(c), naDMR = c => !isDMR(c), naTX = c => isAM(c) || isOther(c);
const CALL_OPTS = [["G", tr("Gruppe", "Group")], ["P", tr("Privat", "Private")], ["A", tr("Alle", "All")]];
const callAlias = t => /^(g|group|grp|gruppe|tg)/.test(t) || !t ? "G" : /^(p|private|privat|pc|einzel|unit)/.test(t) ? "P" : /^(a|all|alle)/.test(t) ? "A" : undefined;
const WIDE_OPTS = [["1", "25"], ["0", "12.5"]];
const CC_OPTS = Array.from({ length: 16 }, (_, i) => [String(i), String(i)]);
const TS_OPTS = [["1", "1"], ["2", "2"]];
const SQ_OPTS = [["0", RADIO], ...Array.from({ length: 10 }, (_, i) => [String(i + 1), String(i)])];
const SCAN_OPTS = [["0", YES], ["1", NO]];
export const PW_OPTS = [["0", RADIO], ["1", "L-"], ["2", "L"], ["3", "M"], ["4", "M+"], ["5", "H"]];
const setName = max => (c, s) => { if (ascii(s).length > max) { NOTE.cut++; NOTE.max = max; } c.name = ascii(s, max); };
const CODE_WHAT = tr("P25: NAC · NXDN: RAN · YSF: DG-ID · M17: CAN. Anderer Wert zum Senden mit Schrägstrich, z. B. 293/F01",
	"P25: NAC · NXDN: RAN · YSF: DG-ID · M17: CAN. A different one for transmit after a slash, e.g. 293/F01");

export const ZCOLS = [
	{ k: "name", l: "Name", max: LIMITS.name, w: 10.5, get: c => c.name, set: setName(LIMITS.name), chk: c => !c.name ? ["bad", tr("Der Name fehlt", "The name is missing")] : null },
	{ k: "rx", l: "RX MHz", w: 6.4, num: 1, get: c => fmtMHz(c.rx), set: (c, s) => setRx(c, parseMHz(s)), sortv: c => c.rx,
		chk: c => !c.rx ? ["bad", tr("Die RX-Frequenz fehlt", "RX frequency missing")] : !inBand(c.rx) && !(isAM(c) && inAir(c.rx)) ? ["warn", tr("Außerhalb von 136–174 / 400–480 MHz", "Outside 136–174 / 400–480 MHz")] : null },
	{ k: "tx", l: "TX MHz", w: 6.4, num: 1, na: naTX, get: c => c.tx ? fmtMHz(c.tx) : c.rx ? tr("nur RX", "RX only") : "", set: (c, s) => { c.tx = parseTx(c, s); }, sortv: c => c.tx,
		chk: c => c.tx && !inBand(c.tx) ? ["warn", tr("Senden geht nur auf 136–174 / 400–480 MHz", "Transmit only possible on 136–174 / 400–480 MHz")] : null },
	{ k: "off", l: tr("Ablage", "Offset"), w: 6.4, num: 1, na: naTX, get: offTxt, set: (c, s) => { c.tx = parseOff(c, s); }, sortv: c => c.tx ? c.tx - c.rx : -1e12 },
	{ k: "mode", l: "Mode", w: 7, sel: () => MODE_OPTS, get: c => c.mode.replace(/^\*/, ""), set: setMode, sortv: c => c.mode.toLowerCase(),
		chk: c => isOther(c) ? ["warn", tr("Diese Betriebsart bleibt, wie sie ist. Andere Werte davon ändert dieser Editor nicht.", "This mode stays as it is; this editor does not change its other values.")] : null },
	{ k: "wide", l: "kHz", also: ["Bandwidth"], tip: tr("Bandbreite", "Bandwidth"), w: 3.6, sel: () => WIDE_OPTS, get: c => c.wide ? "25" : "12.5", set: (c, s) => { c.wide = parseWide(s); }, na: naFM },
	{ k: "rt", l: tr("RX-Ton", "RX tone"), also: ["RX tone"], w: 5.4, sel: () => TONE_OPTS, free: 1, get: c => toneTxt(c.rt), set: (c, s) => { c.rt = toneParse(s); }, na: naFM, chk: c => toneIssue(c.rt), sortv: c => c.rt },
	{ k: "tt", l: tr("TX-Ton", "TX tone"), also: ["TX tone"], w: 5.4, sel: () => TONE_OPTS, free: 1, get: c => toneTxt(c.tt), set: (c, s) => { c.tt = toneParse(s); }, na: naFM, chk: c => toneIssue(c.tt), sortv: c => c.tt },
	{ k: "tg", l: "TG/ID", w: 5.6, num: 1, get: c => c.call === "A" && hasTG(c) ? tr("alle", "all") : c.tg ? String(c.tg) : "", set: (c, s) => {
		if (/^(all|alle)$/i.test(String(s).trim())) { c.call = "A"; c.tg = ALL_ID; return; }
		c.tg = parseInt0(s, ALL_ID, "TG/ID"); if (c.call === "A") c.call = "G"; }, na: c => !hasTG(c), sortv: c => c.tg,
		chk: c => isDMR(c) && !c.tg && c.tx ? ["warn", tr("Ohne Talkgroup oder ID kann der Kanal nicht senden", "Without a talk group or ID the channel can't transmit")] : c.call === "G" && !isDMR(c) && c.tg > 65535 ? ["warn", tr("P25 und NXDN: höchstens 65535", "P25 and NXDN: at most 65535")] : null },
	{ k: "call", l: tr("Ruf", "Call"), also: ["Call"], w: 5, sel: () => CALL_OPTS, get: c => CALL_OPTS.find(o => o[0] === c.call)[1],
		set: (c, s) => { c.call = pick(CALL_OPTS, s, callAlias, tr("Ruf", "Call")); if (c.call === "A") c.tg = ALL_ID; else if (c.tg === ALL_ID) c.tg = 0; }, na: c => !hasTG(c) },
	{ k: "cc", l: "CC", tip: "Color Code", w: 3.2, num: 1, sel: () => CC_OPTS, get: c => String(c.cc), set: (c, s) => { c.cc = String(s).trim() === "" ? 1 : parseInt0(s, 15, "Color Code"); }, na: naDMR, sortv: c => c.cc },
	{ k: "ts", l: "TS", tip: tr("Zeitschlitz", "Timeslot"), w: 3.2, num: 1, sel: () => TS_OPTS, get: c => String(c.ts), set: (c, s) => { c.ts = pick(TS_OPTS, String(s).replace(/^(ts|slot|zeitschlitz)\s*/i, ""), t => t === "" ? "1" : undefined, "TS") === "2" ? 2 : 1; }, na: naDMR },
	{ k: "rxl", l: tr("Liste", "List"), also: ["RX-Liste"], tip: tr("RX-Liste", "RX list"), w: 6, sel: () => [["0", "—"], ...ctx.lists().map((l, i) => [String(i + 1), listLabel(i + 1), l]).filter(o => o[2].name || o[2].tg.length).map(o => o.slice(0, 2))], get: c => listLabel(c.rxl),
		set: (c, s) => { c.rxl = parseListRef(s); }, na: c => !hasList(c), sortv: c => c.rxl,
		chk: c => c.rxl && !ctx.lists()[c.rxl - 1]?.tg.length ? ["warn", tr("Diese RX-Liste ist leer", "This RX list is empty")] : null },
	{ k: "code", l: "Code", tip: CODE_WHAT, w: 5.2, get: c => c.code, set: (c, s) => { c.code = parseCode(c.mode, s); }, na: c => !hasCode(c) },
	{ k: "to", l: tr("Ziel", "To"), also: ["To", "Ziel"], tip: tr("M17 und YSF: Ziel-Rufzeichen (ALL: alle) · DSTAR: URCALL (leer: CQCQCQ)", "M17 and YSF: destination call sign (ALL: everybody) · DSTAR: URCALL (empty: CQCQCQ)"), w: 7, max: 10,
		get: c => c.to, set: (c, s) => { c.to = parseTo(c.mode, s); }, na: c => !hasTo(c) },
	{ k: "r1", l: "RPT1", tip: tr("Relais mit Modul, z. B. OE4XUB B; leer: direkt", "Repeater with module, e.g. OE4XUB B; empty: direct"), w: 6.6, max: 8, get: c => c.r1, set: (c, s) => { c.r1 = parseRpt(s, "RPT1"); }, na: c => c.mode !== "DSTAR",
		chk: c => !c.r1 && c.r2 ? ["bad", tr("RPT1 und RPT2 gehören zusammen", "RPT1 and RPT2 go together")] : null },
	{ k: "r2", l: "RPT2", tip: tr("Gateway, z. B. OE4XUB G; leer: direkt", "Gateway, e.g. OE4XUB G; empty: direct"), w: 6.6, max: 8, get: c => c.r2, set: (c, s) => { c.r2 = parseRpt(s, "RPT2"); }, na: c => c.mode !== "DSTAR",
		chk: c => !c.r2 && c.r1 ? ["bad", tr("RPT1 und RPT2 gehören zusammen", "RPT1 and RPT2 go together")] : null },
	{ k: "sq", l: "SQ", tip: "Squelch", w: 4.6, sel: () => SQ_OPTS, get: c => SQ_OPTS[c.sq][1], set: (c, s) => { c.sq = parseSq(s); }, na: naFM, sortv: c => c.sq },
	{ k: "pw", l: "PWR", also: ["Leistung", "Power"], tip: tr("Sendeleistung", "Transmit power"), w: 4.6, na: naTX, sel: () => PW_OPTS, get: c => PW_OPTS[c.pw][1], set: (c, s) => { c.pw = parsePower(s); }, sortv: c => c.pw },
	{ k: "skip", l: "Scan", w: 4, sel: () => SCAN_OPTS, get: c => c.skip ? NO : YES, set: (c, s) => { c.skip = pick(SCAN_OPTS, s, t => /^(1|true|ja|yes|j|y|x|scan|on|an)$/.test(t) || !t ? "0" : /^(0|false|no|n|nein|skip|s|off|aus)$/.test(t) ? "1" : undefined, "Scan") === "1"; }, sortv: c => c.skip ? 1 : 0 },
];
const nUse = n => n ? tr(`${n} ${n === 1 ? "Kanal" : "Kanäle"}`, `${n} channel${n === 1 ? "" : "s"}`) : "";
export const LCOLS = [
	{ k: "name", l: "Name", max: LIMITS.name, w: 10, get: l => l.name, set: setName(LIMITS.name) },
	{ k: "tg", l: tr("Talkgroups (bis 32, mit Komma getrennt)", "Talk groups (up to 32, comma separated)"), w: 34, get: l => listText(l.tg), set: (l, s) => { l.tg = parseTgList(s); } },
	{ k: "n", l: tr("Anzahl", "Count"), w: 4.5, ro: 1, num: 1, get: l => l.tg.length ? String(l.tg.length) : "" },
	{ k: "use", l: tr("Benutzt von", "Used by"), w: 8, ro: 1, num: 1, get: (l, i) => nUse(ctx.use()[i]) },
];
export const TCOLS = [
	{ k: "name", l: "Name", max: LIMITS.name, w: 14, get: t => t.name, set: setName(LIMITS.name), chk: t => !t.name ? ["warn", tr("Ohne Namen: TG und Nummer", "No name: TG and number")] : null },
	{ k: "id", l: "TG/ID", w: 9, num: 1, na: t => t.call === "A", get: t => t.id ? String(t.id) : "", set: (t, s) => { t.id = parseInt0(s, ALL_ID, "TG/ID"); }, sortv: t => t.id,
		chk: t => !t.id ? ["bad", tr("Die Nummer fehlt", "The number is missing")] : ctx.tgs().get(t.call + t.id) > 1 ? ["warn", tr("Diese Nummer gibt es mehrmals", "This number is here more than once")] : null },
	{ k: "call", l: tr("Ruf", "Call"), w: 8, sel: () => CALL_OPTS, get: t => CALL_OPTS.find(o => o[0] === t.call)[1], set: (t, s) => { t.call = pick(CALL_OPTS, s, callAlias, tr("Ruf", "Call")); if (t.call === "A") t.id = ALL_ID; else if (t.id === ALL_ID) t.id = 0; } },
	{ k: "use", l: tr("Benutzt von", "Used by"), w: 10, ro: 1, num: 1, get: t => nUse(ctx.tgUse().get(t.call + t.id)) },
];
export function cellIssue(col, row) { if (col.na && col.na(row)) return null; return col.chk ? col.chk(row) : null; }
export function countIssues(rows, cols) {
	let bad = 0, warn = 0;
	for (const r of rows) for (const c of cols) { const i = cellIssue(c, r); if (i) i[0] === "bad" ? bad++ : warn++; }
	return { bad, warn };
}

// ---- CSV: import (CHIRP, repeater lists, most CPS exports, matched by column name) and export ----
const norm = s => String(s ?? "").toLowerCase().replace(/ä/g, "ae").replace(/ö/g, "oe").replace(/ü/g, "ue").replace(/[^a-z0-9]/g, "");
const HEAD = {
	zone: ["zone", "zonename", "zonen", "zoneliste"],
	name: ["name", "channelname", "kanalname", "kanal", "alias", "chname", "channelalias", "memoryname"],
	location: ["location", "standort", "ort", "city", "stadt", "callsign"],
	rx: ["rxmhz", "rx", "rxfrequency", "rxfrequencymhz", "rxfreq", "rxfreqmhz", "receivefrequency", "frequency", "frequenz", "frequencymhz", "outputfreq", "outputfrequency", "output", "downlink", "empfang", "empfangsfrequenz", "rxfrequenz", "freq"],
	tx: ["txmhz", "tx", "txfrequency", "txfrequencymhz", "txfreq", "txfreqmhz", "transmitfrequency", "inputfreq", "inputfrequency", "input", "uplink", "senden", "sendefrequenz", "txfrequenz"],
	duplex: ["duplex", "shift", "richtung"], offset: ["offset", "ablage", "offsetmhz"],
	mode: ["mode", "betriebsart", "channeltype", "kanaltyp", "type", "typ", "channelmode"],
	wide: ["wide", "bandwidth", "bandbreite", "bw", "channelbandwidth", "breite"],
	rt: ["rxtone", "rxctcssdcs", "rxctcss", "rxsubtone", "rxton", "decode", "ctcdcsdecode", "ctcssdcsdecode", "downlinktone", "rxqt", "rxcode", "decoding"],
	tt: ["txtone", "txctcssdcs", "txctcss", "txsubtone", "txton", "encode", "ctcdcsencode", "ctcssdcsencode", "uplinktone", "txqt", "txcode", "ctcss", "pl", "tonefrequency", "subton", "encoding"],
	code: ["code", "nac", "ran", "dgid", "can"], to: ["to", "ziel", "urcall", "destination"], r1: ["rpt1", "rpt1call"], r2: ["rpt2", "rpt2call"],
	tg: ["tgid", "tg", "talkgroup", "talkgroupid", "tgnumber", "contactid", "callid", "txcontact", "contact"],
	call: ["call", "calltype", "ruf", "ruftyp"],
	cc: ["cc", "colorcode", "colourcode", "farbcode"],
	ts: ["ts", "timeslot", "slot", "zeitschlitz", "repeaterslot"],
	rxl: ["rxlist", "rxgrouplist", "rxliste", "rxgroup", "grouplist", "rxtglist"],
	sq: ["sq", "squelch", "squelchlevel", "sql"],
	pw: ["power", "leistung", "txpower", "pwr", "powerlevel"],
	chirpTone: ["tone"], rTone: ["rtonefreq"], cTone: ["ctonefreq"], dtcs: ["dtcscode"], rxdtcs: ["rxdtcscode"], pol: ["dtcspolarity"], cross: ["crossmode"],
	skip: ["skip"],
};
export function readCSV(text, fileName) {
	text = String(text).replace(/^﻿/, "");
	const first = text.split(/\r?\n/, 1)[0];
	const d = [",", ";", "\t"].map(x => [x, first.split(x).length]).sort((a, b) => b[1] - a[1])[0][0];
	const rows = parseDelimited(text.replace(/\r\n?/g, "\n"), d).filter(r => r.some(c => c.trim() !== ""));
	if (rows.length < 2) throw new Error(tr("Die Datei enthält keine Kanäle (nötig sind eine Kopfzeile und mindestens eine Zeile).", "The file contains no channels (a header row plus at least one row is needed)."));
	const head = rows[0].map(norm), col = {};
	for (const [key, names] of Object.entries(HEAD)) { const i = head.findIndex(x => names.includes(x)); if (i >= 0) col[key] = i; }
	// "Call" in a repeater list is the call sign, in a WaveX export the call type
	if (col.call != null && !rows.slice(1, 30).every(r => /^\s*(g|p|group|private|gruppe|privat|group ?call|private ?call|)\s*$/i.test(r[col.call] || ""))) { col.callsign = col.call; delete col.call; }
	if (col.rx == null) throw new Error(tr("Keine Spalte mit Frequenzen gefunden (z. B. „Frequency“, „RX MHz“, „Output Freq“).", "No frequency column found (e.g. \"Frequency\", \"RX MHz\", \"Output Freq\")."));
	const chirp = col.rTone != null || col.cross != null;
	if (!chirp && col.tt == null && col.chirpTone != null) col.tt = col.chirpTone;
	const kind = chirp ? "CHIRP" : head.includes("outputfreq") ? tr("Relaisliste", "Repeater list") : head.includes("rxmhz") ? "EasyDV" : "CSV";
	const out = [], problems = [];
	const get = (r, k) => col[k] != null ? String(r[col[k]] ?? "").trim() : "";
	rows.slice(1).forEach((r, li) => {
		const line = li + 2, c = newCh({ wide: true }), warn = m => problems.push(tr(`Zeile ${line}: ${m}`, `Line ${line}: ${m}`));
		const tryset = (fn, what) => { try { fn(); } catch (e) { warn(e.message || what); } };
		// mode first (it decides which fields apply)
		const modeTxt = get(r, "mode");
		if (modeTxt) { try { setMode(c, modeTxt); } catch (e) { warn(e.message + tr(" – übersprungen", " – skipped")); return; } }
		try { c.rx = parseMHz(get(r, "rx")); } catch (e) { warn(e.message + tr(" – übersprungen", " – skipped")); return; }
		if (!c.rx) { warn(tr("keine RX-Frequenz – übersprungen", "no RX frequency – skipped")); return; }
		c.tx = isAM(c) ? 0 : c.rx;
		const dup = get(r, "duplex").toLowerCase(), off = get(r, "offset");
		if (isAM(c)) { /* receive only */ }
		else if (col.duplex != null && chirp) {
			if (dup === "off") c.tx = 0;
			else if (dup === "split") tryset(() => { c.tx = parseMHz(off); });
			else if ((dup === "+" || dup === "-") && off) tryset(() => { c.tx = offsetTx(c, dup + off); });
		} else if (get(r, "tx")) tryset(() => { c.tx = parseTx(c, get(r, "tx")); });
		else if (dup && off) tryset(() => { c.tx = offsetTx(c, (dup.startsWith("-") ? "-" : "+") + off); });
		else if (off && /^[+-]/.test(off)) tryset(() => { c.tx = offsetTx(c, off); });
		c.skip = /^(s|skip|1|yes|ja|x|true)$/i.test(get(r, "skip"));	// CHIRP "S", the WaveX CSV "S": left out of scans
		if (!isFM(c)) c.wide = false;
		if (!isFM(c)) { /* no tones */ }
		else if (chirp) tryset(() => chirpTones(c, r, col));
		else {
			if (get(r, "rt")) tryset(() => { c.rt = toneParse(get(r, "rt")); });
			if (get(r, "tt")) tryset(() => { c.tt = toneParse(get(r, "tt")); });
		}
		if (get(r, "wide") && isFM(c)) tryset(() => { c.wide = parseWide(get(r, "wide")); });
		if (/^nfm$/i.test(modeTxt)) c.wide = false;
		if (get(r, "tg") && hasTG(c)) { const t = get(r, "tg").replace(/^tg\s*/i, ""); if (/^\d+$/.test(t)) tryset(() => { c.tg = parseInt0(t, ALL_ID, "TG/ID"); }); else warn(tr(`TG „${get(r, "tg")}“ ist keine Zahl`, `TG "${get(r, "tg")}" is not a number`)); }
		if (get(r, "call") && hasTG(c)) tryset(() => ZCOLS.find(x => x.k === "call").set(c, get(r, "call")));
		if (get(r, "cc")) tryset(() => { c.cc = parseInt0(get(r, "cc"), 15, "Color Code"); });
		if (get(r, "ts")) tryset(() => ZCOLS.find(x => x.k === "ts").set(c, get(r, "ts")));
		if (get(r, "rxl") && hasList(c)) tryset(() => { c.rxl = parseListRef(get(r, "rxl")); });
		if (get(r, "code") && hasCode(c)) tryset(() => { c.code = parseCode(c.mode, get(r, "code")); });
		if (get(r, "to") && hasTo(c)) tryset(() => { c.to = parseTo(c.mode, get(r, "to")); });
		if (c.mode === "DSTAR") for (const k of ["r1", "r2"]) if (get(r, k)) tryset(() => { c[k] = parseRpt(get(r, k), k === "r1" ? "RPT1" : "RPT2"); });
		if (get(r, "sq") && !/^(radio|default)$/i.test(get(r, "sq"))) tryset(() => { const s = get(r, "sq"); c.sq = /^\d$/.test(s) ? +s + 1 : parseSq(s); });
		if (get(r, "pw")) tryset(() => { c.pw = parsePower(get(r, "pw")); });
		let name = get(r, "name");
		if (!name && col.location != null && !/^\d+$/.test(get(r, "location"))) name = get(r, "location");
		if (!name && col.callsign != null) name = get(r, "callsign");
		if (!name) name = trimNum((c.rx / 1e6).toFixed(5));
		const nm = ascii(name, LIMITS.name); if (ascii(name).length > LIMITS.name) warn(tr(`Name „${name}“ auf ${LIMITS.name} Zeichen gekürzt`, `Name "${name}" shortened to ${LIMITS.name} characters`));
		c.name = nm;
		out.push({ zone: get(r, "zone"), ch: c });
	});
	return { kind, items: out, problems, fileName, hasZone: col.zone != null && out.some(x => x.zone) };
}
function chirpTones(c, r, col) {
	const g = k => col[k] != null ? String(r[col[k]] ?? "").trim() : "";
	const mode = g("chirpTone"), pol = (g("pol") || "NN").toUpperCase();
	const ct = s => s ? toneParse(s) : 0;
	const dcs = (code, p) => code ? 0x8000 | parseInt(code, 8) | (p === "R" || p === "I" ? 0x4000 : 0) : 0;
	const dtx = dcs(g("dtcs"), pol[0]), drx = dcs(g("rxdtcs") || g("dtcs"), pol[1] || pol[0]);
	c.rt = 0; c.tt = 0;
	if (mode === "Tone") c.tt = ct(g("rTone"));
	else if (mode === "TSQL") { c.tt = c.rt = ct(g("cTone") || g("rTone")); }
	else if (mode === "DTCS") { c.tt = dtx; c.rt = dcs(g("dtcs"), pol[1] || pol[0]); }
	else if (mode === "Cross") {
		const [a, b] = (g("cross") || "Tone->Tone").split("->");
		if (a === "Tone") c.tt = ct(g("rTone")); else if (a === "DTCS") c.tt = dtx;
		if (b === "Tone") c.rt = ct(g("cTone")); else if (b === "DTCS") c.rt = drx;
	}
}
function csvLine(a) { return a.map(v => { v = String(v ?? ""); return /[",;\r\n]/.test(v) ? '"' + v.replace(/"/g, '""') + '"' : v; }).join(","); }
const CSV_HEAD = ["Zone", "Name", "RX MHz", "TX MHz", "Mode", "Bandwidth", "RX tone", "TX tone", "TG / ID", "Call", "CC", "TS", "RX list", "Code", "To", "RPT1", "RPT2", "SQ", "Power", "Skip"];
export function exportCSV(zones) {
	const L = [csvLine(CSV_HEAD)];
	for (const z of zones) for (const c of z.ch) if (!isOther(c)) L.push(csvLine([z.name, c.name, fmtMHz(c.rx), c.tx ? fmtMHz(c.tx) : "0", c.mode, isFM(c) ? c.wide ? "25" : "12.5" : "", toneTxt(c.rt), toneTxt(c.tt),
		hasTG(c) && c.tg ? c.tg : "", hasTG(c) ? { G: "Group", P: "Private", A: "All" }[c.call] : "", isDMR(c) ? c.cc : "", isDMR(c) ? c.ts : "", hasList(c) && c.rxl ? c.rxl : "", c.code, c.to, c.r1, c.r2,
		c.sq ? c.sq - 1 : "", c.pw ? PW_OPTS[c.pw][1] : "", c.skip ? "S" : ""]));
	return L.join("\r\n") + "\r\n";
}
const CHIRP_HEAD = ["Location", "Name", "Frequency", "Duplex", "Offset", "Tone", "rToneFreq", "cToneFreq", "DtcsCode", "DtcsPolarity", "RxDtcsCode", "CrossMode", "Mode", "TStep", "Skip", "Power", "Comment", "URCALL", "RPT1CALL", "RPT2CALL", "DVCODE"];
export function exportChirp(list) {
	const L = [csvLine(CHIRP_HEAD)]; let n = 0, skipped = 0;
	for (const c of list) {
		const mode = { AM: "AM", DSTAR: "DV", "YSF DN": "DN", "YSF VW": "DN", "YSF V/D-1": "DN", DMR: "DMR", P25: "P25", FM: c.wide ? "FM" : "NFM" }[c.mode];
		if (!mode) { skipped++; continue; }
		let dup = "", off = "0.000000";
		if (!c.tx) dup = "off";
		else if (c.tx !== c.rx) { const d = c.tx - c.rx; if (Math.abs(d) <= 70e6) { dup = d > 0 ? "+" : "-"; off = (Math.abs(d) / 1e6).toFixed(6); } else { dup = "split"; off = (c.tx / 1e6).toFixed(6); } }
		const ctcss = v => v && !(v & 0x8000), dcsv = v => v & 0x8000, code = v => (v & 0x1FF).toString(8).padStart(3, "0"), p = v => v & 0x4000 ? "R" : "N";
		let tone = "", r = "88.5", ct = "88.5", dc = "023", rdc = "023", pol = "NN", cross = "Tone->Tone";
		const { rt, tt } = c;
		if (!rt && !tt) tone = "";
		else if (ctcss(tt) && !rt) { tone = "Tone"; r = toneTxt(tt); }
		else if (ctcss(tt) && tt === rt) { tone = "TSQL"; r = ct = toneTxt(tt); }
		else if (dcsv(tt) && dcsv(rt) && (tt & 0x1FF) === (rt & 0x1FF)) { tone = "DTCS"; dc = rdc = code(tt); pol = p(tt) + p(rt); }
		else {
			tone = "Cross";
			const a = ctcss(tt) ? "Tone" : dcsv(tt) ? "DTCS" : "", b = ctcss(rt) ? "Tone" : dcsv(rt) ? "DTCS" : "";
			cross = `${a}->${b}`;
			if (ctcss(tt)) r = toneTxt(tt); if (ctcss(rt)) ct = toneTxt(rt);
			if (dcsv(tt)) dc = code(tt); if (dcsv(rt)) rdc = code(rt);
			pol = (dcsv(tt) ? p(tt) : "N") + (dcsv(rt) ? p(rt) : "N");
		}
		L.push(csvLine([n++, c.name, (c.rx / 1e6).toFixed(6), dup, off, tone, r, ct, dc, pol, rdc, cross, mode, "5.00", c.skip ? "S" : "", ["High", "Low", "Low", "Mid", "Mid", "High"][c.pw], "", c.mode === "DSTAR" ? c.to || "CQCQCQ" : "", c.r1, c.r2, ""]));
	}
	return { text: L.join("\r\n") + "\r\n", n, skipped };
}
