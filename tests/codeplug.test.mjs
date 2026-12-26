// SPDX-License-Identifier: GPL-3.0-or-later
// The site's codeplug editor against the firmware's own C code (tests/host/cpsSim, made in the prepared tree):
//   node tests/codeplug.test.mjs PATH/TO/cpsSim
import assert from "node:assert";
import { spawn, execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { toState, apply, addTo, newCh, switchMode, emptyState, sanitize, unite, clone, MODES } from "../site/cps-model.js";
import { identify, readImage, writeImage } from "../site/cps-radio.js";
import { decode } from "../flasher/js/codeplug/model.js";
import { decodeArea, setValue, getValue, putArea } from "../flasher/js/codeplug/kv.js";

const sim = process.argv[2], dir = mkdtempSync(tmpdir() + "/cps");
class Stream {
	constructor(p) { this.p = p; this.buf = new Uint8Array(0); p.stdout.on("data", d => { this.buf = Buffer.concat([this.buf, d]); }); }
	clear() { this.buf = new Uint8Array(0); }
	take(n) { const r = this.buf.slice(0, n); this.buf = this.buf.slice(n); return r; }
	write(b) { return new Promise(r => this.p.stdin.write(b, r)); }
}
const radios = [{ id: "dm32", codeplug: { base: 0, end: 0xE00000, names: ["sim"] } }];
async function radio(image, fn) {	// the simulator with this flash file, and the file as it leaves it
	const p = spawn(sim, ["--image", image, "--dump", image]);
	try { return await fn(await identify(new Stream(p), radios)); }
	finally { p.stdin.end(); await new Promise(r => p.on("close", r)); }
}
const flat = st => { const o = clone(st); for (const z of o.zones) for (const c of z.ch) { c.n = 0; c.x = null; } for (const t of o.tgs) t.n = 0; return o; };

const flash = dir + "/radio.bin";
execFileSync(sim, ["--populate", "--dump", flash], { input: "" });
let img = await radio(flash, l => readImage(l));
let st = toState(decode(img));
console.log(`read: ${st.zones.length} zones, ${st.zones.flatMap(z => z.ch).length} channels, ${st.tgs.length} contacts, ${st.lists.filter(l => l.tg.length).length} lists`);

// EasyDV's own records in the settings area: an edit must not lose them
const mine = [0x7E01, 0x7E02, 0x7E03, 0x7E05, 0x7E06].map((k, i) => [k, Uint8Array.from({ length: 123 + i * 40 }, (_, j) => (j * 7 + i) & 255)]);
const seed = img.clone();
putArea(seed.bytes, mine.reduce((e, [k, v]) => setValue(e, k, v), decodeArea(seed.bytes).entries));
await radio(flash, async l => writeImage(l, seed, await readImage(l)));
img = await radio(flash, l => readImage(l));
const keys = (i, skip = 0) => mine.every(([k, v]) => k === skip || Buffer.compare(Buffer.from(getValue(decodeArea(i.bytes).entries, k) ?? []), Buffer.from(v)) === 0);
assert.ok(keys(img));

// the CUSTOM theme's colors (0x7E07): RGB565 behind the version, read back as written (to RGB565's steps), stable
{
	const t = toState(decode(img));
	assert.equal(t.rs.theme, null);
	t.rs.theme = ["#000000", "#ffffff", "#202020", "#b0b0b0", "#ff9a1f", "#402800", "#ff6050", "#50e070"];
	const out = apply(t, img);
	assert.deepEqual([...getValue(decodeArea(out.bytes).entries, 0x7E07)],
		[1, 0x00, 0x00, 0xFF, 0xFF, 0x04, 0x21, 0x96, 0xB5, 0xC3, 0xFC, 0x40, 0x41, 0x0A, 0xFB, 0x0E, 0x57]);
	assert.deepEqual(toState(decode(out)).rs.theme, ["#000000", "#ffffff", "#212021", "#b5b2b5", "#ff9a19", "#422800", "#ff6152", "#52e373"]);
	assert.deepEqual(apply(toState(decode(out)), out).bytes, out.bytes);
}

// EasyDV: the messenger's quick texts (0x7E08): version, count, then 24 characters each; read back, stable, and through the store
{
	const t = toState(decode(img));
	assert.equal(t.rs.quick, null);
	t.rs.quick = ["QRV?", "73 de OE4JHW", "A text that is far too long for the radio"];
	const out = apply(t, img), v = getValue(decodeArea(out.bytes).entries, 0x7E08);
	assert.equal(v.length, 244);
	assert.deepEqual([...v.subarray(0, 8)], [1, 3, 0, 0, 0x51, 0x52, 0x56, 0x3F]);
	assert.deepEqual(toState(decode(out)).rs.quick, ["QRV?", "73 de OE4JHW", "A text that is far too l"]);
	assert.deepEqual(apply(toState(decode(out)), out).bytes, out.bytes);
	assert.deepEqual(sanitize(JSON.parse(JSON.stringify(toState(decode(out))))).rs.quick, ["QRV?", "73 de OE4JHW", "A text that is far too l"]);
}

// EasyDV: what the radio changed itself since it was read (stations, mic gains) stays when an older state is written; only
// what was edited here goes over it, also after the browser's store, also when adding
{
	const t0 = toState(decode(img));
	t0.rs.fm = [{ f: 99900, name: "OE3" }];
	t0.rs.mic = [5, 5, 5, 5, 5, 5, 5];
	const first = apply(t0, img), old = toState(decode(first));	// the editor's state after this write
	const radioNow = first.clone();	// on the radio: other stations and gains since
	const k = toState(decode(first)); k.rs.fm = [{ f: 88600, name: "KRONEHIT" }];
	putArea(radioNow.bytes, setValue(decodeArea(radioNow.bytes).entries, 0x7E03, getValue(decodeArea(apply(k, first).bytes).entries, 0x7E03)));
	putArea(radioNow.bytes, setValue(decodeArea(radioNow.bytes).entries, 0x7E05, Uint8Array.from([1, 7, 7, 7, 7, 7, 7, 7])));
	const now = decode(radioNow);
	for (const s of [old, sanitize(JSON.parse(JSON.stringify(old)))]) {
		const out = apply(s, radioNow);
		assert.deepEqual(toState(decode(out)).rs.fm, [{ f: 88600, name: "KRONEHIT" }]);
		assert.deepEqual(toState(decode(out)).rs.mic, [7, 7, 7, 7, 7, 7, 7]);
		assert.deepEqual(toState(decode(apply(addTo(toState(now), s), radioNow))).rs.fm, [{ f: 88600, name: "KRONEHIT" }]);
	}
	const ed = clone(old);
	ed.rs.mic = [3, 3, 3, 3, 3, 3, 3];
	const out = apply(ed, radioNow);
	assert.deepEqual(toState(decode(out)).rs.mic, [3, 3, 3, 3, 3, 3, 3]);
	assert.deepEqual(toState(decode(out)).rs.fm, [{ f: 88600, name: "KRONEHIT" }]);
	assert.deepEqual(toState(decode(apply(addTo(toState(now), ed), radioNow))).rs.mic, [3, 3, 3, 3, 3, 3, 3]);
}

// nothing edited: nothing changes, also after the browser's store
st = toState(decode(img));
assert.deepEqual(apply(st, img).bytes, img.bytes);
assert.deepEqual(apply(sanitize(JSON.parse(JSON.stringify(st))), img).bytes, img.bytes);
assert.equal(await radio(flash, async l => writeImage(l, apply(st, img), await readImage(l))), 0);

// one channel of every mode, edits, a deleted zone, a list, talk groups
const z = { name: "All modes", ch: [] };
for (const [i, [mode]] of MODES.entries()) {
	const c = newCh({ name: `Ch ${mode}`, rx: 438500000 + i * 25000, tx: 430900000 + i * 25000 });
	switchMode(c, mode);
	z.ch.push(c);
}
const by = m => z.ch.find(c => c.mode === m);
Object.assign(by("FM"), { wide: true, rt: 885, tt: 0x8013, sq: 4, pw: 1 });
Object.assign(by("AM"), { rx: 118100000 });
Object.assign(by("DMR"), { tg: 232, cc: 7, ts: 2, rxl: 70, pw: 5, skip: true });
Object.assign(by("DSTAR"), { to: "OE4JHW", r1: "OE4XUB B", r2: "OE4XUB G" });
Object.assign(by("M17"), { code: "3", to: "M17-ABC" });
Object.assign(by("NXDN 4800"), { code: "5", tg: 1234 });
Object.assign(by("NXDN 9600"), { code: "5/9", tg: 99, call: "P" });
Object.assign(by("P25"), { code: "F7E/123", tg: 10200, pw: 3 });
Object.assign(by("YSF DN"), { code: "1/2", to: "ALL" });
Object.assign(by("YSF VW"), { code: "7", to: "OE4JHW" });
st.lists[69] = { name: "Austria", tg: [232, 2321, -2320001] };
st.tgs.push({ name: "OE weit", id: 232, call: "G", ts: 0, n: 0 });
st.zones.splice(1, 1);
st.zones.splice(0, 0, z, { name: "Twice", ch: [clone(by("DMR")), { ...clone(by("DMR")), name: "Other", cc: 1 }] });
Object.assign(st.me, { name: "OE4JHW", id: "2324001", nx: "4001", m17: "OE4JHW" });
st.rs = { gh: 6, ph: 10, callEndTone: false, totWarnTone: true, batteryTone: null, txDenyTone: true, mic: [5, 7, 3, 5, 9, 1, 6] };
const blocks = await radio(flash, async l => { const have = await readImage(l); return writeImage(l, apply(st, have), have); });
img = await radio(flash, l => readImage(l));
let got = toState(decode(img));
// the Radio tab's settings came back as written; batteryTone (null) as it was: not set
for (const k of Object.keys(st.rs)) assert.deepEqual(got.rs[k], st.rs[k], k);
assert.ok(blocks > 0 && keys(img, 0x7E05));	// the mic gains are the Radio tab's now
assert.deepEqual([...getValue(decodeArea(img.bytes).entries, 0x7E05)], [1, ...st.rs.mic]);
const same = (a, b) => { assert.deepEqual(flat(a).zones.filter(x => !x.loose), flat(b).zones.filter(x => !x.loose)); assert.deepEqual(a.lists, b.lists); };
same(got, st);
assert.equal(got.tgs.find(t => t.id === 232).name, "OE weit");
assert.ok(got.tgs.some(t => t.id === 2321) && got.tgs.some(t => t.id === 2320001 && t.call === "P"));
assert.deepEqual([got.me.name, got.me.id, got.me.nx, got.me.m17], ["OE4JHW", "2324001", "4001", "OE4JHW"]);
assert.equal(got.zones[1].ch[0].n, got.zones[0].ch.find(c => c.mode === "DMR").n);	// one channel in two zones
assert.notEqual(got.zones[1].ch[0].n, got.zones[1].ch[1].n);
assert.deepEqual(apply(got, img).bytes, img.bytes);
console.log(`edited: ${blocks} blocks, ${got.zones.length} zones back as written`);

// back out of a digital mode, and added to a radio that has a codeplug
for (const c of got.zones[0].ch) switchMode(c, "FM");
img = apply(got, img);
same(toState(decode(img)), got);
const add = emptyState();
add.zones = [{ name: "all MODES", ch: [newCh({ name: "New", rx: 145500000, tx: 145500000 })] }, { name: "Extra", ch: [clone(by("DMR"))] }];
add.lists[0] = { name: "Added", tg: [91] };
add.zones[1].ch[0].rxl = 1;
const sum = addTo(toState(decode(img)), add), after = toState(decode(apply(sum, img)));
assert.equal(after.zones.filter(x => !x.loose).length, got.zones.filter(x => !x.loose).length + 1);
assert.equal(after.zones[0].ch.length, 1);
const ex = after.zones.find(x => x.name === "Extra").ch[0];
assert.equal(after.lists[ex.rxl - 1].name, "Added");
assert.equal(after.me.name, "OE4JHW");

// limits are said, not cut
const full = emptyState();
full.zones = Array.from({ length: 14 }, (_, i) => ({ name: `Z${i}`, ch: Array.from({ length: 75 }, (_, j) => newCh({ name: `c${i}-${j}`, rx: 145500000, tx: 145500000 })) }));
assert.throws(() => apply(full, img), /1050/);
full.zones.length = 3;
for (const c of full.zones.flatMap(x => x.ch)) switchMode(c, "DSTAR"), c.to = "OE4JHW";
assert.throws(() => apply(full, img), /digital/);
assert.equal(unite(full).list.length, 225);

const out = execFileSync(sim, ["--image", flash, "--list"], { input: "", maxBuffer: 1e8 }).toString();
for (const n of ["Ch DSTAR", "Ch M17", "Ch P25", "Twice", "OE weit"]) assert.ok(out.includes(n), n);
console.log("ok");
process.exit(0);
