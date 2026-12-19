// EasyDV site: the radio's screen over the programming cable
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW
// From EasyDV 0.9.2 on the radio sends the rows that changed (core/debuglink/dl_mirror.h); an older one whole pictures
import { decodeBlock } from "../flasher/js/flasher/lz4.js";

const SHOT = 5, PACKED = 3, ROWS = 4, BAD_ARG = 2, sleep = ms => new Promise(r => setTimeout(r, ms));
const u16 = (b, o) => b[o] | b[o + 1] << 8, u32 = (b, o) => (u16(b, o) | u16(b, o + 2) << 16) >>> 0;

export class Mirror {
	// link: the flasher's Link; changed(this) after every part of a picture. px: RGBA words of width x height
	constructor(link, inset, changed = () => {}) { Object.assign(this, { link, inset, changed, width: 0, height: 0, px: null, on: true }); }

	size(b) {
		const w = u16(b, 0), h = u16(b, 2);
		if (w !== this.width || h !== this.height) Object.assign(this, { width: w, height: h, px: new Uint32Array(w * h).fill(0xFF000000) });
		return (w + 1) >> 1;	// bytes of a row
	}
	// rows at 4 bpp with the palette they were drawn in: the next picture's may be another
	put(first, n, data, pal, at) {
		const colors = Array.from({ length: 16 }, (_, i) => { const c = u16(pal, at + 2 * i), r = c >> 11, g = c >> 5 & 63, b = c & 31; return (255 << 24 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | (r << 3 | r >> 2)) >>> 0; });
		const w = this.width, stride = (w + 1) >> 1;
		for (let y = 0; y < n; y++) for (let x = 0; x < w; x++) { const v = data[y * stride + (x >> 1)]; this.px[(first + y) * w + x] = colors[x & 1 ? v & 15 : v >> 4]; }
		this.changed(this);
	}
	async rows(all) {	// one reply. true: something came
		const r = await this.link.request(SHOT, new Uint8Array([ROWS, all ? 1 : 0])), stride = this.size(r), n = u16(r, 8);
		if (n) this.put(u16(r, 6), n, decodeBlock(r.subarray(42), n * stride), r, 10);
		this.drawing = (r[4] & 2) !== 0;
		return n > 0;
	}
	async picture() {	// a whole one; false when the radio drew meanwhile
		const parts = [];
		let at = 0, total = 1, frame, pal, stride;
		while (at < total) {
			const q = new Uint8Array([at & 255, at >> 8 & 255, at >> 16, 0, PACKED]);
			let r;
			try { r = await this.link.request(SHOT, q); } catch (e) { if (e.status === BAD_ARG) return false; throw e; }
			frame ??= u32(r, 22);
			if (u32(r, 22) !== frame || (r[26] & 1) || r[4] !== 4) return false;
			stride = this.size(r); total = u32(r, 10); pal = r;
			parts.push(...r.subarray(59)); at += r.length - 59;
		}
		this.put(0, this.height, decodeBlock(Uint8Array.from(parts), this.height * stride), pal, 27);
		return true;
	}
	async fast() { try { await this.rows(true); return true; } catch (e) { if (e.status === BAD_ARG) return false; throw e; } }
	async run() {	// until on is false or the connection is gone
		const fast = await this.fast();
		this.started?.(fast);
		let all = false, misses = 0;
		while (this.on) {
			try {
				if (fast) { if (!await this.rows(all)) await sleep(this.drawing ? 3 : 15); }
				else await sleep(await this.picture() ? 320 : 60);	// the pause in which the radio may draw
				all = false; misses = 0;
			} catch (e) {
				if (this.link.s.lost || ++misses > 8) throw e;
				all = true;	// a reply went missing, and its rows with it
			}
		}
	}
}
