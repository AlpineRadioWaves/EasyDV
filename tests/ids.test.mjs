// SPDX-License-Identifier: GPL-3.0-or-later
// The site's ID loader against the firmware's own C code (tests/host/cpsSim, made in the prepared tree):
//   node tests/ids.test.mjs PATH/TO/cpsSim [USERS]
import assert from "node:assert";
import { spawn, execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { IdWriter } from "../site/ids.js";
import { parse, countries, entries, write, iddbSize, kindOf, NXDN_MAX } from "../site/idsdb.js";

const sim = process.argv[2], many = Number(process.argv[3] || 300000), dir = mkdtempSync(tmpdir() + "/ids");
class Stream {	// a SerialStream over the simulator's stdin and stdout
	constructor(p) { this.p = p; this.buf = new Uint8Array(0); p.stdout.on("data", d => { this.buf = Buffer.concat([this.buf, d]); }); }
	clear() { this.buf = new Uint8Array(0); }
	take(n) { const r = this.buf.slice(0, n); this.buf = this.buf.slice(n); return r; }
	write(b) { return new Promise(r => this.p.stdin.write(b, r)); }
}
const radios = [{ id: "dm32", codeplug: { base: 0, end: 0xE00000, names: ["sim"] } }];

const small = parse('RADIO_ID,CALLSIGN,FIRST_NAME,LAST_NAME,CITY,STATE,COUNTRY\r\n2320001,q0aa,Jürgen Karl,X,Wien,,Austria\r\n' +
	'2320002,Q0BB,"Anna, Maria",Y,Graz,,Austria\r\n2620001,Q0CC,,Z,Berlin,,Germany\r\n2320001,Q0DUP,No,,,,Austria\r\nbad,line\r\n');
assert.deepEqual(small.map(u => [u.id, u.call, u.first, u.country]), [[2320001, "Q0AA", "Jürgen", "Austria"], [2320002, "Q0BB", "Anna,", "Austria"], [2620001, "Q0CC", "", "Germany"]]);
assert.deepEqual(countries(small), [["Austria", 2], ["Germany", 1]]);
assert.equal(parse("no,such,file").length, 0);

// RadioID's nxdn.csv, with and without a header row
const nx = parse("RADIO_ID,CALLSIGN,FIRST_NAME,LAST_NAME,CITY,STATE,COUNTRY\n1,Q0NA,Eva,X,Wien,,Austria\n65519,Q0NB,Karl,Y,Bern,,Switzerland\n");
assert.deepEqual(nx.map(u => u.id), [1, NXDN_MAX - 16]);
assert.deepEqual(parse("1234,Q0NC,Max\n").map(u => [u.id, u.call, u.first, u.country]), [[1234, "Q0NC", "Max", ""]]);
assert.equal(kindOf(nx), "nxdn");
assert.equal(kindOf(small), "dmr");

const names = ["Johann", "Peter", "Michael", "Anna", "Robert", "Wolfgang", "Maximiliana", "Jo"];
let csv = "RADIO_ID,CALLSIGN,FIRST_NAME,LAST_NAME,CITY,STATE,COUNTRY\n2320001,Q0AA,Jürgen Karl,X,Wien,,Austria\n";
for (let i = 1; i < many; i++) csv += `${2320001 + i * 3},Q${i % 10}${(i * 7919).toString(36).toUpperCase()},${names[i % 8]}${i % 97 ? "" : i},Last,City,State,Country ${i % 50}\n`;
let t0 = Date.now();
const users = [...parse(csv), ...nx], list = entries(users, new Set(countries(users).map(([n]) => n)));
const db = write(list, 0xE00000);
console.log(`${db.count} entries, ${(iddbSize(db) / 1e6).toFixed(2)} MB, made in ${Date.now() - t0} ms`);
assert.equal(db.dropped, 0);
assert.equal(db.count, many + nx.length);

// a radio with a codeplug: nothing outside the database's area may change
const before = dir + "/before.bin", after = dir + "/after.bin";
execFileSync(sim, ["--populate", "--dump", before], { input: "" });
for (const run of [1, 2]) {
	const p = spawn(sim, ["--image", run === 1 ? before : after, "--dump", after]);
	const w = new IdWriter(new Stream(p)), steps = new Set();
	const n = await w.store(() => db.image, radios, s => steps.add(s));
	p.stdin.end();
	await new Promise(r => p.on("close", r));
	console.log(`run ${run}: ${n} blocks, ${w.fast ? "fast protocol" : "CPS"}`);
	if (run === 1) assert.deepEqual([...steps], ["connect", "building", "write", "verify"]);
	else assert.equal(n, 0);	// the same database again: nothing to write
}
const a = readFileSync(before), b = readFileSync(after);
assert.equal(a.length, b.length);
for (let i = 0; i < a.length; i++)
	if (a[i] !== b[i]) assert.ok((i >= 0x50000 && i < 0x90000) || (i >= 0xD8000 && i < 0xE00000) ||
		(i >= 0x19000 && i < 0x20000 /* the radio's write journal */), `byte 0x${i.toString(16)} changed`);
const pickIds = [0, 1, 96, many >> 1, many - 1, many, many + 1].map(i => list[i]);
const out = execFileSync(sim, ["--image", after, "--detail", "--list", ...pickIds.flatMap(r => ["--iddb", String(r.id)])], { input: "", maxBuffer: 1e8 }).toString();
for (const r of pickIds) assert.ok(out.includes(r.text), `${r.id} ${r.text}`);
assert.equal(list[0].text, "Q0AA Jurgen");
// EasyDV: the call sign index, for D-STAR, M17 and YSF: a call sign to its ID, any case, the lowest of a call's IDs
const callPicks = [list[0], list[1], list[many >> 1], list[many - 1]].map(r => r.text.split(" ")[0]);
const calls = execFileSync(sim, ["--image", after, "--list", "--detail", ...callPicks.flatMap(c => ["--iddb-call", c]), "--iddb-call", "q0aa",
	"--iddb-call", "Q0NOPE", "--iddb-call", "Q0AA B"], { input: "", maxBuffer: 1e8 }).toString();
for (const c of callPicks) {
	const want = list.find(r => r.text.split(" ")[0] === c).id;
	assert.ok(calls.includes(`iddb call ${c} ${want}\n`), `call ${c} ${want}`);
}
assert.ok(calls.includes("iddb call q0aa 2320001\n") && calls.includes("iddb call Q0NOPE 0\n"));
assert.ok(calls.includes("iddb call Q0AA B 0\n"));	// nothing is taken off a call sign (D-STAR's module stays)
console.log(`call sign index: ${db.calls} call signs`);
// an older firmware is refused before anything is written
const p = spawn(sim, ["--features", "FM,DMR,CPS_FAST"]);
await assert.rejects(new IdWriter(new Stream(p)).store(() => db.image, radios), /old_firmware/);
p.kill();
console.log("ids.test: all passed");
