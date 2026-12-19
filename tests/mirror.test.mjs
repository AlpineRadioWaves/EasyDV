// SPDX-License-Identifier: GPL-3.0-or-later
// The site's screen mirror against the firmware's own C code (tests/host/uiSideSim, made in the prepared tree): what the
// changed rows add up to is the radio's picture.
//   node tests/mirror.test.mjs PATH/TO/uiSideSim
import assert from "node:assert";
import { spawn } from "node:child_process";
import { Mirror } from "../site/mirror-link.js";
import { Link } from "../flasher/js/flasher/link.js";

class Stream {
	constructor(p) { this.p = p; this.buf = new Uint8Array(0); p.stdout.on("data", d => { this.buf = Buffer.concat([this.buf, d]); }); }
	clear() { this.buf = new Uint8Array(0); }
	take(n) { const r = this.buf.slice(0, n); this.buf = this.buf.slice(n); return r; }
	write(b) { return new Promise(r => this.p.stdin.write(b, r)); }
}
const script = "menu+ wait:900 menu+ wait:900 4 3 8 9 5 ok wait:900 menu- menu- menu- menu- menu- wait:900 ok wait:300 down down";
for (const env of [{}, { NO_MIRROR: "1" }]) {
	const p = spawn(process.argv[2], ["--geom", "240x320i10x5", "--script", script, "--out", "serve"], { env: { ...process.env, ...env }, stdio: ["pipe", "pipe", "ignore"] });
	const link = new Link(new Stream(p)), v = await link.version(), m = new Mirror(link, v.inset.split(",").map(Number));
	let parts = 0, fast;
	m.changed = () => parts++;
	m.started = f => { fast = f; };
	setTimeout(() => { m.on = false; }, script.split(" ").length * 420 + 9000);
	await m.run();
	const got = m.px.slice(), whole = new Mirror(link, m.inset);
	assert.equal(fast, !env.NO_MIRROR);
	assert.ok(await whole.picture());
	assert.deepEqual([m.width, m.height], [240, 320]);
	assert.deepEqual(got, whole.px);
	assert.ok(new Set(got).size > 5 && parts > 5);
	console.log(`${fast ? "changed rows" : "whole pictures"}: ${parts} parts, the same picture at the end`);
	p.stdin.end();
}
