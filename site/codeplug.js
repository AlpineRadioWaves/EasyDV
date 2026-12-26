// EasyDV site: the codeplug editor. Zones and channels in a spreadsheet, CSV and CHIRP files, and the radio over its cable
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW; from the DM-32UV WaveX Codeplug Editor, whose look comes from the RadioFoundry editor
import { tr, clone, clamp, ascii, LIMITS, fmtMHz, toneTxt, newCh, newTg, emptyState, sanitize, fromWavex, toState, apply, addTo, unite,
	isOther, isFM, isAM, isDMR, hasTG, hasList, hasCode, hasTo, CODE_NAME, TONES, MIC_MODES, STATIONS, stationOk, THEME_ROLES, THEME_PRESETS, QUICK, QUICK_OWN } from "./cps-model.js?v=11";
import { $, $$, h, toast, download, Grid } from "./cps-grid.js?v=8";
import { ctx, ZCOLS, LCOLS, TCOLS, countIssues, readCSV, exportCSV, exportChirp } from "./cps-cols.js?v=9";
import { identify, readImage, writeImage } from "./cps-radio.js?v=4";
import { decode, empty } from "../flasher/js/codeplug/model.js";
import { CodeplugImage } from "../flasher/js/codeplug/image.js";
import { classify } from "../flasher/js/codeplug/detect.js";
import { DM32_STOCK, importStock } from "../flasher/js/codeplug/stock_baofeng.js";
import { SerialStream, knownRadioPort, serialSupported } from "../flasher/js/flasher/link.js";
import { serialApi } from "../flasher/js/flasher/usbserial.js";
import { CABLES } from "../flasher/js/flasher/adapter.js";

const STORE = "easydv-codeplug", NAME = LIMITS.name;
const store = { get(k) { try { return localStorage.getItem(STORE + k); } catch { return null; } }, set(k, v) { try { v == null ? localStorage.removeItem(STORE + k) : localStorage.setItem(STORE + k, v); return true; } catch { return false; } } };
const ctrl = tr("Strg", "Ctrl"), del = tr("Entf", "Del"), ins = tr("Einfg", "Ins"), shiftK = tr("Umschalt", "Shift");
const nCh = n => tr(`${n} ${n === 1 ? "Kanal" : "Kanäle"}`, `${n} channel${n === 1 ? "" : "s"}`), nZ = n => tr(`${n} ${n === 1 ? "Zone" : "Zonen"}`, `${n} zone${n === 1 ? "" : "s"}`);
const today = () => { const d = new Date(), p = n => String(n).padStart(2, "0"); return `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}`; };
const baseName = n => String(n || "").replace(/\.[^.]+$/, "");
const LOOSE = tr("(ohne Zone)", "(no zone)");
const active = () => !$("#t-codeplug").hidden;

// ---- the page ----
const B = (act, text, o = {}) => h("button", { type: "button", class: "btn " + (o.c ?? ""), "data-act": act, title: o.t, "aria-label": o.icon ? o.t : null, id: o.id }, text, o.k ? h("kbd", null, o.k) : null);
const icon = (act, text, t, c = "") => B(act, text, { t, icon: 1, c: "btn-icon " + c });
const menu = (id, text, items, c = "", sc = "") => h("details", { class: "ed-menu " + c, id }, h("summary", { class: "btn " + sc }, text), h("div", { class: "ed-menu-list" }, items));
const lbl = t => h("div", { class: "lbl", text: t });

const ME_ROWS = [["name", tr("Rufzeichen", "Call sign"), LIMITS.radioName, tr("auch MYCALL für DSTAR", "also MYCALL for DSTAR")], ["id", tr("DMR-ID", "DMR ID"), 8], ["nx", tr("NXDN-ID", "NXDN ID"), 5], ["p25", tr("P25-ID", "P25 ID"), 8],
	["m17", tr("M17-Rufzeichen", "M17 call sign"), 9], ["ysf", tr("YSF-Rufzeichen", "YSF call sign"), 10], ["l1", tr("Startzeile 1", "Start line 1"), 16], ["l2", tr("Startzeile 2", "Start line 2"), 16]];

const AS = ["", tr("wie im Gerät", "as in the radio")];
const HANG = [AS, ["0", tr("Gerät (Standard)", "radio's default")], ...Array.from({ length: 20 }, (_, i) => [String(i + 1), `${String((i + 1) / 2).replace(".", tr(",", "."))} s`])];
const ONOFF = [AS, ["1", tr("ein", "on")], ["0", tr("aus", "off")]];
// EasyDV's FM RADIO and AIR BAND stations on the Radio tab: a list each, or "as in the radio" until read or started
const STATION_BOX = {
	fm: [tr("UKW-Radio", "FM radio"), tr("Sender für FM RADIO (2 lang): 64–108 MHz, Namen bis 8 Zeichen. Gilt nach dem nächsten Einschalten.", "Stations of FM RADIO (2 held): 64–108 MHz, names up to 8 characters. In use from the next power-on.")],
	air: [tr("Flugfunk", "Air band"), tr("Stationen für AIR BAND (2 lang, nochmals 2): 108–136,995 MHz, wie gerufen (118,705), Namen bis 10 Zeichen. Gilt nach dem nächsten Einschalten.", "Stations of AIR BAND (2 held, 2 again): 108–136.995 MHz as called (118.705), names up to 10 characters. In use from the next power-on.")],
};
const stationMHz = (kind, f) => (f / 1000).toFixed(kind === "air" ? 3 : 1).replace(".", tr(",", "."));
const stationBox = kind => h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, STATION_BOX[kind][0]), h("div", { id: "rs-" + kind }),
	h("p", { class: "muted tiny" }, STATION_BOX[kind][1]));
// The CUSTOM theme on the Radio tab: a preview, a color for each role, ready-made ones; null: as the radio has them
const THEME_NAMES = {
	bg: [tr("Hintergrund", "Background"), tr("auch die Schrift auf dem Akzent", "also the text on the accent")],
	text: [tr("Schrift", "Text"), tr("Werte, Rufzeichen", "values, call signs")],
	panel: [tr("Flächen", "Panels"), tr("Zeilen des Seitenmenüs", "the side menu's rows")],
	gray: [tr("Beschriftung", "Labels"), tr("Nebensächliches", "what matters less")],
	accent: [tr("Akzent", "Accent"), tr("Frequenz, Auswahl, Rahmen", "frequency, selection, frames")],
	soft: [tr("Akzent gedämpft", "Accent, dimmed"), tr("hinter der Frequenz", "behind the frequency")],
	red: [tr("Rot", "Red"), tr("Senden, Warnungen", "transmit, warnings")],
	green: [tr("Grün", "Green"), tr("Empfang, AUTO", "receive, AUTO")],
};
const PRESET_NAMES = { whiteOnBlack: tr("Weiß auf Schwarz", "White on black"), orange: tr("Orange (wie Standard)", "Orange (as standard)"),
	blue: tr("Blau", "Blue"), green: tr("Grün", "Green"), night: tr("Nacht (rot)", "Night (red)") };
// EasyDV: the messenger's quick texts on the Radio tab (# in a chat); null: as the radio has them
const quickBox = () => h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Kurztexte des Messengers", "The messenger's quick texts")),
	h("div", { id: "rs-quick" }),
	h("p", { class: "muted tiny" }, tr("TOOLS > MESSENGER: # in einem Chat fügt einen davon ein, die Taste 1 bis 0 direkt. Bis zu 10, je 24 Zeichen.",
		"TOOLS > MESSENGER: # in a chat puts one of them in, keys 1 to 0 straight away. Up to 10, 24 characters each.")));
const themeBox = () => h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Eigene Farben (Theme CUSTOM)", "Own colors (theme CUSTOM)")),
	h("div", { id: "rs-theme" }),
	h("p", { class: "muted tiny" }, tr("Im Gerät unter SET > THEME > CUSTOM wählen. Ab Werk ist CUSTOM Weiß auf Schwarz. Zurück geht es jederzeit mit SET > THEME > ORANGE.",
		"Choose SET > THEME > CUSTOM on the radio. From the factory CUSTOM is white on black. SET > THEME > ORANGE always goes back.")));
// the contrast of two colors, 1 to 21 (WCAG)
const lum = c => { const n = parseInt(c.slice(1), 16); return [n >> 16, n >> 8 & 255, n & 255].map(x => { x /= 255; return x <= .03928 ? x / 12.92 : ((x + .055) / 1.055) ** 2.4; }).reduce((a, x, i) => a + x * [.2126, .7152, .0722][i], 0); };
const contrast = (a, b) => { const x = lum(a), y = lum(b); return (Math.max(x, y) + .05) / (Math.min(x, y) + .05); };
// the side menu's look, drawn small with the colors
function themePreview(cv, t) {
	const [bg, text, panel, gray, accent, soft, red, green] = t, c = cv.getContext("2d"), W = 240, H = 200;
	cv.width = W * 2; cv.height = H * 2; c.scale(2, 2);
	c.fillStyle = bg; c.fillRect(0, 0, W, H);
	const tx = (s, x, y, col, size = 13, bold = true) => { c.fillStyle = col; c.font = `${bold ? "700 " : ""}${size}px ui-monospace, Menlo, monospace`; c.fillText(s, x, y); };
	c.fillStyle = green; c.fillRect(0, 0, 22, 18); tx("RX", 3, 14, bg, 12);
	tx("DMR VFO A", 28, 14, text, 12); tx("84%", 208, 14, text, 11);
	const rows = ["AUTO", "DMR", "DST", "FM", "M17", "NXDN", "P25"];
	rows.forEach((r, i) => {
		const y = 22 + i * 24;
		c.fillStyle = i === 1 ? accent : i === 6 ? green : panel; c.fillRect(0, y, 46, 22);
		tx(r, 3, y + 16, i === 1 || i === 6 ? bg : text, 12);
	});
	c.strokeStyle = accent; c.lineWidth = 2; c.strokeRect(1, 23, 44, 20);
	c.fillStyle = soft; c.fillRect(50, 22, W - 50, 52);
	tx("438.95000", 56, 50, accent, 24); tx("TX 431.35000", 56, 68, text, 11);
	[["SHIFT", "-7.600"], ["COLOR CODE", "1"], ["TALKGROUP", "232"]].forEach(([k, v], i) => { const y = 96 + i * 22; tx(k, 56, y, gray, 11, false); c.textAlign = "right"; tx(v, 234, y, text, 12); c.textAlign = "left"; });
	c.fillStyle = red; c.fillRect(56, 164, 40, 18); tx("TX", 66, 178, bg, 12);
	c.fillStyle = accent; c.fillRect(0, H - 18, W, 18); tx("DMR HEARD", 84, H - 5, bg, 12);
}
const MIC = [AS, ...[-12, -9, -6, -3, 0, 3, 6, 12, 18].map((db, i) => [String(i + 1), `${i + 1}  (${db > 0 ? "+" : ""}${db} dB)`])];
const rsText = (rs, k) => {
	if (!rs) return "";
	if (k.startsWith("mic")) return rs.mic ? String(rs.mic[+k.slice(3)]) : "";
	const v = rs[k];
	return v == null ? "" : typeof v === "boolean" ? (v ? "1" : "0") : String(v);
};
const rsField = (k, l, opts) => h("label", { class: "devz-row" }, h("span", null, l), h("select", { "data-rs": k }, opts.map(([v, t]) => h("option", { value: v }, t))));

function page() {
	const meField = ([k, l, max, hint]) => h("label", { class: "devz-row" }, h("span", null, l, hint ? h("small", null, hint) : null), h("input", { type: "text", "data-me": k, maxlength: max, spellcheck: "false", autocomplete: "off" }));
	const row = (a, b) => h("tr", null, h("td", null, a), h("td", null, b));
	const K = t => h("kbd", null, t), C = t => h("code", null, t), li = (...a) => h("li", null, a), card = (t, ...a) => h("div", { class: "box" }, h("h3", null, t), h("ul", null, a));
	return [
		h("div", { class: "ed-head" }, h("div", { class: "ed-toolbar" },
			menu("menuFile", tr("Datei", "File"), [
				B("new", tr("Neu (leer)", "New (empty)")), B("open", tr("Öffnen …", "Open …"), { k: ctrl + "+O" }), B("save", tr("Projekt speichern (.json)", "Save project (.json)"), { k: ctrl + "+S" }),
				h("hr"), lbl("Import"), B("open", tr("CSV / CHIRP importieren …", "Import CSV / CHIRP …")),
				h("hr"), lbl("Export"), B("csvZone", tr("CSV – diese Zone", "CSV – current zone")), B("csvAll", tr("CSV – alle Zonen", "CSV – all zones")), B("chirpZone", tr("CHIRP-CSV – diese Zone", "CHIRP CSV – current zone"))]),
			B("open", "Import", { t: tr("CSV-Datei importieren (CHIRP, Relaisliste, EasyDV)", "Import a CSV file (CHIRP, repeater list, EasyDV)") }),
			h("span", { class: "ed-sep" }),
			B("read", tr("⇩ Aus Gerät lesen", "⇩ Read from radio"), { t: tr("Zonen, Kanäle, Talkgroups und RX-Listen aus dem Funkgerät lesen", "Read zones, channels, talk groups and RX lists from the radio") }),
			B("write", tr("⇧ Ins Gerät schreiben", "⇧ Write to radio"), { c: "btn-primary" }),
			h("span", { class: "ed-sep" }),
			icon("undo", "↶", tr(`Rückgängig (${ctrl}+Z)`, `Undo (${ctrl}+Z)`)), icon("redo", "↷", tr(`Wiederholen (${ctrl}+Y)`, `Redo (${ctrl}+Y)`))),
			h("div", { class: "ed-status muted", id: "ce-save" }, "–")),
		h("div", { id: "ce-messages" }),
		h("div", { class: "ed-tabs", role: "tablist" }, [["zones", tr("Zonen & Kanäle", "Zones & channels")], ["tgs", "Talkgroups"], ["lists", tr("RX-Listen", "RX lists")], ["radio", tr("Gerät", "Radio")], ["help", tr("Hilfe", "Help")]].map(([k, t], i) =>
			h("button", { type: "button", role: "tab", "data-p": k, "aria-selected": String(!i) }, t, k === "help" || k === "radio" ? null : h("span", { class: "ed-count", id: "cnt-" + k })))),
		h("div", { class: "panel", id: "p-zones" }, h("div", { class: "zones-layout" },
			h("div", { class: "zside" },
				h("div", { class: "zbox" },
					h("div", { class: "zbox-head" }, h("strong", null, tr("Zonen ", "Zones "), h("span", { class: "ed-count", id: "zCount" })), h("span", null, icon("zAdd", "+", tr("Neue Zone", "New zone"), "btn-primary"), " ", icon("zHide", "«", tr("Zonenliste einklappen (mehr Platz für die Tabelle)", "Collapse the zone list (more room for the table)"), "btn-quiet"))),
					h("ul", { id: "zlist", "aria-label": tr("Zonen", "Zones") }),
					h("div", { class: "zbox-tools" }, B("zDup", tr("Duplizieren", "Duplicate")), icon("zUp", "↑", tr("Zone nach oben", "Move zone up")), icon("zDown", "↓", tr("Zone nach unten", "Move zone down")), B("zDel", tr("Löschen", "Delete"), { c: "btn-danger" }))),
				h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Mein Gerät", "My radio")),
					h("p", { class: "muted tiny" }, tr("Rufzeichen, IDs und Einstellungen: Tab „Gerät“.", "Call sign, IDs and settings: the Radio tab.")), B("toRadio", tr("Gerät öffnen", "Open Radio")))),
			h("div", { class: "editor" },
				h("div", { class: "ed-bar" },
					h("h2", { class: "zone-title" }, B("zShow", tr("» Zonen", "» Zones"), { id: "zShow" }), h("span", { id: "zTitle" }), h("span", { class: "ed-count", id: "zChCount" })),
					h("div", { class: "ed-actions" },
						B("rowAdd", tr("+ Kanal", "+ Channel"), { t: tr(`Neuer Kanal unter der Markierung (${ins})`, `New channel below the selection (${ins})`) }), B("rowEdit", tr("✎ Bearbeiten", "✎ Edit"), { t: tr("Markierten Kanal im Dialog bearbeiten (Alt+Enter)", "Edit the selected channel in a dialog (Alt+Enter)") }),
						B("rowDup", tr("Duplizieren", "Duplicate"), { t: ctrl + "+J" }), icon("rowUp", "↑", tr("Nach oben (Alt+↑)", "Move up (Alt+↑)")), icon("rowDown", "↓", tr("Nach unten (Alt+↓)", "Move down (Alt+↓)")),
						menu("menuCopyTo", tr("Kopieren nach", "Copy to"), []), menu("menuMoveTo", tr("Verschieben nach", "Move to"), []),
						menu("menuSort", tr("Sortieren", "Sort"), [B("sortFreq", tr("Nach RX-Frequenz", "By RX frequency")), B("sortName", tr("Nach Name", "By name")), B("sortMode", tr("Nach Mode, dann Frequenz", "By mode, then frequency")), B("sortRev", tr("Reihenfolge umkehren", "Reverse the order")), h("hr"), B("zSortAll", tr("Alle Zonen nach Name", "Sort all zones by name"))], "ed-menu-right"),
						B("rowDel", tr("Löschen", "Delete"), { c: "btn-danger", t: tr(`Markierte Kanäle löschen (${ctrl}+${del})`, `Delete the selected channels (${ctrl}+${del})`) }),
						h("input", { class: "ed-filter", type: "search", id: "zFilter", placeholder: "Filter …", "aria-label": tr("Kanäle filtern", "Filter channels") }))),
				h("div", { id: "zGrid" }), h("div", { class: "ed-foot" }, h("span", { id: "zFoot" }), h("span", { id: "zTotals" }))))),
		h("div", { class: "panel", id: "p-tgs", hidden: true },
			h("div", { class: "ed-bar" }, h("p", { class: "muted" }, tr("Namen für Talkgroups und einzelne IDs (Kontakte im Gerät). Eine Nummer, die ein Kanal oder eine RX-Liste braucht und hier fehlt, legt der Editor beim Schreiben als „TG 232“ an.",
				"Names for talk groups and single IDs (the radio's contacts). A number that a channel or RX list needs and that is missing here is added as \"TG 232\" when writing.")),
			h("div", { class: "ed-actions" }, B("tAdd", "+ Talkgroup"), B("tDel", tr("Löschen", "Delete"), { c: "btn-danger" }), h("input", { class: "ed-filter", type: "search", id: "tFilter", placeholder: "Filter …", "aria-label": tr("Talkgroups filtern", "Filter talk groups") }))),
			h("div", { id: "tGrid" })),
		h("div", { class: "panel", id: "p-lists", hidden: true },
			h("p", { class: "muted" }, tr("Ein Kanal mit RX-Liste gibt nur die Talkgroups dieser Liste wieder, bis zu 32 pro Liste. Eine einzelne DMR-ID bekommt ein P davor, z. B. P2320001. Für DMR und P25.",
				"A channel with an RX list plays only the talk groups on that list, up to 32 per list. A single DMR ID has a P in front, e.g. P2320001. For DMR and P25.")),
			h("div", { id: "lGrid" })),
		h("div", { class: "panel", id: "p-radio", hidden: true },
			h("p", { class: "muted" }, tr("Was hier leer oder auf „wie im Gerät“ steht, bleibt im Funkgerät, wie es ist. Die Änderungen gehen mit „Ins Gerät schreiben“ hinein.",
				"What is empty or set to \"as in the radio\" here stays as the radio has it. The changes go in with \"Write to radio\".")),
			// in columns: the start screen over the identities, the mic gains over the tones, the air band over the FM radio,
			// the own colors
			h("div", { class: "rs-grid" },
				h("div", { class: "rs-col" },
					h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Startbildschirm", "Start screen")), ME_ROWS.slice(6).map(meField),
						h("div", { class: "devz-head rs-sub" }, "DMR"),
						rsField("gh", tr("Haltezeit Gruppenruf", "Group call hang time"), HANG), rsField("ph", tr("Haltezeit Einzelruf", "Private call hang time"), HANG)),
					h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Kennungen", "Identities")), ME_ROWS.slice(0, 6).map(meField))),
				h("div", { class: "rs-col" },
					h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Mic-Gain je Betriebsart", "Mic gain of each mode")),
						MIC_MODES.map((m, i) => rsField("mic" + i, m, MIC)),
						h("p", { class: "muted tiny" }, tr("5 ist normal, je Stufe 3 dB. Wie SET > MIC GAIN im Gerät; gilt nach dem nächsten Einschalten.", "5 is normal, 3 dB a step. As SET > MIC GAIN on the radio; in use from the next power-on."))),
					h("div", { class: "zbox devz" }, h("div", { class: "devz-head" }, tr("Signaltöne", "Signaling tones")),
						rsField("callEndTone", tr("Ende eines Anrufs", "End of a call"), ONOFF), rsField("totWarnTone", tr("Warnung Sendezeit", "Transmit time warning"), ONOFF),
						rsField("batteryTone", tr("Akku schwach", "Low battery"), ONOFF), rsField("txDenyTone", tr("Senden gesperrt", "Transmit denied"), ONOFF))),
				h("div", { class: "rs-col" }, stationBox("air"), stationBox("fm")),
				h("div", { class: "rs-col" }, themeBox(), quickBox()))),
		h("div", { class: "panel", id: "p-help", hidden: true }, h("div", { class: "help" },
			h("div", { class: "cards" },
				card(tr("Lesen & Schreiben", "Reading & writing"),
					li(tr("Programmierkabel anstecken, Funkgerät mit EasyDV normal einschalten. Chrome oder Edge am Computer.", "Plug in the programming cable, switch the radio with EasyDV on normally. Chrome or Edge on a computer.")),
					li(tr("Zuerst lesen, dann ändern, dann schreiben. So bleibt alles erhalten.", "Read first, then edit, then write. That way nothing gets lost.")),
					li(tr("Vor dem Schreiben liest der Editor das Gerät noch einmal, schreibt nur die Unterschiede und prüft sie.", "Before writing, the editor reads the radio again, writes only the differences and checks them.")),
					li(tr("Einstellungen, APRS, VFOs und die DMR-ID-Datenbank bleiben unverändert, die Radio- und Flugfunkstationen auch, solange sie unter „Gerät“ auf „wie im Gerät“ stehen.", "Settings, APRS, VFOs and the DMR ID database stay as they are, and so do the FM radio and air band stations while they are \"as in the radio\" under Radio.")),
					li(tr("Andere Programme, die den Anschluss benutzen (CHIRP, CPS), vorher schließen.", "Close other programs that use the port (CHIRP, CPS) first."))),
				card(tr("Eingabe", "Input"),
					li(tr("Frequenz: ", "Frequency: "), C("145.6"), ", ", C("438,825"), ", ", C("145600"), " (kHz)"),
					li(tr("TX leer = wie RX · ", "TX empty = same as RX · "), C("+0.6"), " / ", C("-7.6"), tr(" = Ablage · ", " = offset · "), C("0"), tr(" = nur Empfang", " = receive only")),
					li(tr("Ton: leer, ", "Tone: empty, "), C("88.5"), ", ", C("D023N"), ", ", C("D023I")),
					li("Code: NAC (P25), RAN (NXDN), DG-ID (YSF), CAN (M17)", tr(" · anderer Wert zum Senden: ", " · a different one for transmit: "), C("293/F01")),
					li("DSTAR: ", tr("Ziel = URCALL (leer: CQCQCQ), RPT1 ", "To = URCALL (empty: CQCQCQ), RPT1 "), C("OE4XUB B"), ", RPT2 ", C("OE4XUB G")),
					li(tr("Schraffierte Felder gibt es bei dieser Betriebsart nicht.", "Hatched fields don't apply to this mode."))),
				card(tr("Dateien", "Files"),
					li(tr("Das Projekt wird laufend in diesem Browser gespeichert. Nichts wird hochgeladen.", "The project is saved in this browser all the time. Nothing is uploaded.")),
					li(tr("Projekt speichern (.json) enthält alles.", "Save project (.json) holds everything.")),
					li(tr("CSV: CHIRP, Relaislisten, eigene Tabellen – die Spalten werden am Namen erkannt.", "CSV: CHIRP, repeater lists, your own tables – columns are matched by name.")),
					li(tr("Auch Projekte aus dem WaveX Codeplug Editor und Sicherungen (.bin) lassen sich öffnen.", "Projects of the WaveX Codeplug Editor and backups (.bin) can be opened too.")),
					li(tr(`Grenzen: ${LIMITS.zones} Zonen zu ${LIMITS.zoneChannels} Kanälen, ${LIMITS.channels} Kanäle, ${LIMITS.contacts} Talkgroups, ${LIMITS.rxLists} RX-Listen, Namen ${NAME} Zeichen.`, `Limits: ${LIMITS.zones} zones of ${LIMITS.zoneChannels} channels, ${LIMITS.channels} channels, ${LIMITS.contacts} talk groups, ${LIMITS.rxLists} RX lists, names ${NAME} characters.`)))),
			h("div", null, h("h3", null, tr("Tastatur & Maus", "Keyboard & mouse")), h("div", { class: "scroll" }, h("table", null, h("tbody", null,
				row(tr("Einfach lostippen", "Just start typing"), tr("Überschreibt die Zelle; in Auswahlfeldern wählt der Anfangsbuchstabe", "Overwrites the cell; in list fields the first letter picks a value")),
				row([K("Enter"), " / ", K("F2"), tr(" / Doppelklick", " / double-click")], tr("Zelle bearbeiten", "Edit the cell")),
				row([K("Alt+Enter"), tr(" / ✎ an der Zeilennummer", " / ✎ at the row number")], tr("Kanal im Dialog bearbeiten", "Edit the channel in a dialog")),
				row([K(shiftK), tr(" + Pfeile, oder mit der Maus ziehen", " + arrows, or drag the mouse")], tr("Bereich markieren; eine Auswahl gilt dann für alle markierten Zeilen, Text mit ", "Select a range; a picked value then goes to every selected row, text with ") + ctrl + "+Enter"),
				row(tr("Zeilennummer ziehen", "Drag a row number"), tr(`Kanäle verschieben, auch auf eine Zone links (mit ${ctrl}: kopieren)`, `Move channels, also onto a zone on the left (with ${ctrl}: copy)`)),
				row(tr("Kästchen rechts unten an der Markierung ziehen", "Drag the small square at the selection's lower right"), tr("Kopiert den Inhalt in die Nachbarzellen, wie in Excel; Doppelklick darauf füllt bis zur letzten Zeile", "Copies the contents into the cells beside, as in Excel; a double-click on it fills down to the last row")),
				row([K(ctrl + "+C"), " ", K(ctrl + "+X"), " ", K(ctrl + "+V")], tr("Auch mit Excel, LibreOffice und Google Sheets; was nicht mehr hineinpasst, wird zu neuen Kanälen", "Also with Excel, LibreOffice and Google Sheets; rows beyond the end become new channels")),
				row([K(ctrl + "+D"), " ", K(ctrl + "+J"), " ", K(ins), " ", K(del)], tr("Nach unten ausfüllen · duplizieren · neuer Kanal · leeren oder löschen", "Fill down · duplicate · new channel · clear or delete")),
				row([K(ctrl + "+Z"), " ", K(ctrl + "+Y")], tr("Rückgängig · wiederholen", "Undo · redo")),
				row(tr("Ein Kanal in mehreren Zonen", "A channel in several zones"), tr("Gleiche Kanäle belegen im Gerät nur einen Platz. Wird eine Kopie geändert, ist sie ein eigener Kanal.", "Equal channels take one place in the radio. A copy that is changed becomes a channel of its own."))))))))
	];
}
function dialogs() {
	const acts = (...a) => h("div", { class: "dlg-actions" }, a), b = (id, t, c = "") => h("button", { type: "button", class: "btn " + c, id }, t), cancel = tr("Abbrechen", "Cancel");
	return [
		h("dialog", { class: "dlg", id: "dlgRadio" }, h("h2", { id: "rTitle" }), h("p", { id: "rText", role: "status" }), h("div", { class: "bar", id: "rBar" }, h("i")), acts(b("rCancel", cancel), b("rClose", tr("Schließen", "Close"), "btn-primary"))),
		h("dialog", { class: "dlg", id: "dlgWrite" }, h("h2", null, tr("Ins Gerät schreiben", "Write to radio")), h("div", { id: "wBody" }), acts(b("wCancel", cancel), b("wGo", tr("Schreiben", "Write"), "btn-primary"))),
		h("dialog", { class: "dlg", id: "dlgImport" }, h("h2", null, tr("CSV importieren", "Import CSV")), h("div", { id: "iBody" }), acts(b("iCancel", cancel), b("iGo", tr("Importieren", "Import"), "btn-primary"))),
		h("dialog", { class: "dlg edit", id: "dlgEdit" }, h("h2", { id: "eTitle" }), h("form", { class: "ed-form", id: "eForm" }),
			h("div", { class: "dlg-actions" }, h("div", { class: "ed-nav" }, b("ePrev", tr("◀ Vorheriger", "◀ Previous")), b("eNext", tr("Nächster ▶", "Next ▶"))), b("eCancel", cancel), b("eOk", tr("Übernehmen", "Apply"), "btn-primary"))),
		h("input", { type: "file", id: "ce-file", accept: ".json,.csv,.txt,.tsv,.bin", hidden: true, multiple: true }),
		h("div", { id: "ce-toasts", "aria-live": "polite" }),
		h("div", { class: "drop-overlay" }, tr("Datei hier ablegen", "Drop the file here"))];
}

// ---- the editor ----
const ERR = {
	no_answer: tr("Das Funkgerät antwortet nicht. Ist es eingeschaltet und steckt das Programmierkabel fest?", "The radio does not answer. Is it on, and is the programming cable plugged in firmly?"),
	not_rfoundry: tr("Auf dem Funkgerät läuft nicht EasyDV. Bitte zuerst mit dem Web Flasher installieren.", "The radio does not run EasyDV. Please install it with the web flasher first."),
	programming_locked: tr("Das Programmieren ist im Funkgerät gesperrt. Bitte dort entsperren.", "Programming is locked on the radio. Please unlock it there."),
	foreign: tr("Im Funkgerät liegt noch der Speicher der Original-Firmware. Bitte EasyDV mit dem Web Flasher installieren; der richtet ihn ein.", "The radio still has the original firmware's storage. Please install EasyDV with the web flasher, which sets it up."),
	verify_failed: tr("Die Prüfung nach dem Schreiben ist fehlgeschlagen. Bitte noch einmal schreiben.", "The check after writing failed. Please write again."),
};
for (const [k, v] of [["no_answer_cable", "no_answer"], ["openfw", "not_rfoundry"], ["unknown_radio", "not_rfoundry"], ["verify_incomplete", "verify_failed"]]) ERR[k] = ERR[v];

const App = {
	state: emptyState(), zi: 0, undo: [], redo: [], busy: false, stop: null, zIssues: [], totals: {},

	init() {
		const s = store.get("");
		try { if (s) { this.state = sanitize(JSON.parse(s)); this.zi = +store.get("-zone") || 0; } } catch { /* starts empty */ }
		this.fromRadio = store.get("-radio") === "1";
		ctx.lists = () => this.state.lists; ctx.use = () => this.listUse; ctx.tgs = () => this.tgCount; ctx.tgUse = () => this.tgUse;
		const mutate = f => this.mutate(f), other = [...ZCOLS, ...LCOLS, ...TCOLS];
		this.zg = new Grid($("#zGrid"), { cols: ZCOLS, fit: true, otherCols: other, label: tr("Kanäle der Zone", "Channels of the zone"), rows: () => this.zone()?.ch ?? null, mutate, newRow: () => newCh(), structural: true, max: () => this.zone()?.loose ? LIMITS.channels : LIMITS.zoneChannels,
			emptyText: () => this.zone() ? tr(`Diese Zone ist leer. „+ Kanal“, ${ctrl}+V aus Excel, oder Import.`, `This zone is empty. "+ Channel", ${ctrl}+V from Excel, or Import.`) : tr("Noch keine Zone – links mit „+“ anlegen.", "No zone yet – create one with \"+\" on the left."),
			dragTitle: tr(`Ziehen: verschieben (auch auf eine Zone links, mit ${ctrl}: kopieren)`, `Drag to move (also onto a zone on the left, hold ${ctrl} to copy)`),
			menu: g => this.gridMenu(g), onDropZone: (rows, z, copy) => this.rowsToZone(rows, z, copy), dropHover: el => this.dropHover(el), onSel: () => this.footers(), editRow: i => Edit.open(i), editTitle: tr("Kanal bearbeiten (Alt+Enter)", "Edit channel (Alt+Enter)") });
		this.tg = new Grid($("#tGrid"), { cols: TCOLS, otherCols: other, label: "Talkgroups", rows: () => this.state.tgs, mutate, newRow: () => newTg(), structural: true, max: LIMITS.contacts, menu: g => this.gridMenu(g),
			emptyText: () => tr("Noch keine Talkgroups", "No talk groups yet") });
		this.lg = new Grid($("#lGrid"), { cols: LCOLS, otherCols: other, label: tr("RX-Listen", "RX lists"), rows: () => this.state.lists, mutate, newRow: () => ({ name: "", tg: [] }), structural: false, short: true, menu: g => this.gridMenu(g) });
		this.zg.wrap.addEventListener("keydown", e => { if (e.altKey && e.key === "Enter" && !this.zg.edit && this.zg.view.length) { e.preventDefault(); e.stopPropagation(); this.editRow(); } }, true);

		document.addEventListener("click", e => {
			const b = e.target.closest?.(".ced [data-act]");
			for (const d of $$(".ced details.ed-menu[open]")) if (!d.contains(e.target) || b) d.open = false;
			if (b && !b.disabled) this.act(b.dataset.act);
		});
		for (const t of $$(".ced .ed-tabs button")) t.addEventListener("click", () => this.tab(t.dataset.p));
		$("#zFilter").addEventListener("input", e => this.zg.setFilter(e.target.value));
		$("#tFilter").addEventListener("input", e => this.tg.setFilter(e.target.value));
		for (const i of $$(".ced [data-me]")) i.addEventListener("change", () => this.setMe(i));
		for (const i of $$(".ced [data-rs]")) i.addEventListener("change", () => this.setRs(i));
		$("#zTitle").addEventListener("dblclick", () => this.renameZone(this.zi));
		$("#menuCopyTo").addEventListener("toggle", e => e.target.open && this.fillTargets(e.target, true));
		$("#menuMoveTo").addEventListener("toggle", e => e.target.open && this.fillTargets(e.target, false));
		$("#ce-file").addEventListener("change", e => { this.openFiles([...e.target.files]); e.target.value = ""; });
		document.addEventListener("copy", e => { const g = this.focusGrid(); if (!g) return; e.clipboardData.setData("text/plain", g.copyText()); e.preventDefault(); });
		document.addEventListener("cut", e => { const g = this.focusGrid(); if (!g) return; e.clipboardData.setData("text/plain", g.copyText()); e.preventDefault(); if (g.rowMode && g.o.structural) g.deleteRows(); else g.clearCells(); });
		document.addEventListener("paste", e => { const g = this.focusGrid(); if (!g) return; e.preventDefault(); g.pasteText(e.clipboardData.getData("text/plain")); });
		document.addEventListener("keydown", e => {
			if (!(e.ctrlKey || e.metaKey) || !active() || $(".ced dialog[open]")) return;
			const inField = e.target.closest?.("input,select,textarea"), k = e.key.toLowerCase();
			if (k === "s") { e.preventDefault(); this.saveProject(); }
			else if (k === "o") { e.preventDefault(); $("#ce-file").click(); }
			else if (!inField && k === "z" && !e.shiftKey) { e.preventDefault(); this.doUndo(); }
			else if (!inField && (k === "y" || (k === "z" && e.shiftKey))) { e.preventDefault(); this.doRedo(); }
		});
		let depth = 0;	// files dropped on the window
		const files = e => active() && !this.busy && e.dataTransfer && [...e.dataTransfer.types].includes("Files"), over = on => $(".ced").classList.toggle("file-over", on);
		window.addEventListener("dragenter", e => { if (files(e)) { depth++; over(true); } });
		window.addEventListener("dragleave", e => { if (files(e) && --depth <= 0) { depth = 0; over(false); } });
		window.addEventListener("dragover", e => { if (files(e)) e.preventDefault(); });
		window.addEventListener("drop", e => { if (!files(e)) return; e.preventDefault(); depth = 0; over(false); this.openFiles([...e.dataTransfer.files]); });
		$("#dlgRadio").addEventListener("cancel", e => { if (this.busy) e.preventDefault(); });
		$("#rCancel").addEventListener("click", () => { this.stop?.abort(); $("#rText").textContent = tr("Wird abgebrochen …", "Cancelling …"); });
		for (const [b, d] of [["#rClose", "#dlgRadio"], ["#wCancel", "#dlgWrite"], ["#iCancel", "#dlgImport"]]) $(b).addEventListener("click", () => $(d).close());
		window.addEventListener("pagehide", () => this.saveNow());
		window.addEventListener("beforeunload", e => { if (this.busy) e.preventDefault(); });
		const note = t => $("#ce-messages").append(h("p", { class: "notice" }, t));
		if (!["de", "en"].includes(lang)) note("The editor's texts are in English.");
		if (!serialSupported()) note(tr("Dieser Browser kann das Funkgerät nicht ansprechen (kein Web Serial). Bearbeiten, Import und Export gehen trotzdem; zum Lesen und Schreiben bitte Chrome oder Edge am Computer verwenden.",
			"This browser cannot talk to the radio (no Web Serial). Editing, import and export still work; to read and write, use Chrome or Edge on a computer."));
		if (store.get("-zhide")) $(".zones-layout").classList.add("collapsed");
		this.render();
	},

	zone() { return this.state.zones[this.zi] || null; },
	real() { return this.state.zones.filter(z => !z.loose); },
	focusGrid() { const a = document.activeElement; return [this.zg, this.tg, this.lg].find(g => g.wrap === a) || null; },
	tidy() {	// the channels without a zone stay last, and their entry goes with the last of them
		const i = this.state.zones.findIndex(z => z.loose);
		if (i < 0) return;
		const cur = this.zone(), [z] = this.state.zones.splice(i, 1);
		if (z.ch.length) this.state.zones.push(z);
		const at = this.state.zones.indexOf(cur);
		if (at >= 0) this.zi = at;
	},
	mutate(fn) {
		this.undo.push(JSON.stringify(this.state)); if (this.undo.length > 80) this.undo.shift();
		this.redo = [];
		fn(); this.tidy();
		this.render(); this.saveSoon();
	},
	back(a, b) { if (!a.length) return; b.push(JSON.stringify(this.state)); this.state = JSON.parse(a.pop()); this.render(); this.saveSoon(); },
	doUndo() { this.back(this.undo, this.redo); },
	doRedo() { this.back(this.redo, this.undo); },
	saveSoon() { clearTimeout(this.saveT); this.saveT = setTimeout(() => this.saveNow(), 400); },
	saveNow() {
		clearTimeout(this.saveT);
		const ok = store.set("", JSON.stringify(this.state)) && store.set("-zone", String(this.zi)) && store.set("-radio", this.fromRadio ? "1" : null);
		$("#ce-save").textContent = ok ? tr("Im Browser gespeichert · ", "Saved in the browser · ") + new Date().toLocaleTimeString(lang, { hour: "2-digit", minute: "2-digit" }) : tr(`Speichern im Browser nicht möglich – bitte das Projekt sichern (${ctrl}+S)`, `Can't save in the browser – please save the project (${ctrl}+S)`);
	},

	// ---- drawing ----
	render() {
		const st = this.state;
		this.zi = clamp(this.zi, 0, Math.max(0, st.zones.length - 1));
		this.listUse = Array(LIMITS.rxLists).fill(0); this.tgUse = new Map(); this.tgCount = new Map();
		for (const t of st.tgs) this.tgCount.set(t.call + t.id, (this.tgCount.get(t.call + t.id) ?? 0) + 1);
		const { list } = unite(st);
		for (const { row: c } of list) { if (hasList(c) && c.rxl) this.listUse[c.rxl - 1]++; if (hasTG(c) && c.tg) this.tgUse.set(c.call + c.tg, (this.tgUse.get(c.call + c.tg) ?? 0) + 1); }
		this.zIssues = st.zones.map(z => { const i = countIssues(z.ch, ZCOLS); if (!z.loose && z.ch.length > LIMITS.zoneChannels) i.bad++; return i; });
		this.tIssues = countIssues(st.tgs, TCOLS);
		const real = this.real().length, z = this.zone(), bad = this.zIssues.reduce((a, b) => a + b.bad, 0);
		this.totals = { ch: list.length, zones: real, bad: bad + this.tIssues.bad };
		this.renderZones();
		$("#zTitle").textContent = z ? z.loose ? LOOSE : z.name : tr("Keine Zone", "No zone");
		$("#zChCount").textContent = z ? z.loose ? z.ch.length : `${z.ch.length}/${LIMITS.zoneChannels}` : "";
		for (const g of [this.zg, this.tg, this.lg]) g.refresh();
		$("#cnt-zones").textContent = `${real} · ${list.length}`;
		$("#cnt-tgs").textContent = st.tgs.length;
		$("#cnt-lists").textContent = st.lists.filter(l => l.tg.length).length;
		$('.ced [data-p="zones"]').classList.toggle("has-errors", bad > 0);
		$('.ced [data-p="tgs"]').classList.toggle("has-errors", this.tIssues.bad > 0);
		$("#zCount").textContent = `${real}/${LIMITS.zones}`;
		for (const i of $$(".ced [data-me]")) if (i !== document.activeElement) i.value = st.me[i.dataset.me];
		for (const i of $$(".ced [data-rs]")) i.value = rsText(st.rs, i.dataset.rs);
		for (const kind of ["fm", "air"]) this.stations(kind);
		this.theme();
		this.quick();
		$('.ced [data-act="undo"]').disabled = !this.undo.length; $('.ced [data-act="redo"]').disabled = !this.redo.length;
		for (const a of ["zUp", "zDown", "zDup"]) $(`.ced [data-act="${a}"]`).disabled = !z || !!z.loose;
		this.footers();
	},
	footers() {
		const z = this.zone(), t = this.totals, g = this.zg;
		if (!g || !z) { $("#zFoot").textContent = ""; } else {
			const is = this.zIssues[this.zi] || { bad: 0, warn: 0 }, n = g.view.length ? g.selReal().length : 0;
			$("#zFoot").replaceChildren(n > 1 ? tr(`${n} markiert · `, `${n} selected · `) : "", is.bad ? h("span", { class: "bad" }, tr(`${is.bad} Fehler`, `${is.bad} error${is.bad === 1 ? "" : "s"}`)) : tr("Keine Fehler", "No errors"),
				is.warn ? h("span", { class: "warnt" }, tr(` · ${is.warn} ${is.warn === 1 ? "Hinweis" : "Hinweise"}`, ` · ${is.warn} note${is.warn === 1 ? "" : "s"}`)) : "", g.filter ? tr(` · Filter: ${g.view.length} von ${z.ch.length}`, ` · Filter: ${g.view.length} of ${z.ch.length}`) : "");
		}
		const cls = (v, max) => v > max ? "bad" : v > max * 0.9 ? "warnt" : "";
		$("#zTotals").replaceChildren(tr("Gesamt: ", "Total: "), h("span", { class: cls(t.zones, LIMITS.zones) }, `${t.zones}/${LIMITS.zones} `, tr("Zonen", "zones")), " · ", h("span", { class: cls(t.ch, LIMITS.channels) }, `${t.ch}/${LIMITS.channels} `, tr("Kanäle", "channels")));
	},
	renderZones() {
		const ul = $("#zlist"), clear = () => $$("#zlist li").forEach(x => x.classList.remove("drop-above", "drop-below"));
		const items = this.state.zones.map((z, i) => {
			const bad = this.zIssues[i]?.bad, name = z.loose ? LOOSE : z.name;
			const li = h("li", { class: (i === this.zi ? "active " : "") + (z.loose ? "loose " : "") + (bad ? "err" : ""), "data-drop-zone": i, draggable: z.loose ? null : "true",
				title: z.loose ? tr("Diese Kanäle sind im Gerät, aber in keiner Zone", "These channels are in the radio, but in no zone") : tr("Doppelklick: umbenennen · ziehen: verschieben", "Double-click: rename · drag: move") },
				h("span", { class: "zi", text: z.loose ? "" : i + 1 }), h("span", { class: "zn", text: name }), h("span", { class: "ed-count", text: z.ch.length }));
			li.addEventListener("click", () => this.selectZone(i));
			if (z.loose) return li;
			li.addEventListener("dblclick", () => this.renameZone(i));
			li.addEventListener("dragstart", e => { this.dragZone = i; e.dataTransfer.effectAllowed = "move"; e.dataTransfer.setData("text/plain", name); });
			li.addEventListener("dragover", e => { if (this.dragZone == null) return; e.preventDefault(); const below = e.offsetY > li.offsetHeight / 2; li.classList.toggle("drop-above", !below); li.classList.toggle("drop-below", below); });
			li.addEventListener("dragleave", () => li.classList.remove("drop-above", "drop-below"));
			li.addEventListener("drop", e => { if (this.dragZone == null) return; e.preventDefault(); const below = li.classList.contains("drop-below"), from = this.dragZone; this.dragZone = null; clear(); this.moveZone(from, i + (below ? 1 : 0)); });
			li.addEventListener("dragend", () => { this.dragZone = null; clear(); });
			return li;
		});
		ul.replaceChildren(...(items.length ? items : [h("li", { class: "muted" }, tr("Keine Zonen", "No zones"))]));
		const act = ul.querySelector("li.active");	// scroll the list only, never the page
		if (act) { const a = act.offsetTop - ul.offsetTop; if (a < ul.scrollTop) ul.scrollTop = a; else if (a + act.offsetHeight > ul.scrollTop + ul.clientHeight) ul.scrollTop = a + act.offsetHeight - ul.clientHeight; }
	},
	dropHover(el) { $$("#zlist li.drop-into").forEach(x => x.classList.remove("drop-into")); if (el && +el.dataset.dropZone !== this.zi) el.classList.add("drop-into"); },
	tab(name) {
		for (const t of $$(".ced .ed-tabs button")) t.setAttribute("aria-selected", String(t.dataset.p === name));
		for (const p of $$(".ced .panel")) p.hidden = p.id !== "p-" + name;
		const g = { zones: this.zg, lists: this.lg, tgs: this.tg }[name];
		if (g) { g.body(true); g.focus(); }
	},
	setRs(i) {
		const k = i.dataset.rs, v = i.value;
		this.mutate(() => {
			const rs = this.state.rs;
			if (k.startsWith("mic")) {
				const n = +k.slice(3);
				if (v === "") rs.mic = null;
				else { rs.mic = rs.mic ? [...rs.mic] : Array(7).fill(5); rs.mic[n] = +v; }
			} else if (TONES.includes(k)) rs[k] = v === "" ? null : v === "1";
			else rs[k] = v === "" ? null : +v;
		});
	},
	// One station list of the Radio tab: its rows (frequency, name, remove), a row to add one; null: as the radio has them
	stations(kind) {
		const box = $("#rs-" + kind), list = this.state.rs?.[kind], s = STATIONS[kind];
		const was = box.contains(document.activeElement) ? document.activeElement.dataset.k : null;	// focus stays where it was
		const set = fn => this.mutate(() => { const rs = this.state.rs; rs[kind] = fn(rs[kind] ? rs[kind].map(x => ({ ...x })) : []); });
		if (!list) {
			box.replaceChildren(h("p", { class: "muted" }, tr("Wie im Gerät. Lesen zeigt sie; oder hier neu anlegen.", "As in the radio. Reading shows them; or start a list here.")),
				h("button", { type: "button", class: "btn", onclick: () => set(() => []) }, tr("Liste anlegen", "Start a list")));
			return;
		}
		const parse = v => { const f = Math.round(parseFloat(String(v).replace(",", ".")) * 1000 / s.unit) * s.unit; return stationOk(kind, f) ? f : null; };
		const freq = (x, i) => h("input", { "data-k": "f" + i, value: stationMHz(kind, x.f), inputmode: "decimal", "aria-label": tr("Frequenz", "Frequency"), onchange: e => {
			const f = parse(e.target.value);
			if (f == null) { toast(tr("Diese Frequenz geht hier nicht", "That frequency isn't possible here"), "bad"); e.target.value = stationMHz(kind, x.f); return; }
			set(l => { l[i].f = f; return l.sort((a, b) => a.f - b.f); });
		} });
		const name = (x, i) => h("input", { "data-k": "n" + i, value: x.name, maxlength: s.name, "aria-label": tr("Name", "Name"),
			onchange: e => set(l => { l[i].name = ascii(e.target.value, s.name).toUpperCase(); return l; }) });
		const add = h("input", { "data-k": "add", placeholder: "MHz", inputmode: "decimal", disabled: list.length >= s.max, onchange: e => {
			const f = parse(e.target.value);
			if (f == null) { toast(tr("Diese Frequenz geht hier nicht", "That frequency isn't possible here"), "bad"); return; }
			if (list.some(x => x.f === f)) { toast(tr("Diese Frequenz ist schon da", "That frequency is there already"), "bad"); return; }
			set(l => [...l, { f, name: "" }].sort((a, b) => a.f - b.f));
		} });
		box.replaceChildren(...list.map((x, i) => h("div", { class: "st-row" }, freq(x, i), name(x, i),
			h("button", { type: "button", class: "btn btn-icon", title: tr("Entfernen", "Remove"), "aria-label": tr("Entfernen", "Remove"), onclick: () => set(l => l.filter((_, j) => j !== i)) }, "✕"))),
			h("div", { class: "st-row" }, add, h("span", { class: "muted tiny" }, `${list.length}/${s.max}`)),
			h("button", { type: "button", class: "btn ghost", onclick: () => set(() => null) }, tr("Wie im Gerät lassen", "Leave as in the radio")));
		if (was) box.querySelector(`[data-k="${was}"]`)?.focus();
	},
	theme() {
		const box = $("#rs-theme"), t = this.state.rs?.theme;
		const set = v => this.mutate(() => { this.state.rs.theme = v; });
		const presets = () => h("select", { "aria-label": tr("Vorlage", "Preset"), onchange: e => { if (e.target.value) set([...THEME_PRESETS[e.target.value]]); } },
			h("option", { value: "" }, tr("Vorlage wählen ...", "Choose a preset ...")), Object.keys(THEME_PRESETS).map(k => h("option", { value: k }, PRESET_NAMES[k])));
		if (!t) {
			box.replaceChildren(h("p", { class: "muted" }, tr("Wie im Gerät. Lesen zeigt sie; oder hier festlegen.", "As in the radio. Reading shows them; or set them here.")), presets());
			return;
		}
		const was = box.contains(document.activeElement) ? document.activeElement.dataset.k : null;
		const cv = h("canvas", { class: "theme-pv", "aria-label": tr("Vorschau", "Preview") });
		themePreview(cv, t);
		const pick = (r, i) => h("label", { class: "devz-row" }, h("span", null, THEME_NAMES[r][0], h("small", null, THEME_NAMES[r][1])),
			h("input", { type: "color", "data-k": r, value: t[i], oninput: e => { const v = [...t]; v[i] = e.target.value; themePreview(cv, v); }, onchange: e => { const v = [...t]; v[i] = e.target.value; set(v); } }));
		const C = Object.fromEntries(THEME_ROLES.map((r, i) => [r, t[i]]));
		const warn = [[C.text, C.bg, 4.5, tr("Schrift auf Hintergrund", "text on the background")], [C.accent, C.bg, 3, tr("Akzent auf Hintergrund", "accent on the background")],
			[C.bg, C.accent, 3, tr("Hintergrundfarbe als Schrift auf dem Akzent", "the background color as text on the accent")], [C.text, C.panel, 3, tr("Schrift auf den Flächen", "text on the panels")],
			[C.accent, C.soft, 3, tr("Frequenz auf dem gedämpften Akzent", "the frequency on the dimmed accent")], [C.gray, C.bg, 3, tr("Beschriftung auf Hintergrund", "labels on the background")]]
			.filter(([a, b, min]) => contrast(a, b) < min).map(x => x[3]);
		box.replaceChildren(cv, ...THEME_ROLES.map(pick),
			...(warn.length ? [h("p", { class: "notice bad" }, tr("Schwer lesbar: ", "Hard to read: ") + warn.join(", "))] : []),
			presets(), h("button", { type: "button", class: "btn ghost", onclick: () => set(null) }, tr("Wie im Gerät lassen", "Leave as in the radio")));
		if (was) box.querySelector(`[data-k="${was}"]`)?.focus();
	},
	quick() {
		const box = $("#rs-quick"), list = this.state.rs?.quick;
		const was = box.contains(document.activeElement) ? document.activeElement.dataset.k : null;
		const set = v => this.mutate(() => { this.state.rs.quick = v; });
		if (!list) {
			box.replaceChildren(h("p", { class: "muted" }, tr("Wie im Gerät (ab Werk: ", "As in the radio (its own: ") + QUICK_OWN.join(", ") + ")."),
				h("button", { type: "button", class: "btn", onclick: () => set([...QUICK_OWN]) }, tr("Bearbeiten", "Edit")));
			return;
		}
		const row = (t, i) => h("div", { class: "st-row" }, h("span", { class: "muted tiny" }, String((i + 1) % 10)),
			h("input", { "data-k": "q" + i, value: t, maxlength: QUICK.text, "aria-label": tr("Kurztext", "Quick text") + " " + (i + 1),
				onchange: e => { const v = ascii(e.target.value, QUICK.text).trim(); set(v ? list.map((x, j) => j === i ? v : x) : list.filter((_, j) => j !== i)); } }),
			h("button", { type: "button", class: "btn btn-icon", title: tr("Entfernen", "Remove"), "aria-label": tr("Entfernen", "Remove"), onclick: () => set(list.filter((_, j) => j !== i)) }, "✕"));
		const add = h("input", { "data-k": "add", placeholder: tr("Neuer Kurztext", "New quick text"), maxlength: QUICK.text, disabled: list.length >= QUICK.max,
			onchange: e => { const v = ascii(e.target.value, QUICK.text).trim(); if (v) set([...list, v]); } });
		box.replaceChildren(...list.map(row), h("div", { class: "st-row" }, add, h("span", { class: "muted tiny" }, `${list.length}/${QUICK.max}`)),
			h("button", { type: "button", class: "btn ghost", onclick: () => set([...QUICK_OWN]) }, tr("Wie ab Werk", "As from the factory")),
			h("button", { type: "button", class: "btn ghost", onclick: () => set(null) }, tr("Wie im Gerät lassen", "Leave as in the radio")));
		if (was) box.querySelector(`[data-k="${was}"]`)?.focus();
	},
	setMe(i) {
		const k = i.dataset.me, num = ["id", "nx", "p25"].includes(k);
		let v = ascii(i.value, +i.maxLength);
		if (k !== "l1" && k !== "l2") v = v.toUpperCase();
		if (num && v && (!/^\d+$/.test(v) || +v < 1 || +v > { id: 16777215, nx: 65519, p25: 16777214 }[k])) { toast(tr("Das ist keine gültige ID", "That is not a valid ID"), "bad"); v = this.state.me[k]; }
		if (k === "m17" && !/^[A-Z0-9\-/. ]*$/.test(v)) { toast(tr("M17-Rufzeichen: nur A–Z, 0–9, - / .", "M17 call sign: only A–Z, 0–9, - / ."), "bad"); v = this.state.me[k]; }
		if (v !== this.state.me[k]) this.mutate(() => { this.state.me[k] = v; });
		i.value = v;
	},

	// ---- zones ----
	selectZone(i) {
		if (this.zg.edit) this.zg.commit(false);
		if (i !== this.zi) { this.zi = i; this.topLeft(); this.render(); this.saveSoon(); }
		this.zg.focus();
	},
	topLeft() { Object.assign(this.zg, { ar: 0, ac: 0, sr: 0, sc: 0, rowMode: false, sort: null }); this.zg.wrap.scrollTop = this.zg.wrap.scrollLeft = 0; },
	renameZone(i) {
		const li = $(`#zlist li[data-drop-zone="${i}"]`), z = this.state.zones[i]; if (!li || !z || z.loose) return;
		const inp = h("input", { type: "text", maxlength: NAME, value: z.name, "aria-label": tr("Name der Zone", "Zone name") });
		li.querySelector(".zn").replaceWith(inp); inp.focus(); inp.select(); li.draggable = false;
		let done = false;
		const finish = ok => {
			if (done) return; done = true;
			const v = ascii(inp.value, NAME);
			if (ok && v && v !== z.name) this.mutate(() => { z.name = v; }); else this.renderZones();
			this.zg.focus();
		};
		inp.addEventListener("keydown", e => { e.stopPropagation(); if (e.key === "Enter") finish(true); else if (e.key === "Escape") finish(false); });
		inp.addEventListener("blur", () => finish(true));
		for (const ev of ["click", "dblclick"]) inp.addEventListener(ev, e => e.stopPropagation());
	},
	addZone(name, ch = []) {	// the new zone's place, or -1
		const at = this.real().length;
		if (at >= LIMITS.zones) { toast(tr(`Höchstens ${LIMITS.zones} Zonen`, `At most ${LIMITS.zones} zones`), "bad"); return -1; }
		this.state.zones.splice(at, 0, { name: ascii(name, NAME) || `Zone ${at + 1}`, ch });
		return at;
	},
	uniqueZoneName(base) {
		base = ascii(base, NAME) || "Zone"; const names = new Set(this.state.zones.map(z => z.name.toLowerCase()));
		if (!names.has(base.toLowerCase())) return base;
		for (let n = 2; ; n++) { const s = ascii(base, NAME - String(n).length - 1) + " " + n; if (!names.has(s.toLowerCase())) return s; }
	},
	moveZone(from, to) {
		to = Math.min(to, this.real().length);
		if (to > from) to--;
		if (to === from) return;
		const cur = this.zone();
		this.mutate(() => { const [z] = this.state.zones.splice(from, 1); this.state.zones.splice(to, 0, z); this.zi = this.state.zones.indexOf(cur); });
	},
	rowsToZone(rows, z, copy) {
		const src = this.zone();
		if (!rows.length || !src || z === this.zi) return;
		const to = this.state.zones[z];
		if (to && !to.loose && to.ch.length + rows.length > LIMITS.zoneChannels) { toast(tr(`In „${to.name}“ ist nur noch Platz für ${LIMITS.zoneChannels - to.ch.length}`, `"${to.name}" has room for only ${LIMITS.zoneChannels - to.ch.length} more`), "bad"); return; }
		let name = "";
		this.mutate(() => {
			let target = to;
			if (z === "new") { const i = this.addZone(this.uniqueZoneName(tr("Neue Zone", "New zone"))); if (i < 0) return; target = this.state.zones[i]; }
			target.ch.push(...rows.map(i => clone(src.ch[i]))); name = target.loose ? LOOSE : target.name;
			if (!copy) for (const i of [...rows].sort((a, b) => b - a)) src.ch.splice(i, 1);
			this.zi = Math.max(0, this.state.zones.indexOf(src));
		});
		if (name) toast(copy ? tr(`${nCh(rows.length)} nach „${name}“ kopiert`, `${nCh(rows.length)} copied to "${name}"`) : tr(`${nCh(rows.length)} nach „${name}“ verschoben`, `${nCh(rows.length)} moved to "${name}"`));
		if (!copy) { this.zg.rowMode = false; this.zg.setActive(Math.min(...rows), this.zg.ac); }
	},
	fillTargets(det, copy) {
		const rows = this.zg.selReal(), off = !rows.length, go = z => { det.open = false; this.rowsToZone(rows, z, copy); };
		det.querySelector(".ed-menu-list").replaceChildren(lbl(off ? tr("Zuerst Kanäle markieren", "Select channels first") : nCh(rows.length)),
			...this.state.zones.flatMap((z, i) => i === this.zi || z.loose ? [] : [h("button", { type: "button", class: "btn", disabled: off, onclick: () => go(i) }, `${i + 1}  ${z.name}`, h("kbd", { text: z.ch.length }))]),
			h("hr"), h("button", { type: "button", class: "btn", disabled: off, onclick: () => go("new") }, tr("+ Neue Zone", "+ New zone")));
	},
	gridMenu(g) {
		const st = g.o.structural, sel = g.selReal().length, zones = g === this.zg && this.zone();
		const items = [
			...(zones && g.view.length ? [{ t: tr("Kanal bearbeiten …", "Edit channel …"), k: "Alt+Enter", f: () => this.editRow() }] : []),
			{ t: tr("Zelle bearbeiten", "Edit cell"), k: "Enter", f: () => g.startEdit() }, "-",
			{ t: tr("Ausschneiden", "Cut"), k: ctrl + "+X", f: () => { g.focus(); document.execCommand("cut"); } },
			{ t: tr("Kopieren", "Copy"), k: ctrl + "+C", f: () => { g.focus(); document.execCommand("copy"); } },
			{ t: tr("Einfügen", "Paste"), k: ctrl + "+V", f: async () => { try { g.pasteText(await navigator.clipboard.readText()); } catch { toast(tr(`Bitte ${ctrl}+V verwenden`, `Please use ${ctrl}+V`), "warn"); } } },
			{ t: tr("Zellen leeren", "Clear cells"), k: del, f: () => g.clearCells() },
			{ t: tr("Nach unten ausfüllen", "Fill down"), k: ctrl + "+D", f: () => g.fillDown(), off: sel < 2 }];
		if (st) items.push("-", { t: zones ? tr("Neuer Kanal", "New channel") : tr("Neuer Eintrag", "New entry"), k: ins, f: () => g.insertRow() }, { t: tr("Duplizieren", "Duplicate"), k: ctrl + "+J", f: () => g.duplicateRows() },
			{ t: tr("Nach oben", "Move up"), k: "Alt+↑", f: () => g.moveRows(-1) }, { t: tr("Nach unten", "Move down"), k: "Alt+↓", f: () => g.moveRows(1) }, { t: tr(`Löschen (${sel})`, `Delete (${sel})`), k: `${ctrl}+${del}`, f: () => g.deleteRows() });
		if (zones) items.push("-", { t: tr("Kopieren nach …", "Copy to …"), f: () => { $("#menuCopyTo").open = true; } }, { t: tr("Verschieben nach …", "Move to …"), f: () => { $("#menuMoveTo").open = true; } });
		return items;
	},
	editRow() { const g = this.zg; if (!g.view.length) return; const r = Math.min(g.sr, g.ar); g.selectRows(r, r); Edit.open(g.view[r]); },

	// ---- actions of buttons and menus ----
	act(a) {
		const zg = this.zg, z = this.zone(), st = this.state, ci = k => ZCOLS.findIndex(c => c.k === k), sort = (arr, f) => this.mutate(() => { arr().sort(f); zg.sort = null; });
		const coll = new Intl.Collator(lang, { numeric: true, sensitivity: "base" }).compare;
		switch (a) {
		case "toRadio": this.tab("radio"); break;
		case "new": this.mutate(() => { this.state = emptyState(); this.zi = 0; this.fromRadio = false; }); toast(tr(`Leeres Projekt – ${ctrl}+Z holt das alte zurück`, `Empty project – ${ctrl}+Z brings the old one back`)); break;
		case "open": $("#ce-file").click(); break;
		case "save": this.saveProject(); break;
		case "csvZone": if (z) download(`${ascii(z.name) || "channels"}.csv`, exportCSV([z]), "text/csv"); break;
		case "csvAll": download(`easydv-channels-${today()}.csv`, exportCSV(st.zones), "text/csv"); break;
		case "chirpZone": {
			const r = exportChirp(z?.ch ?? []);
			if (!r.n) { toast(tr("Kein Kanal, den CHIRP kennt", "No channels CHIRP can take"), "warn"); break; }
			download(`${ascii(z.name) || "channels"}-chirp.csv`, r.text, "text/csv");
			if (r.skipped) toast(tr(`${nCh(r.skipped)} mit anderen Betriebsarten weggelassen`, `${nCh(r.skipped)} with other modes left out`), "warn");
			break;
		}
		case "read": this.read(); break;
		case "write": this.openWrite(); break;
		case "undo": this.doUndo(); break;
		case "redo": this.doRedo(); break;
		case "zAdd": { let i = -1; this.mutate(() => { i = this.addZone(this.uniqueZoneName(`Zone ${this.real().length + 1}`)); }); if (i >= 0) { this.selectZone(i); this.renameZone(i); } return; }
		case "zHide": case "zShow": $(".zones-layout").classList.toggle("collapsed", a === "zHide"); store.set("-zhide", a === "zHide" ? "1" : null); zg.body(true); break;
		case "zDup": { let i = -1; this.mutate(() => { i = this.addZone(this.uniqueZoneName(z.name), clone(z.ch)); if (i >= 0) { const [d] = this.state.zones.splice(i, 1); this.state.zones.splice(this.zi + 1, 0, d); } }); if (i >= 0) this.selectZone(this.zi + 1); break; }
		case "zDel": if (z) { this.mutate(() => this.state.zones.splice(this.zi, 1)); toast(tr(`Zone „${z.loose ? LOOSE : z.name}“ gelöscht – ${ctrl}+Z macht es rückgängig`, `Zone "${z.loose ? LOOSE : z.name}" deleted – ${ctrl}+Z undoes it`)); } break;
		case "zUp": if (this.zi > 0) this.moveZone(this.zi, this.zi - 1); break;
		case "zDown": this.moveZone(this.zi, this.zi + 2); break;
		case "zSortAll": this.mutate(() => { this.state.zones.sort((x, y) => coll(x.name, y.name)); this.tidy(); this.zi = Math.max(0, this.state.zones.indexOf(z)); }); break;
		case "rowAdd": zg.insertRow(); break;
		case "rowEdit": this.editRow(); return;
		case "rowDup": zg.duplicateRows(); break;
		case "rowDel": zg.deleteRows(); break;
		case "rowUp": zg.moveRows(-1); break;
		case "rowDown": zg.moveRows(1); break;
		case "sortFreq": zg.sortBy(ci("rx"), 1); break;
		case "sortName": zg.sortBy(ci("name"), 1); break;
		case "sortMode": if (z && zg.canStructure()) sort(() => this.zone().ch, (x, y) => coll(x.mode, y.mode) || x.rx - y.rx); break;
		case "sortRev": if (z && zg.canStructure()) this.mutate(() => { z.ch.reverse(); zg.sort = null; }); break;
		case "tAdd": this.tg.insertRow(); this.tg.focus(); break;
		case "tDel": this.tg.deleteRows(); this.tg.focus(); break;
		}
		if (/^(row|sort|z)/.test(a)) zg.focus();
	},
	saveProject() {
		this.saveNow();
		download(`easydv-codeplug-${today()}.json`, JSON.stringify({ app: "easydv-codeplug", version: 1, saved: new Date().toISOString(), ...this.state, rs0: undefined }, null, 1), "application/json");
	},

	// ---- files ----
	load(st, from = false) { this.mutate(() => { this.state = st; this.zi = 0; this.fromRadio = from; this.topLeft(); }); this.tab("zones"); },
	async openFiles(files) {
		const csv = [];
		for (const f of files) {
			const ext = (f.name.split(".").pop() || "").toLowerCase(), count = st => `${nZ(st.zones.filter(z => !z.loose).length)}, ${nCh(unite(st).list.length)}`;
			try {
				if (ext === "json") {
					const j = JSON.parse(await f.text());
					if (!Array.isArray(j?.zones)) throw new Error(tr("Das ist kein Projekt dieses Editors", "Not a project file of this editor"));
					const wx = j.app === "wavex-dm32-cps" ? fromWavex(j) : { state: sanitize(j), left: 0 };
					this.load(wx.state);
					toast(`${f.name}: ${count(wx.state)}`);
					if (wx.left) toast(tr(`${nCh(wx.left)} mit Betriebsarten, die EasyDV nicht hat, weggelassen`, `${nCh(wx.left)} with modes EasyDV doesn't have left out`), "warn");
				} else if (ext === "bin") {
					const st = fromBin(new Uint8Array(await f.arrayBuffer()));
					this.load(st);
					toast(`${f.name}: ${count(st)}`);
				} else csv.push(readCSV(await f.text(), f.name));
			} catch (e) { toast(`${f.name}: ${e.message}`, "bad"); }
		}
		if (csv.length) this.openImport(csv);
	},
	openImport(files) {
		const all = files.flatMap(f => f.items), z = this.zone(), cur = z && !z.loose, hasZone = files.some(f => f.hasZone), probs = files.flatMap(f => f.problems.map(p => files.length > 1 ? `${f.fileName}: ${p}` : p));
		const opts = [];
		if (hasZone) opts.push(["byzone", tr("Nach der Spalte „Zone“ aufteilen (gleichnamige Zonen werden ergänzt)", "Split by the \"Zone\" column (zones of the same name are added to)")]);
		opts.push(["perfile", files.length > 1 ? tr("Eine neue Zone pro Datei", "One new zone per file") : tr("Als neue Zone", "As a new zone")]);
		if (cur) opts.push(["append", tr(`An die Zone „${z.name}“ anhängen`, `Append to the zone "${z.name}"`)], ["replace", tr(`Zone „${z.name}“ ersetzen`, `Replace the zone "${z.name}"`)]);
		const sel = h("select", { id: "iMode" }, opts.map(([v, l]) => h("option", { value: v, text: l })));
		const name = h("input", { type: "text", maxlength: NAME, value: ascii(baseName(files[0].fileName), NAME) || "Import" });
		const nameF = h("label", { class: "field" }, h("span", null, tr("Name der Zone", "Zone name")), name), upd = () => { nameF.hidden = !(sel.value === "perfile" && files.length === 1); };
		sel.addEventListener("change", upd); upd();
		const cells = ({ zone, ch: c }) => [...(hasZone ? [zone] : []), c.name, fmtMHz(c.rx), c.tx ? fmtMHz(c.tx) : tr("nur RX", "RX only"), c.mode, toneTxt(c.rt), toneTxt(c.tt), c.tg || ""];
		$("#iBody").replaceChildren(...[
			h("p", null, files.map(f => `${f.fileName} (${f.kind}): ${nCh(f.items.length)}`).join(" · ")),
			all.length ? h("div", { class: "preview" }, h("table", null, h("thead", null, h("tr", null, [...(hasZone ? ["Zone"] : []), "Name", "RX", "TX", "Mode", tr("RX-Ton", "RX tone"), tr("TX-Ton", "TX tone"), "TG"].map(t => h("th", { text: t })))), h("tbody", null, all.slice(0, 8).map(x => h("tr", null, cells(x).map(v => h("td", { text: v })))))))
				: h("p", { class: "notice bad" }, tr("Keine brauchbaren Kanäle gefunden.", "No usable channels found.")),
			all.length > 8 ? h("p", { class: "muted" }, tr(`… und ${all.length - 8} weitere`, `… and ${all.length - 8} more`)) : null,
			probs.length ? h("details", null, h("summary", null, tr(`${probs.length} Hinweise`, `${probs.length} notes`)), h("ul", { class: "problems" }, probs.slice(0, 200).map(p => h("li", { text: p })))) : null,
			h("label", { class: "field" }, h("span", null, tr("Ziel", "Target")), sel), nameF,
			h("p", { class: "muted" }, tr(`Eine Zone fasst ${LIMITS.zoneChannels} Kanäle; was darüber hinausgeht, kommt in weitere Zonen.`, `A zone holds ${LIMITS.zoneChannels} channels; what is beyond goes into further zones.`))].filter(Boolean));
		$("#iGo").disabled = !all.length;
		$("#iGo").onclick = () => { $("#dlgImport").close(); this.doImport(files, sel.value, name.value); };
		$("#dlgImport").showModal();
	},
	doImport(files, mode, zname) {
		const all = files.flatMap(f => f.items), per = LIMITS.zoneChannels;
		let first = null, n = 0;
		const put = (zone, chans) => {	// into a zone, and on into new ones where it is full
			while (zone && chans.length) {
				first ??= zone;
				const part = chans.splice(0, Math.max(0, per - zone.ch.length));
				zone.ch.push(...part); n += part.length;
				if (chans.length) { const i = this.addZone(this.uniqueZoneName(zone.name)); zone = i < 0 ? null : this.state.zones[i]; }
			}
		};
		const fresh = name => { const i = this.addZone(this.uniqueZoneName(name)); return i < 0 ? null : this.state.zones[i]; };
		this.mutate(() => {
			if (mode === "append" || mode === "replace") { const z = this.zone(); if (mode === "replace") z.ch = []; put(z, all.map(x => x.ch)); }
			else if (mode === "byzone") {
				const groups = new Map();
				for (const { zone, ch } of all) { const k = ascii(zone, NAME) || ascii(baseName(files[0].fileName), NAME) || "Import"; if (!groups.has(k.toLowerCase())) groups.set(k.toLowerCase(), [k, []]); groups.get(k.toLowerCase())[1].push(ch); }
				for (const [k, ch] of groups.values()) put(this.real().find(z => z.name.toLowerCase() === k.toLowerCase()) ?? fresh(k), ch);
			} else for (const f of files) if (f.items.length) put(fresh(files.length === 1 ? zname : baseName(f.fileName)), f.items.map(x => x.ch));
		});
		this.tab("zones");
		if (first) this.selectZone(this.state.zones.indexOf(first));
		toast(tr(`${nCh(n)} importiert`, `${nCh(n)} imported`) + (n < all.length ? tr(`, ${all.length - n} ohne Platz`, `, no room for ${all.length - n}`) : ""), n < all.length ? "warn" : "");
	},

	// ---- the radio ----
	prog(f, text) {
		const bar = $("#rBar");
		bar.classList.toggle("busy", f == null);
		if (f != null) bar.firstElementChild.style.width = Math.round(clamp(f, 0, 1) * 100) + "%";
		if (text != null) $("#rText").textContent = text;
	},
	async radio(title, fn) {
		if (this.busy) return;
		if (!serialSupported()) { toast(tr("Kein Web Serial: bitte Chrome oder Edge am Computer verwenden.", "No Web Serial: please use Chrome or Edge on a computer."), "bad"); return; }
		this.busy = true;
		const dlg = $("#dlgRadio"), say = $("#rText");
		let stream = null, ok = false, msg = "";
		try {
			// the port first: the browser's chooser opens only right after the click
			this.radios ??= (await (await fetch("flasher/data/radios.json")).json()).radios;
			const names = this.radios[0].codeplug.names, known = await knownRadioPort(CABLES, p => names.includes(p.board));
			stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
			this.stop = new AbortController();
			$("#rTitle").textContent = title; say.className = ""; $("#rClose").hidden = true; $("#rCancel").hidden = false;
			this.prog(null, tr("Verbinden …", "Connecting …"));
			dlg.showModal();
			msg = await fn(await identify(stream, this.radios));
			ok = true;
		} catch (e) {
			if (e?.name === "NotFoundError") { this.busy = false; return; }	// no port picked
			msg = this.stop?.signal.aborted ? tr("Abgebrochen.", "Cancelled.") : ERR[e.code] ?? ERR[e.message] ?? tr(`Fehlgeschlagen: ${e.message}`, `Failed: ${e.message}`);
			if (!dlg.open) dlg.showModal();
			$("#rTitle").textContent = title;
		}
		try { await stream?.close(); } catch { /* gone */ }
		this.busy = false; this.stop = null;
		this.prog(ok ? 1 : 0, msg);
		say.className = ok ? "" : "bad";
		$("#rCancel").hidden = true; $("#rClose").hidden = false; $("#rClose").focus();
	},
	image(link, from = 0, to = 1) {
		return readImage(link, { signal: this.stop.signal, progress: (a, b) => this.prog(from + (to - from) * (b ? a / b : 0), tr("Codeplug wird gelesen …", "Reading the codeplug …")) });
	},
	read() {
		return this.radio(tr("Aus Gerät lesen", "Read from radio"), async link => {
			const st = toState(decode(await this.image(link)));
			this.load(st, true);
			return tr(`Gelesen: ${nZ(this.real().length)}, ${nCh(this.totals.ch)}. ${ctrl}+Z holt den vorigen Stand zurück.`, `Read: ${nZ(this.real().length)}, ${nCh(this.totals.ch)}. ${ctrl}+Z brings back what was here before.`);
		});
	},
	openWrite() {
		if (this.busy) return;
		const t = this.totals, bad = t.bad || t.zones > LIMITS.zones || t.ch > LIMITS.channels;
		const radio = (v, title, text, on) => h("label", { class: "check" }, h("input", { type: "radio", name: "wMode", value: v, checked: on }), h("span", null, h("b", null, title), h("small", null, text)));
		const backup = h("input", { type: "checkbox", checked: true });
		$("#wBody").replaceChildren(...[
			bad ? h("p", { class: "notice bad" }, t.bad ? tr(`${t.bad} Fehler (rot markiert). Bitte zuerst beheben.`, `${t.bad} errors (marked red). Please fix them first.`) : tr("Mehr Zonen oder Kanäle, als das Gerät fasst.", "More zones or channels than the radio holds.")) : null,
			h("p", null, `${nZ(t.zones)}, ${nCh(t.ch)}, ${this.state.tgs.length} Talkgroups`),
			radio("replace", tr("Gerät wie hier", "Make the radio like this"), tr("Zonen, Kanäle, Talkgroups und RX-Listen im Gerät werden ersetzt. Was hier nicht steht, wird dort gelöscht.", "Replaces the radio's zones, channels, talk groups and RX lists. What is not here is deleted there."), this.fromRadio),
			radio("add", tr("Zum Gerät hinzufügen", "Add to the radio"), tr("Was im Gerät ist, bleibt. Nur gleichnamige Zonen werden ersetzt.", "What is in the radio stays. Only zones of the same name are replaced."), !this.fromRadio),
			h("label", { class: "check" }, backup, h("span", null, tr("Vorher eine Sicherung herunterladen", "Download a backup first"), h("small", null, tr("Der jetzige Codeplug als .bin; lässt sich hier wieder öffnen.", "The radio's present codeplug as .bin; it can be opened here again.")))),
			h("p", { class: "muted" }, tr("Einstellungen, APRS, VFOs, Radiostationen und DMR-ID-Datenbank bleiben, wie sie sind.", "Settings, APRS, VFOs, radio stations and the DMR ID database stay as they are."))].filter(Boolean));
		$("#wGo").disabled = bad;
		$("#wGo").onclick = () => { const add = $('#wBody input[value="add"]').checked; $("#dlgWrite").close(); this.write(add, backup.checked); };
		$("#dlgWrite").showModal();
	},
	write(add, backup) {
		return this.radio(tr("Ins Gerät schreiben", "Write to radio"), async link => {
			const have = await this.image(link, 0, 0.4);
			if (backup) download(`dm32-codeplug-backup-${today()}.bin`, new Blob([have.bytes]), "application/octet-stream");
			const want = apply(add ? addTo(toState(decode(have)), this.state) : this.state, have);
			this.stop.signal.throwIfAborted();
			$("#rCancel").hidden = true;	// from here on the radio's memory changes: no stopping half way
			const n = await writeImage(link, want, have, (step, a, b) => this.prog((step === "write" ? 0.4 : 0.8) + (step === "write" ? 0.4 : 0.2) * (b ? a / b : 0), step === "write" ? tr("Wird geschrieben … Bitte nicht ausschalten.", "Writing … Please don't switch off.") : tr("Wird geprüft …", "Checking …")));
			if (!add) { const zi = this.zi; this.state = toState(decode(want)); this.zi = zi; this.fromRadio = true; this.render(); this.saveSoon(); }	// the numbers the channels got
			const done = n ? tr("Geschrieben und geprüft. Das Funkgerät benutzt den neuen Codeplug schon.", "Written and checked. The radio already uses the new codeplug.") : tr("Das Funkgerät hat schon genau diesen Stand. Es war nichts zu schreiben.", "The radio already has exactly this. There was nothing to write.");
			return want.warning ? `${done}\n\n${want.warning}` : done;
		});
	},
};

// a codeplug file or a backup of the radio's memory: RadioFoundry's format, or the original firmware's
function fromBin(bytes) {
	const parts = bytes.length > 0x800000 ? [bytes.slice(0x700000, 0xF00000), bytes] : [bytes];
	for (const b of parts) {
		const { layout } = classify(b);
		if (layout === "openfw") return toState(decode(CodeplugImage.from(b)));
		if (layout === DM32_STOCK) { const m = empty(); importStock(m, b); m.channels.forEach((c, i) => { c.number ??= i + 1; }); m.contacts.forEach((c, i) => { c.number ??= i + 1; }); m.rxLists.forEach((l, i) => { l.number ??= i + 1; }); return toState(m); }
	}
	throw new Error(tr("In dieser Datei ist kein Codeplug zu erkennen", "No codeplug found in this file"));
}

// ---- one channel in a dialog: only the fields its mode has ----
const Edit = {
	col: k => ZCOLS.find(c => c.k === k),
	init() {
		this.dlg = $("#dlgEdit");
		$("#eForm").addEventListener("submit", e => { e.preventDefault(); this.ok(true); });
		$("#eCancel").onclick = () => this.dlg.close();
		$("#eOk").onclick = () => this.ok(true);
		$("#ePrev").onclick = () => this.step(-1);
		$("#eNext").onclick = () => this.step(1);
		this.dlg.addEventListener("keydown", e => {
			if (e.key === "PageUp" || e.key === "PageDown") { e.preventDefault(); this.step(e.key === "PageUp" ? -1 : 1); }
			else if (e.key === "Enter" && !["SELECT", "BUTTON"].includes(e.target.tagName)) { e.preventDefault(); this.ok(true); }
		});
		this.dlg.addEventListener("close", () => App.zg.focus());
	},
	open(real) {
		const z = App.zone(); if (!z?.ch[real]) return;
		this.real = real; this.c = clone(z.ch[real]);
		$("#eTitle").textContent = tr(`Kanal ${real + 1} · ${z.loose ? LOOSE : z.name}`, `Channel ${real + 1} · ${z.loose ? LOOSE : z.name}`);
		this.draw();
		if (!this.dlg.open) this.dlg.showModal();
		const f = $('#eForm [name="name"]'); f.focus(); f.select();
	},
	draw() {
		const c = this.c, mode = c.mode;
		const fld = (k, label, hint) => {
			const col = this.col(k), cur = col.get(c);
			let el;
			if (col.sel) {
				el = h("select", { name: k });
				const opts = col.sel(c);
				if (!opts.some(o => o[1] === cur)) el.append(h("option", { value: cur, text: cur }));
				let grp = null, gname;
				for (const o of opts) { const op = h("option", { value: o[1], text: o[2] || o[1] }); if (o[3]) { if (o[3] !== gname) { gname = o[3]; grp = h("optgroup", { label: gname }); el.append(grp); } grp.append(op); } else { gname = undefined; el.append(op); } }
				el.value = cur;
			} else {
				el = h("input", { type: "text", name: k, spellcheck: "false", autocomplete: "off", value: k === "tx" && !c.tx ? "" : cur });
				if (col.max) el.addEventListener("input", () => { let v = el.value; while (v && ascii(v).length > col.max) v = v.slice(0, -1); if (v !== el.value) el.value = v; });
			}
			el.dataset.init = el.value;
			el.addEventListener(col.sel ? "change" : "input", () => {
				if (k === "mode") { const r = this.apply(); this.c = r.c; this.draw(); $('#eForm [name="mode"]').focus(); } else this.live();
			});
			return h("label", { class: "ed-f", "data-k": k }, h("span", null, label || col.l), el, h("small", { class: "msg", "data-hint": hint || "" }, hint || ""));
		};
		const set = (t, ...f) => h("fieldset", null, h("legend", null, t), h("div", { class: "ed-grid" }, f.filter(Boolean)));
		const other = isOther(c), rx = isAM(c) || other ? null : h("label", { class: "ed-chk" }, h("input", { type: "checkbox", id: "eRxOnly", checked: !c.tx, onchange: () => this.live() }), tr("Nur Empfang", "Receive only"));
		$("#eForm").replaceChildren(...[
			set(tr("Allgemein", "General"), fld("name", tr(`Name (bis ${NAME} Zeichen)`, `Name (up to ${NAME} characters)`)), fld("mode", tr("Betriebsart", "Mode")), rx && fld("pw", tr("Leistung", "Power")), isFM(c) && fld("sq", "Squelch"), fld("skip", tr("Im Suchlauf", "In scans"))),
			set(tr("Frequenzen", "Frequencies"), fld("rx", "RX MHz"), rx && fld("tx", "TX MHz", tr("leer = wie RX", "empty = same as RX")), rx && fld("off", "", tr("z. B. +0.6 oder -7.6", "e.g. +0.6 or -7.6")), rx),
			isFM(c) && set("FM", fld("wide", tr("Bandbreite (kHz)", "Bandwidth (kHz)")), fld("rt"), fld("tt")),
			!isFM(c) && !isAM(c) && !other && set(mode, hasTG(c) && fld("tg", tr("Talkgroup / ID", "Talk group / ID")), hasTG(c) && fld("call", tr("Rufart", "Call type")), isDMR(c) && fld("cc", "Color Code"), isDMR(c) && fld("ts", tr("Zeitschlitz", "Timeslot")), hasList(c) && fld("rxl", tr("RX-Liste", "RX list")),
				hasCode(c) && fld("code", CODE_NAME[mode], mode === "P25" ? tr("F7E = jeder · zum Senden anders: 293/F01", "F7E = any · different for transmit: 293/F01") : mode === "M17" ? "0–15" : tr("0 = jeder · zum Senden anders: 1/2", "0 = any · different for transmit: 1/2")),
				hasTo(c) && fld("to", mode === "DSTAR" ? "URCALL" : tr("Ziel-Rufzeichen", "Destination call sign"), mode === "DSTAR" ? tr("leer = CQCQCQ", "empty = CQCQCQ") : tr("ALL = alle", "ALL = everybody")),
				mode === "DSTAR" && fld("r1", "RPT1", tr("z. B. OE4XUB B; leer = direkt", "e.g. OE4XUB B; empty = direct")), mode === "DSTAR" && fld("r2", "RPT2", tr("z. B. OE4XUB G; leer = direkt", "e.g. OE4XUB G; empty = direct"))),
		].filter(Boolean));
		this.live(true);
	},
	// a working copy with the dialog's values; errors by field
	apply() {
		const c = clone(this.c), errs = {}, el = k => $(`#eForm [name="${k}"]`);
		const set = (k, v) => { try { this.col(k).set(c, v); } catch (e) { errs[k] = e.message; } };
		for (const i of $$("#eForm [name]")) if (!["tx", "off"].includes(i.name) && i.value !== i.dataset.init) set(i.name, i.value);
		if ($("#eRxOnly")?.checked) c.tx = 0;
		else if (el("tx")) {
			if (el("tx").value !== el("tx").dataset.init || !this.c.tx) set("tx", el("tx").value);
			if (el("off").value !== el("off").dataset.init) set("off", el("off").value || "0");
		}
		return { c, errs };
	},
	live(first) {
		const { c, errs } = this.apply();
		for (const k of ["tx", "off"]) { const e = $(`#eForm [name="${k}"]`); if (e) e.disabled = $("#eRxOnly").checked; }
		for (const lab of $$("#eForm .ed-f")) {
			const k = lab.dataset.k, col = this.col(k), msg = lab.querySelector("small.msg");
			const is = errs[k] ? ["bad", errs[k]] : col.chk && !(col.na && col.na(c)) ? col.chk(c) : null, show = is && (!first || is[0] === "warn");
			lab.classList.toggle("err", !!show && is[0] === "bad"); lab.classList.toggle("warnf", !!show && is[0] === "warn");
			msg.textContent = show ? is[1] : msg.dataset.hint;
		}
		return { c, errs };
	},
	ok(close) {
		const { c, errs } = this.live(), k = Object.keys(errs)[0];
		if (k) { $(`#eForm [name="${k}"]`)?.focus(); toast(errs[k], "bad"); return false; }
		if (JSON.stringify(c) !== JSON.stringify(App.zone().ch[this.real])) App.mutate(() => { App.zone().ch[this.real] = c; });
		if (close) this.dlg.close();
		return true;
	},
	step(d) {
		const g = App.zg, np = g.view.indexOf(this.real) + d;
		if (np < 0 || np >= g.view.length) { toast(d < 0 ? tr("Das ist der erste Kanal", "This is the first channel") : tr("Das ist der letzte Kanal", "This is the last channel")); return; }
		if (!this.ok(false)) return;
		g.selectRows(np, np);
		this.open(g.view[np]);
	},
};

const root = $(".ced");
root.replaceChildren(h("div", { class: "editor" }, page()), ...dialogs());
Edit.init();
App.init();
