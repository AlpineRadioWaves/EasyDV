// EasyDV site, codeplug editor: the spreadsheet, its context menu and small helpers
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW; from the DM-32UV WaveX Codeplug Editor
import { tr as say, clamp, clone, ascii } from "./cps-model.js?v=10";

export const $ = (s, r = document) => r.querySelector(s);
export const $$ = (s, r = document) => Array.from(r.querySelectorAll(s));
export function h(tag, attrs, ...kids) {
	const e = document.createElement(tag);
	if (attrs) for (const [k, v] of Object.entries(attrs)) {
		if (v == null || v === false) continue;
		if (k === "class") e.className = v;
		else if (k === "text") e.textContent = v;
		else if (k.startsWith("on") && typeof v === "function") e.addEventListener(k.slice(2), v);
		else e.setAttribute(k, v === true ? "" : v);
	}
	for (const k of kids.flat()) if (k != null && k !== false) e.append(k instanceof Node ? k : String(k));
	return e;
}
export function download(name, data, type = "text/plain") {
	const blob = data instanceof Blob ? data : new Blob([data], { type });
	const a = h("a", { href: URL.createObjectURL(blob), download: name });
	document.body.append(a); a.click();
	setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 2000);
}
export function toast(msg, kind = "") {
	const t = h("div", { class: "toast " + kind, role: kind === "bad" ? "alert" : "status" }, msg);
	const box = $("#ce-toasts"), over = $(".ced dialog[open]") ?? $(".ced");	// above an open dialog too
	if (box.parentNode !== over) over.append(box);
	while (box.children.length > 2) box.firstChild.remove();
	box.append(t);
	setTimeout(() => t.remove(), kind === "bad" ? 7000 : 3500);
}

export const NOTE = { cut: 0, max: 16 };	// names shortened in the last edit or paste
const modeName = row => row.mode?.replace(/^\*/, "");

// A spreadsheet over an array of rows. Only the rows in view are drawn, so thousands stay quick.
// o: { cols, rows(): array, mutate(fn), newRow(), structural, max, emptyText(), menu(grid), onDropZone(rows, zone, copy) }
const ROW_H = 30;
const plain = s => String(s).toLowerCase().replace(/[^\p{L}\p{N}]/gu, "");	// a heading as pasted ones are compared
export class Grid {
	constructor(host, o) {
		this.o = o; this.cols = o.cols; this.labels = new Set([...this.cols, ...(o.otherCols ?? [])].flatMap(c => [c.l, ...(c.also ?? [])].map(plain)));
		this.ar = 0; this.ac = 0; this.sr = 0; this.sc = 0; this.rowMode = false;
		this.view = []; this.filter = ""; this.edit = null; this.range = [-1, -1]; this.sort = null; this.dropAt = -1;
		this.wrap = h("div", { class: "grid-wrap" + (o.short ? " short" : ""), tabindex: "0", role: "grid", "aria-label": o.label || say("Tabelle", "Table") });
		this.table = h("table", { class: "grid" });
		this.thead = h("thead"); this.tbody = h("tbody");
		this.table.append(h("colgroup", null, h("col", { style: "width:3.7rem" }), this.cols.map(c => h("col", { style: `width:${c.w}rem` }))), this.thead, this.tbody);
		this.wrap.append(this.table); host.append(this.wrap);
		this.head();
		this.wrap.addEventListener("scroll", () => {
			if (this.edit) this.commit(false);
			if (!this.raf) this.raf = requestAnimationFrame(() => { this.raf = 0; this.body(false); });
		});
		this.wrap.addEventListener("mousedown", e => this.down(e));
		this.wrap.addEventListener("dblclick", e => { if (e.target === this.knob || Date.now() - (this.noEdit ?? 0) < 600) return; const p = this.pos(e.target); if (p && p.c >= 0) { this.setActive(p.r, p.c); this.startEdit(); } });
		this.wrap.addEventListener("keydown", e => this.key(e));
		this.wrap.addEventListener("contextmenu", e => this.ctx(e));
		new ResizeObserver(() => this.body(false)).observe(this.wrap);
	}
	head() {
		const tr = h("tr", null, h("th", { class: "rn", text: "#" }));
		this.cols.forEach((c, ci) => {
			const th = h("th", { title: (c.tip ? c.tip + " · " : "") + (c.ro ? c.l : say(`${c.l} – Klick sortiert`, `${c.l} – click to sort`)) }, h("button", { class: "grid-sort", tabindex: "-1", text: c.l, onclick: () => this.sortBy(ci) }));
			if (this.sort && this.sort.c === ci) th.setAttribute("aria-sort", this.sort.dir > 0 ? "ascending" : "descending");
			tr.append(th);
		});
		this.thead.replaceChildren(tr);
	}
	get max() { return typeof this.o.max === "function" ? this.o.max() : this.o.max; }
	rows() { return this.o.rows() || []; }
	// Every column as wide as its heading and this table's own contents need, so that as many as possible fit the screen
	fit() {
		if (!this.o.fit || !this.wrap.clientWidth) return;
		const s = getComputedStyle(this.table), g = (Grid.pen ??= document.createElement("canvas").getContext("2d")), rows = this.rows();
		const width = (t, f) => { g.font = f; return g.measureText(t).width; }, font = `${s.fontSize} ${s.fontFamily}`;
		this.table.querySelectorAll("col").forEach((el, i) => {
			const c = this.cols[i - 1]; if (!c) return;
			const texts = new Set(rows.map((r, j) => c.na && c.na(r) ? "" : c.get(r, j)));
			let w = width(c.l, `600 ${font}`) + (this.sort?.c === i - 1 ? 16 : 0);
			for (const t of texts) w = Math.max(w, width(String(t).replace(/\d/g, "0"), font));	// figures are all as wide as a 0
			el.style.width = Math.ceil(Math.min(w + 12, c.w * 16)) + "px";
		});
	}
	rowAt(r) { return this.rows()[this.view[r]]; }
	canStructure(quiet) {
		const ok = this.o.structural && !this.filter && this.o.rows() != null;
		if (!ok && !quiet) toast(this.filter ? say("Geht nicht, solange gefiltert wird – bitte den Filter leeren.", "Not possible while a filter is active – clear the filter.") : say("Hier nicht möglich.", "Not possible here."), "warn");
		return ok;
	}
	setFilter(s) { this.filter = s.trim().toLowerCase(); this.wrap.scrollTop = 0; this.refresh(); }
	refresh() {
		const rows = this.rows();
		if (this.filter) {
			this.view = [];
			rows.forEach((r, i) => { if (this.cols.some(c => String(c.get(r, i)).toLowerCase().includes(this.filter))) this.view.push(i); });
		} else this.view = rows.map((_, i) => i);
		const n = this.view.length, nc = this.cols.length;
		this.ar = clamp(this.ar, 0, Math.max(0, n - 1)); this.sr = clamp(this.sr, 0, Math.max(0, n - 1));
		this.ac = clamp(this.ac, 0, nc - 1); this.sc = clamp(this.sc, 0, nc - 1);
		this.head(); this.fit(); this.body(true);
	}
	rect() {
		const r0 = Math.min(this.sr, this.ar), r1 = Math.max(this.sr, this.ar);
		if (this.rowMode) return { r0, r1, c0: 0, c1: this.cols.length - 1 };
		return { r0, r1, c0: Math.min(this.sc, this.ac), c1: Math.max(this.sc, this.ac) };
	}
	selReal() { if (!this.view.length) return []; const { r0, r1 } = this.rect(); return this.view.slice(r0, r1 + 1); }
	theadH() { return this.thead.offsetHeight || 34; }
	body(force) {
		const n = this.view.length, top = this.wrap.scrollTop, vh = this.wrap.clientHeight || 600;
		const a = Math.max(0, Math.floor(top / ROW_H) - 10), b = Math.min(n, Math.ceil((top + vh) / ROW_H) + 10);
		if (!force && a === this.range[0] && b === this.range[1]) return;
		if (this.edit) this.edit = null;
		this.range = [a, b];
		const rows = this.rows(), span = this.cols.length + 1, frag = document.createDocumentFragment();
		const spacer = px => h("tr", { class: "sp", "aria-hidden": "true" }, h("td", { colspan: span, style: `height:${px}px` }));
		if (a > 0) frag.append(spacer(a * ROW_H));
		for (let i = a; i < b; i++) frag.append(this.rowEl(i, rows[this.view[i]], this.view[i]));
		if (b < n) frag.append(spacer((n - b) * ROW_H));
		if (!n) frag.append(h("tr", null, h("td", { colspan: span, class: "grid-empty" }, this.filter ? say("Nichts passt zum Filter.", "Nothing matches the filter.") : (this.o.emptyText ? this.o.emptyText() : say("Keine Einträge", "No entries")))));
		this.tbody.replaceChildren(frag);
		this.paint();
	}
	rowEl(i, row, real) {
		const tr = document.createElement("tr"); tr.dataset.r = i;
		const rn = document.createElement("td"); rn.className = "rn";
		if (this.o.structural) { rn.title = this.o.dragTitle || ""; rn.append(h("span", { class: "grip", "aria-hidden": "true", text: "⠿" })); }
		rn.append(String(real + 1));
		if (this.o.editRow) rn.append(h("button", { class: "pen", tabindex: "-1", title: this.o.editTitle || "", "aria-label": this.o.editTitle || "", text: "✎" }));
		tr.append(rn);
		this.cols.forEach((c, ci) => {
			const td = document.createElement("td"); td.dataset.c = ci;
			const na = c.na && c.na(row);
			let cls = c.num ? "num" : "";
			if (na) cls += " c-na";
			else {
				td.textContent = td.title = c.get(row, real);
				const is = c.chk && c.chk(row);
				if (is) { cls += " " + is[0]; td.title = is[1]; }
			}
			td.className = cls; tr.append(td);
		});
		return tr;
	}
	paint() {
		const { r0, r1, c0, c1 } = this.rect(), has = this.view.length > 0;
		for (const tr of this.tbody.children) {
			const r = tr.dataset.r; if (r == null) continue;
			const ri = +r, inR = has && ri >= r0 && ri <= r1;
			tr.classList.toggle("drop-above", this.dropAt === ri);
			tr.classList.toggle("drop-below", this.dropAt === this.view.length && ri === this.view.length - 1);
			const tds = tr.children;
			tds[0].classList.toggle("sel", inR && this.rowMode);
			for (let k = 1; k < tds.length; k++) {
				const c = k - 1;
				tds[k].classList.toggle("sel", inR && c >= c0 && c <= c1 && !(r0 === r1 && c0 === c1));
				tds[k].classList.toggle("act", has && ri === this.ar && c === this.ac && this.wrap === document.activeElement);
			}
		}
		const on = has && !this.rowMode && !this.edit && this.wrap === document.activeElement, f = this.fill;
		this.knob ??= h("i", { class: "fill", title: say("Ziehen kopiert in die Nachbarzellen, Doppelklick füllt bis zum Ende", "Drag to copy into the cells beside, double-click fills to the end") });
		const at = on ? this.cellEl(r1, c1) : null;
		if (at) { if (this.knob.parentNode !== at) at.append(this.knob); } else this.knob.remove();
		this.tbody.querySelectorAll("td.fillp").forEach(td => td.classList.remove("fillp"));
		if (f) for (let r = Math.max(f.r0, this.range[0]); r <= Math.min(f.r1, this.range[1] - 1); r++) for (let c = f.c0; c <= f.c1; c++) this.cellEl(r, c)?.classList.add("fillp");
		if (this.o.onSel) this.o.onSel(this);
	}
	cellEl(r, c) { const tr = this.tbody.querySelector(`tr[data-r="${r}"]`); return tr ? tr.children[c + 1] : null; }
	pos(el) {
		const td = el && el.closest && el.closest("td"); if (!td || !this.tbody.contains(td)) return null;
		const tr = td.parentNode; if (tr.dataset.r == null) return null;
		return { r: +tr.dataset.r, c: td.classList.contains("rn") ? -1 : +td.dataset.c, td };
	}
	setActive(r, c, extend) {
		const n = this.view.length; if (!n) return;
		this.ar = clamp(r, 0, n - 1); this.ac = clamp(c, 0, this.cols.length - 1);
		if (!extend) { this.sr = this.ar; this.sc = this.ac; this.rowMode = false; }
		this.ensureVisible(); this.paint();
	}
	selectRows(a, b) { const n = this.view.length; if (!n) return; this.rowMode = true; this.sr = clamp(a, 0, n - 1); this.ar = clamp(b, 0, n - 1); this.ensureVisible(); this.paint(); }
	ensureVisible() {
		const w = this.wrap, top = this.ar * ROW_H, vh = w.clientHeight - this.theadH();
		if (top < w.scrollTop) w.scrollTop = top;
		else if (top + ROW_H > w.scrollTop + vh) w.scrollTop = top + ROW_H - vh;
		this.body(false);
		const td = this.cellEl(this.ar, this.ac);
		if (td) {
			const L = td.offsetLeft, R = L + td.offsetWidth, rn = this.tbody.querySelector("td.rn")?.offsetWidth || 50;
			const pin = this.cellEl(this.ar, 0), fix = this.ac && getComputedStyle(pin).position === "sticky" ? rn + pin.offsetWidth : rn;
			if (!this.ac && fix !== rn) return;
			if (L - fix < w.scrollLeft) w.scrollLeft = Math.max(0, L - fix);
			else if (R > w.scrollLeft + w.clientWidth) w.scrollLeft = R - w.clientWidth;
		}
	}
	focus() { this.wrap.focus({ preventScroll: true }); this.paint(); }

	// ---- the handle at the selection's lower right corner: dragging it copies the cells down, up or sideways ----
	fillDrag(e) {
		e.preventDefault(); this.wrap.focus({ preventScroll: true });
		const s = this.rect();
		if (e.detail > 1) { this.noEdit = Date.now(); this.fillTo({ r0: s.r1 + 1, r1: this.view.length - 1, c0: s.c0, c1: s.c1 }); return; }
		const move = ev => {
			const b = this.wrap.getBoundingClientRect();
			if (ev.clientY < b.top + this.theadH() + 6) this.wrap.scrollTop -= ROW_H / 2; else if (ev.clientY > b.bottom - 6) this.wrap.scrollTop += ROW_H / 2;
			if (ev.clientX > b.right - 6) this.wrap.scrollLeft += 15; else if (ev.clientX < b.left + 6) this.wrap.scrollLeft -= 15;
			const q = this.pos(document.elementFromPoint(clamp(ev.clientX, b.left + 2, b.left + this.wrap.clientWidth - 2), clamp(ev.clientY, b.top + this.theadH() + 2, b.top + this.wrap.clientHeight - 2)));
			if (!q) return;
			const c = Math.max(0, q.c), dr = q.r > s.r1 ? q.r - s.r1 : Math.min(0, q.r - s.r0), dc = c > s.c1 ? c - s.c1 : Math.min(0, c - s.c0);
			this.fill = !dr && !dc ? null : Math.abs(dr) >= Math.abs(dc) ? { ...s, r0: dr > 0 ? s.r1 + 1 : q.r, r1: dr > 0 ? q.r : s.r0 - 1 } : { ...s, c0: dc > 0 ? s.c1 + 1 : c, c1: dc > 0 ? c : s.c0 - 1 };
			this.paint();
		};
		const end = () => { document.removeEventListener("mousemove", move); document.removeEventListener("mouseup", up); document.removeEventListener("keydown", esc, true); document.body.classList.remove("ce-filling"); };
		const up = () => { end(); const f = this.fill; this.fill = null; if (f) this.fillTo(f); else this.paint(); };
		const esc = ev => { if (ev.key === "Escape") { ev.preventDefault(); ev.stopPropagation(); end(); this.fill = null; this.paint(); } };
		document.body.classList.add("ce-filling");
		document.addEventListener("mousemove", move); document.addEventListener("mouseup", up); document.addEventListener("keydown", esc, true);
	}
	fillTo(f) {	// the selection's cells over and over into the range f beside it
		const s = this.rect(), list = [], mod = (a, n) => ((a % n) + n) % n;
		for (let r = f.r0; r <= f.r1; r++) for (let c = f.c0; c <= f.c1; c++) {
			const sr = s.r0 + mod(r - s.r0, s.r1 - s.r0 + 1), sc = s.c0 + mod(c - s.c0, s.c1 - s.c0 + 1), col = this.cols[sc], row = this.rowAt(sr);
			if (!(col.na && col.na(row))) list.push([this.view[r], c, col.get(row, this.view[sr])]);
		}
		if (!list.length) { this.paint(); return; }
		this.apply(list);
		this.sr = Math.min(s.r0, f.r0); this.ar = Math.max(s.r1, f.r1); this.sc = Math.min(s.c0, f.c0); this.ac = Math.max(s.c1, f.c1);
		this.paint();
	}

	// ---- mouse ----
	down(e) {
		if (e.target.closest("input,select")) return;
		if (e.target === this.knob && e.button === 0) { this.fillDrag(e); return; }
		const pen = e.target.closest(".pen");
		if (pen && this.o.editRow) { e.preventDefault(); const r = +pen.closest("tr").dataset.r; this.selectRows(r, r); this.o.editRow(this.view[r]); return; }
		const p = this.pos(e.target); if (!p) return;
		if (this.edit) this.commit(false);
		e.preventDefault(); this.wrap.focus({ preventScroll: true });
		const { r0, r1 } = this.rect();
		if (e.button === 2) {
			const inside = p.r >= r0 && p.r <= r1 && (p.c < 0 || this.rowMode || (p.c >= this.rect().c0 && p.c <= this.rect().c1));
			if (!inside) { if (p.c < 0) this.selectRows(p.r, p.r); else this.setActive(p.r, p.c); }
			return;
		}
		let mode = "cells";
		if (p.c < 0) {
			if (e.shiftKey) { this.rowMode = true; this.ar = p.r; this.paint(); }
			else if (this.rowMode && p.r >= r0 && p.r <= r1) mode = "drag?";
			else { this.selectRows(p.r, p.r); mode = "drag?"; }
			if (mode !== "drag?") mode = "rows";
		} else if (e.shiftKey) { this.ar = p.r; this.ac = p.c; if (!this.rowMode) {} this.paint(); }
		else this.setActive(p.r, p.c);
		const y0 = e.clientY, x0 = e.clientX;
		const move = ev => {
			const rect = this.wrap.getBoundingClientRect();
			if (ev.clientY < rect.top + this.theadH() + 6) this.wrap.scrollTop -= ROW_H / 2;
			else if (ev.clientY > rect.bottom - 6) this.wrap.scrollTop += ROW_H / 2;
			if (mode === "drag?" && Math.abs(ev.clientY - y0) + Math.abs(ev.clientX - x0) > 6) {
				if (this.o.structural && !this.filter) { mode = "drag"; document.body.classList.add("ce-dragging"); }
				else mode = "rows";
			}
			if (mode === "drag") {
				const y = ev.clientY - rect.top + this.wrap.scrollTop - this.theadH();
				const over = document.elementFromPoint(ev.clientX, ev.clientY);
				const zone = over && over.closest("[data-drop-zone]");
				this.o.dropHover && this.o.dropHover(zone, ev.ctrlKey || ev.altKey);
				this.dropAt = zone || ev.clientX > rect.right || ev.clientX < rect.left ? -1 : clamp(Math.round(y / ROW_H), 0, this.view.length);
				this.paint(); return;
			}
			const q = this.pos(document.elementFromPoint(clamp(ev.clientX, rect.left + 2, rect.right - 2), clamp(ev.clientY, rect.top + this.theadH() + 2, rect.bottom - 2)));
			if (!q) return;
			this.ar = q.r; if (mode === "cells" && q.c >= 0) this.ac = q.c;
			this.paint();
		};
		const up = ev => {
			document.removeEventListener("mousemove", move); document.removeEventListener("mouseup", up);
			document.body.classList.remove("ce-dragging");
			if (mode === "drag") {
				const over = document.elementFromPoint(ev.clientX, ev.clientY), zone = over && over.closest("[data-drop-zone]");
				this.o.dropHover && this.o.dropHover(null);
				const at = this.dropAt; this.dropAt = -1;
				if (zone && this.o.onDropZone) this.o.onDropZone(this.selReal(), +zone.dataset.dropZone, ev.ctrlKey || ev.altKey);
				else if (at >= 0) this.moveTo(at);
				else this.paint();
			}
		};
		document.addEventListener("mousemove", move); document.addEventListener("mouseup", up);
	}
	ctx(e) {
		e.preventDefault();
		if (!this.o.menu) return;
		showMenu(e.clientX, e.clientY, this.o.menu(this));
	}

	// ---- keyboard ----
	key(e) {
		if (this.edit) return;
		const k = e.key, ctrl = e.ctrlKey || e.metaKey, n = this.view.length, nc = this.cols.length, shift = e.shiftKey;
		const page = Math.max(1, Math.floor((this.wrap.clientHeight - this.theadH()) / ROW_H) - 1);
		const mv = (dr, dc) => {
			if (!n) return;
			if (shift) { this.ar = clamp(this.ar + dr, 0, n - 1); if (!this.rowMode) this.ac = clamp(this.ac + dc, 0, nc - 1); this.ensureVisible(); this.paint(); }
			else this.setActive(this.ar + dr, this.ac + dc);
		};
		switch (k) {
		case "ArrowUp": if (e.altKey) this.moveRows(-1); else mv(ctrl ? -n : -1, 0); break;
		case "ArrowDown": if (e.altKey) this.moveRows(1); else mv(ctrl ? n : 1, 0); break;
		case "ArrowLeft": mv(0, ctrl ? -nc : -1); break;
		case "ArrowRight": mv(0, ctrl ? nc : 1); break;
		case "PageUp": mv(-page, 0); break;
		case "PageDown": mv(page, 0); break;
		case "Home": mv(ctrl ? -n : 0, -nc); break;
		case "End": mv(ctrl ? n : 0, nc); break;
		case "Tab":
			if (!n) return;
			if (!shift && this.ac === nc - 1) this.setActive(this.ar + 1, 0);
			else if (shift && this.ac === 0) this.setActive(this.ar - 1, nc - 1);
			else this.setActive(this.ar, this.ac + (shift ? -1 : 1));
			break;
		case "Enter": case "F2": this.startEdit(); break;
		case "Escape": this.sr = this.ar; this.sc = this.ac; this.rowMode = false; this.paint(); break;
		case "Delete":
			if ((ctrl || this.rowMode) && this.o.structural) this.deleteRows(); else this.clearCells();
			break;
		case "Backspace": this.startEdit(""); break;
		case "Insert": this.insertRow(); break;
		default:
			if (ctrl && !e.altKey) {
				const l = k.toLowerCase();
				if (l === "a") { if (n) { this.rowMode = true; this.sr = 0; this.ar = n - 1; this.paint(); } break; }
				if (l === "d") { this.fillDown(); break; }
				if (l === "j") { this.duplicateRows(); break; }
				return;
			}
			if (!e.altKey && k.length === 1) {
				const col = this.cols[this.ac], row = this.rowAt(this.ar);
				if (!row) return;
				if (col.sel && !col.free && k !== " ") { this.typeSelect(col, row, k); break; }
				this.startEdit(k === " " && col.sel ? null : k); break;
			}
			return;
		}
		e.preventDefault();
	}
	colTargets(v) {	// the value v for the active column in every selected row (where the column applies)
		const { r0, r1 } = this.rect(), col = this.cols[this.ac], list = [];
		for (let r = r0; r <= r1; r++) { const row = this.rowAt(r); if (row && !(col.na && col.na(row))) list.push([this.view[r], this.ac, v]); }
		return list;
	}
	typeSelect(col, row, ch) {	// a letter or digit on a list cell: the next option starting with it
		if (col.na && col.na(row)) return;
		const opts = col.sel(row), cur = col.get(row), t = ch.toLowerCase();
		const i0 = opts.findIndex(o => o[1] === cur);
		for (let d = 1; d <= opts.length; d++) {
			const o = opts[(i0 + d) % opts.length];
			if (String(o[1]).toLowerCase().startsWith(t)) { const l = this.colTargets(o[1]); this.apply(l.length > 1 ? l : [[this.view[this.ar], this.ac, o[1]]]); if (l.length > 1) toast(say(`${col.l}: ${o[1]} für ${l.length} Zeilen`, `${col.l}: ${o[1]} for ${l.length} rows`)); return; }
		}
	}

	// ---- editing a cell ----
	startEdit(initial) {
		if (!this.view.length) return;
		const col = this.cols[this.ac], row = this.rowAt(this.ar);
		if (!row || col.ro) return;
		if (col.na && col.na(row)) { toast(say(`„${col.l}“ gibt es bei ${modeName(row) || "dieser Zeile"} nicht.`, `"${col.l}" does not apply to ${modeName(row) || "this row"}.`), "warn"); return; }
		this.ensureVisible();
		const td = this.cellEl(this.ar, this.ac); if (!td) return;
		const old = col.get(row, this.view[this.ar]);
		let inp;
		if (col.sel && initial == null) {
			inp = h("select");
			const opts = col.sel(row);
			if (!opts.some(o => o[1] === old)) inp.append(h("option", { value: old, text: old }));
			let grp = null, gname;
			for (const o of opts) {
				const opt = h("option", { value: o[1], text: o[2] || o[1] });
				if (o[3]) { if (o[3] !== gname) { gname = o[3]; grp = h("optgroup", { label: o[3] }); inp.append(grp); } grp.append(opt); }
				else { gname = undefined; inp.append(opt); }
			}
			inp.value = old;
		} else {
			inp = h("input", { type: "text", spellcheck: "false", autocomplete: "off", title: col.max ? say(`höchstens ${col.max} Zeichen`, `at most ${col.max} characters`) : null });
			inp.value = initial != null ? initial : old;
			if (col.max) {	// the limit as the radio counts it: umlauts become two letters (ä -> ae)
				const fit = () => { let v = inp.value; while (v && ascii(v).length > col.max) v = v.slice(0, -1); if (v !== inp.value) { inp.value = v; inp.classList.add("full"); setTimeout(() => inp.classList.remove("full"), 400); } };
				inp.addEventListener("input", fit); fit();
			}
		}
		td.classList.add("editing"); td.classList.remove("act"); td.textContent = ""; td.append(inp);
		this.edit = { inp, td, r: this.ar, c: this.ac, old, real: this.view[this.ar] };
		inp.focus();
		if (initial == null && inp.select) inp.select();
		if (inp.tagName === "SELECT") { try { inp.showPicker(); } catch (x) {} inp.addEventListener("change", () => this.commit(true)); }
		inp.addEventListener("keydown", e => {
			e.stopPropagation();
			if (e.key === "Enter" && (e.ctrlKey || e.metaKey)) { e.preventDefault(); this.edit.all = true; this.commit(true); return; }
			if (e.key === "Enter") { e.preventDefault(); this.commit(true); this.setActive(this.ar + (e.shiftKey ? -1 : 1), this.ac); }
			else if (e.key === "Tab") { e.preventDefault(); this.commit(true); this.key(new KeyboardEvent("keydown", { key: "Tab", shiftKey: e.shiftKey })); }
			else if (e.key === "Escape") { e.preventDefault(); this.edit = null; this.body(true); this.focus(); }
			else if (inp.tagName === "INPUT" && (e.key === "ArrowUp" || e.key === "ArrowDown") && initial != null) {
				e.preventDefault(); this.commit(true); this.setActive(this.ar + (e.key === "ArrowUp" ? -1 : 1), this.ac);
			}
		});
		inp.addEventListener("blur", () => { if (this.edit && this.edit.inp === inp) this.commit(false); });
	}
	commit(back) {
		const ed = this.edit; if (!ed) return;
		this.edit = null;
		const v = ed.inp.value, multi = this.rect().r1 > this.rect().r0 && (ed.all || ed.inp.tagName === "SELECT");
		if (multi) { const l = this.colTargets(v); this.apply(l); if (l.length > 1) toast(say(`${this.cols[ed.c].l}: „${v}“ für ${l.length} Zeilen`, `${this.cols[ed.c].l}: "${v}" for ${l.length} rows`)); }
		else if (v !== ed.old) this.apply([[ed.real, ed.c, v]]); else this.body(true);
		if (back) this.focus();
	}
	apply(list, extra) {	// [[real row, column, text]], all as one undo step
		const errs = []; NOTE.cut = 0;
		this.o.mutate(() => {
			if (extra) extra();
			const rows = this.rows();
			const mode = this.cols.findIndex(c => c.k === "mode");	// a row's mode first: it says which other fields there are
			for (const [ri, ci, v] of [...list].sort((x, y) => x[0] - y[0] || (y[1] === mode) - (x[1] === mode))) {
				const row = rows[ri], col = this.cols[ci];
				if (!row || !col || col.ro || !col.set || (col.na && col.na(row))) continue;
				try { col.set(row, v); } catch (e) { errs.push(e.message); }
			}
		});
		if (errs.length) toast(errs[0] + (errs.length > 1 ? say(` (und ${errs.length - 1} weitere)`, ` (and ${errs.length - 1} more)`) : ""), "bad");
		if (NOTE.cut) toast(say(`${NOTE.cut} Name(n) auf ${NOTE.max} Zeichen gekürzt`, `${NOTE.cut} name(s) shortened to ${NOTE.max} characters`), "warn");
		return errs.length;
	}

	// ---- clipboard ----
	copyText() {
		if (!this.view.length) return "";
		const { r0, r1, c0, c1 } = this.rect(), rows = this.rows(), out = [];
		if (this.rowMode) out.push(this.cols.map(c => tsvCell(c.l)).join("\t"));	// whole rows carry their column names
		for (let r = r0; r <= r1; r++) {
			const row = rows[this.view[r]], line = [];
			for (let c = c0; c <= c1; c++) line.push(this.cols[c].get(row, this.view[r]));
			out.push(line.map(tsvCell).join("\t"));
		}
		return out.join("\r\n");
	}
	pasteText(text) {
		let data = parseTSV(text); if (!data.length) return;
		const lab = plain, mine = this.cols.map(c => [c.l, ...(c.also ?? [])].map(lab));
		let map = null;	// a first line of column names: values go to the columns of the same name
		if (data.length > 1 && data[0].filter(v => v.trim()).length >= 2 && data[0].every(v => !v.trim() || this.labels.has(lab(v)))) {
			map = data[0].map(v => v.trim() ? mine.findIndex(m => m.includes(lab(v))) : -1); data.shift();
			if (!map.some(x => x >= 0)) { toast(say("Die eingefügten Spalten passen nicht zu dieser Tabelle", "The pasted columns do not match this table"), "warn"); return; }
		}
		const { r0, r1, c0, c1 } = this.rect(), list = [];
		if (!map && data.length === 1 && data[0].length === 1 && (r1 > r0 || c1 > c0)) {	// one value into every selected cell
			for (let r = r0; r <= r1; r++) for (let c = c0; c <= c1; c++) { const col = this.cols[c], row = this.rowAt(r); if (!(col.na && col.na(row))) list.push([this.view[r], c, data[0][0]]); }
			this.apply(list); toast(say(`${list.length} Zellen gesetzt`, `${list.length} cells set`)); return;
		}
		if (map && this.canStructure(true)) {	// whole channels: inserted below the current row
			if (this.max) { const room = this.max - this.rows().length; if (data.length > room) { toast(say(`Nur noch Platz für ${Math.max(0, room)}`, `Only room for ${Math.max(0, room)} more`), "warn"); data = data.slice(0, Math.max(0, room)); } }
			if (!data.length) return;
			const at = this.view.length ? Math.max(this.sr, this.ar) + 1 : 0;
			data.forEach((line, i) => line.forEach((v, j) => { if (map[j] >= 0) list.push([at + i, map[j], v]); }));
			list.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
			const bad = this.apply(list, () => this.rows().splice(at, 0, ...data.map(() => this.o.newRow())));
			this.selectRows(at, at + data.length - 1);
			if (!bad) toast(say(`${data.length} eingefügt`, `${data.length} pasted`));
			return;
		}
		if (!this.view.length && !this.canStructure(true)) return;
		const startR = this.view.length ? r0 : 0, startC = map ? 0 : this.rowMode ? 0 : c0;
		const colOf = j => map ? map[j] : startC + j;
		let add = Math.max(0, startR + data.length - this.view.length);
		if (add && !this.canStructure(true)) { data = data.slice(0, this.view.length - startR); add = 0; }
		if (add && this.max) { const room = Math.max(0, this.max - this.rows().length); if (add > room) { toast(say(`Nur noch Platz für ${room}`, `Only room for ${room} more`), "warn"); data = data.slice(0, this.view.length - startR + room); add = room; } }
		const base = this.rows().length;
		data.forEach((line, i) => line.forEach((v, j) => {
			const c = colOf(j); if (c < 0 || c >= this.cols.length) return;
			const r = startR + i, real = r < this.view.length ? this.view[r] : base + (r - this.view.length);
			list.push([real, c, v]);
		}));
		list.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
		const bad = this.apply(list, add ? () => { const rows = this.rows(); for (let i = 0; i < add; i++) rows.push(this.o.newRow()); } : null);
		this.rowMode = false; this.sr = startR; this.sc = startC; this.ar = Math.min(this.view.length - 1, startR + data.length - 1);
		this.ac = Math.min(this.cols.length - 1, startC + Math.max(1, ...data.map(l => l.length)) - 1);
		this.ensureVisible(); this.paint();
		if (!bad) toast(say(`${data.length} Zeile(n) eingefügt`, `${data.length} row(s) pasted`) + (add ? say(`, davon ${add} neu`, `, ${add} of them new`) : ""));
	}
	clearCells() {
		if (!this.view.length) return;
		const { r0, r1, c0, c1 } = this.rect(), list = [];
		for (let r = r0; r <= r1; r++) for (let c = c0; c <= c1; c++) {
			const col = this.cols[c], row = this.rowAt(r);
			if (col.ro || (col.na && col.na(row)) || col.k === "rx") continue;	// RX is never cleared by Delete
			list.push([this.view[r], c, col.k === "off" ? "0" : ""]);
		}
		if (list.length) this.apply(list);
	}
	fillDown() {
		const { r0, r1, c0, c1 } = this.rect(); if (r1 <= r0) return;
		const list = [];
		for (let c = c0; c <= c1; c++) { const v = this.cols[c].get(this.rowAt(r0), this.view[r0]); for (let r = r0 + 1; r <= r1; r++) list.push([this.view[r], c, v]); }
		this.apply(list);
	}

	// ---- rows ----
	insertRow() {
		if (!this.canStructure()) return;
		if (this.max && this.rows().length >= this.max) { toast(say(`Höchstens ${this.max} Einträge`, `At most ${this.max} entries`), "warn"); return; }
		const at = this.view.length ? Math.max(this.sr, this.ar) + 1 : 0;
		this.o.mutate(() => this.rows().splice(at, 0, this.o.newRow()));
		this.setActive(at, 0);
	}
	duplicateRows() {
		const sel = this.selReal(); if (!sel.length) return;
		if (this.max && this.rows().length + sel.length > this.max) { toast(say(`Höchstens ${this.max} Einträge`, `At most ${this.max} entries`), "warn"); return; }
		const at = sel[sel.length - 1] + 1;
		this.o.mutate(() => { const rows = this.rows(); rows.splice(at, 0, ...sel.map(i => clone(rows[i]))); });
		if (!this.filter) this.selectRows(at, at + sel.length - 1);
		toast(say(`${sel.length} dupliziert`, `${sel.length} duplicated`));
	}
	deleteRows() {
		const sel = this.selReal(); if (!sel.length || !this.o.structural) return;
		const top = Math.min(this.sr, this.ar);
		this.o.mutate(() => { const rows = this.rows(); for (const i of [...sel].sort((a, b) => b - a)) rows.splice(i, 1); });
		this.rowMode = false; this.setActive(top, this.ac);
		toast(say(`${sel.length} gelöscht – Strg+Z macht es rückgängig`, `${sel.length} deleted – Ctrl+Z undoes it`));
	}
	moveRows(d) {
		if (!this.canStructure()) return;
		const { r0, r1 } = this.rect(), n = this.view.length;
		if (!n || (d < 0 && r0 === 0) || (d > 0 && r1 === n - 1)) return;
		this.moveTo(d < 0 ? r0 - 1 : r1 + 2);
	}
	moveTo(pos) {
		if (!this.canStructure()) return;
		const { r0, r1 } = this.rect(), cnt = r1 - r0 + 1;
		if (pos >= r0 && pos <= r1 + 1) { this.paint(); return; }
		const at = pos > r1 ? pos - cnt : pos;
		this.o.mutate(() => { const rows = this.rows(); const items = rows.splice(r0, cnt); rows.splice(at, 0, ...items); });
		const keepRow = this.rowMode;
		this.sr = at; this.ar = at + cnt - 1; this.rowMode = keepRow || cnt > 1;
		if (!this.rowMode) { this.sc = this.ac; }
		this.ensureVisible(); this.paint();
	}
	sortBy(ci, dir) {
		const col = this.cols[ci];
		if (col.ro || !this.canStructure()) return;
		dir = dir || (this.sort && this.sort.c === ci ? -this.sort.dir : 1);
		const key = col.sortv || (r => col.get(r));
		this.o.mutate(() => {
			const rows = this.rows();
			const keyed = rows.map((r, i) => [key(r), i, r]);
			keyed.sort((a, b) => (typeof a[0] === "number" && typeof b[0] === "number" ? a[0] - b[0] : String(a[0]).localeCompare(String(b[0]), undefined, { numeric: true, sensitivity: "base" })) * dir || a[1] - b[1]);
			rows.splice(0, rows.length, ...keyed.map(k => k[2]));
		});
		this.sort = { c: ci, dir }; this.head();
		toast(say(`Sortiert nach ${col.l}, ${dir > 0 ? "aufsteigend" : "absteigend"}`, `Sorted by ${col.l} ${dir > 0 ? "ascending" : "descending"}`));
	}
}
export function tsvCell(v) { v = String(v ?? ""); return /[\t\r\n"]/.test(v) ? '"' + v.replace(/"/g, '""') + '"' : v; }
function parseTSV(text) {
	text = String(text).replace(/\r\n?/g, "\n").replace(/\n$/, "");
	if (!text) return [];
	return parseDelimited(text, "\t");
}
export function parseDelimited(text, d) {
	const rows = []; let row = [], f = "", q = false;
	for (let i = 0; i < text.length; i++) {
		const ch = text[i];
		if (q) { if (ch === '"') { if (text[i + 1] === '"') { f += '"'; i++; } else q = false; } else f += ch; continue; }
		if (ch === '"' && f === "") { q = true; continue; }
		if (ch === d) { row.push(f); f = ""; continue; }
		if (ch === "\n" || ch === "\r") { if (ch === "\r" && text[i + 1] === "\n") i++; row.push(f); rows.push(row); row = []; f = ""; continue; }
		f += ch;
	}
	if (f !== "" || row.length) { row.push(f); rows.push(row); }
	return rows;
}

// ---- context menu ----
let menuEl = null;
export function closeMenu() { if (menuEl) { menuEl.remove(); menuEl = null; } }
export function showMenu(x, y, items) {
	closeMenu();
	menuEl = h("div", { class: "ctx", role: "menu" });
	for (const it of items) {
		if (it === "-") { menuEl.append(h("hr")); continue; }
		if (it.label) { menuEl.append(h("div", { class: "lbl", text: it.label })); continue; }
		const b = h("button", { class: "btn", role: "menuitem", disabled: it.off ? true : null }, it.t, it.k ? h("kbd", { text: it.k }) : null);
		b.addEventListener("mousedown", e => e.preventDefault());
		b.addEventListener("click", () => { closeMenu(); it.f(); });
		menuEl.append(b);
	}
	$(".ced").append(menuEl);
	const r = menuEl.getBoundingClientRect();
	menuEl.style.left = Math.min(x, innerWidth - r.width - 8) + "px";
	menuEl.style.top = Math.min(y, innerHeight - r.height - 8) + "px";
}
document.addEventListener("mousedown", e => { if (menuEl && !menuEl.contains(e.target)) closeMenu(); });
document.addEventListener("keydown", e => { if (e.key === "Escape") closeMenu(); }, true);
window.addEventListener("blur", closeMenu);

