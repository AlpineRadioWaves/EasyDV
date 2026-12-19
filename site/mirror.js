// EasyDV site: the Screen Mirror tab
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW
import { Mirror } from "./mirror-link.js?v=1";
import { SerialStream, Link, knownRadioPort, serialSupported } from "../flasher/js/flasher/link.js";
import { serialApi } from "../flasher/js/flasher/usbserial.js";
import { CABLES } from "../flasher/js/flasher/adapter.js";

const $ = id => document.getElementById("mi-" + id), canvas = $("screen"), ctx = canvas.getContext("2d"), stage = $("stage");
let mirror = null, stream = null, image = null, queued = false, text = [""];

const say = (key = "", bad = false) => { text = [key, bad]; $("state").textContent = key ? t(key) : ""; $("state").className = bad ? "err" : "mut"; };
const label = () => { $("go").textContent = t(mirror ? "mi_stop" : "mi_go"); };
function draw(m) {
	if (queued) return;
	queued = true;
	requestAnimationFrame(() => {
		queued = false;
		const [top, bottom, left, right] = m.inset, w = m.width - left - right, h = m.height - top - bottom;
		if (canvas.width !== w || canvas.height !== h || !image) { canvas.width = w; canvas.height = h; image = ctx.createImageData(w, h); stage.classList.add("live"); fit(); $("save").disabled = false; }
		const out = new Uint32Array(image.data.buffer);
		for (let y = 0; y < h; y++) out.set(m.px.subarray((y + top) * m.width + left, (y + top) * m.width + left + w), y * w);
		ctx.putImageData(image, 0, 0);
	});
}
function fit() {
	if (!image) return;
	const full = document.fullscreenElement === stage, dpr = devicePixelRatio || 1, sharp = $("sharp").checked;
	const wide = full ? innerWidth : stage.clientWidth - 24, high = full ? innerHeight : Math.max(320, innerHeight - stage.getBoundingClientRect().top - scrollY - 44);
	let k = Math.min(wide / canvas.width, high / canvas.height);
	if (sharp && k * dpr >= 1) k = Math.floor(k * dpr) / dpr;	// every dot the same size
	canvas.style.width = canvas.width * k + "px"; canvas.style.height = canvas.height * k + "px";
	canvas.style.imageRendering = sharp ? "pixelated" : "auto";
}
async function go() {
	if (mirror) { mirror.on = false; return; }
	if (!serialSupported()) return say("ide_browser", true);
	$("go").disabled = true;
	try {
		say("mi_connect");
		const known = await knownRadioPort(CABLES, p => !!p.board);
		stream = known?.stream || await SerialStream.open(await serialApi().requestPort({ filters: CABLES }));
		const link = new Link(stream, { timeout: 700 }), v = await link.version().catch(() => null);
		if (!v) return say("ide_silent", true);
		if (v.programming_locked === "1") return say("ide_locked", true);
		mirror = new Mirror(link, (v.inset || "0,0,0,0").split(",").map(Number), draw);
		mirror.started = fast => say(fast ? "mi_on" : "mi_slow");
		$("go").disabled = false; label();
		await mirror.run();
		say("mi_off");
	} catch (e) {
		if (e?.name === "NotFoundError") say();	// no port picked
		else say(mirror ? "mi_lost" : "ide_silent", true);
	} finally {
		mirror = null;
		try { await stream?.close(); } catch { /* gone */ }
		stream = null;
		$("go").disabled = false; label();
	}
}
function save() {
	if (!image) return;
	const c = document.createElement("canvas"), k = 4, x = c.getContext("2d"), a = document.createElement("a"), d = new Date();
	c.width = canvas.width * k; c.height = canvas.height * k; x.imageSmoothingEnabled = false; x.drawImage(canvas, 0, 0, c.width, c.height);
	a.href = c.toDataURL("image/png"); a.download = `easydv-${d.toISOString().slice(0, 10)}-${d.toTimeString().slice(0, 8).replace(/:/g, "")}.png`; a.click();
}
const full = () => document.fullscreenElement ? document.exitFullscreen() : stage.requestFullscreen?.();

$("go").onclick = go; $("save").onclick = save; $("full").onclick = full; stage.ondblclick = full; $("sharp").onchange = fit;
window.addEventListener("resize", fit);
document.addEventListener("fullscreenchange", () => setTimeout(fit, 50));
document.addEventListener("keydown", e => {
	if (document.getElementById("t-mirror").hidden || e.metaKey || e.ctrlKey || e.altKey || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName) && e.target.type !== "checkbox") return;
	if (e.key === "f") full(); else if (e.key === "s") save();
});
new MutationObserver(() => { label(); if (text[0]) say(...text); }).observe(document.documentElement, { attributes: true, attributeFilter: ["lang"] });
// another tab of this page may need the cable
window.addEventListener("hashchange", () => { if (mirror && location.hash !== "#mirror") mirror.on = false; });
label();
