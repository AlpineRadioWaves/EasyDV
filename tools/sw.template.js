// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The site's service worker, written by tools/make_sw.py from tools/sw.template.js: do not edit sw.js itself.
// Online: the network first, so the site is never older than on GitHub. Offline: the copy made at installation.
"use strict";
const VERSION = "__VERSION__";
const CACHE = "easydv-" + VERSION;
const FILES = __FILES__;
const TIMEOUT_MS = 6000;	// a network that hangs counts as none

self.addEventListener("install", (e) => {
	e.waitUntil((async () => {
		const c = await caches.open(CACHE);
		// one by one: a file that fails does not stop the others
		await Promise.all(FILES.map((f) => c.add(new Request(f, { cache: "reload" })).catch(() => {})));
		await self.skipWaiting();
	})());
});

self.addEventListener("activate", (e) => {
	e.waitUntil((async () => {
		for (const k of await caches.keys()) {
			if (k.startsWith("easydv-") && k !== CACHE) await caches.delete(k);
		}
		await self.clients.claim();
	})());
});

// the firmware images, the flasher's statistics and anything of other sites are never kept
const keep = (url) => url.origin === self.location.origin && !url.pathname.includes("/firmware/") && !url.pathname.endsWith(".bin");

async function fromCache(req) {
	const c = await caches.open(CACHE);
	return (await c.match(req)) || (await c.match(req, { ignoreSearch: true })) ||
		(req.mode === "navigate" ? await c.match("index.html") : undefined);
}

self.addEventListener("fetch", (e) => {
	const req = e.request;
	if (req.method !== "GET") return;
	const url = new URL(req.url);
	if (!keep(url)) return;
	e.respondWith((async () => {
		try {
			// a race and not an AbortController: a navigation's request takes no options
			let t;
			const late = new Promise((_, no) => { t = setTimeout(() => no(new Error("timeout")), TIMEOUT_MS); });
			const res = await Promise.race([fetch(req), late]);
			clearTimeout(t);
			if (res.ok && res.type === "basic") {
				const copy = res.clone();
				caches.open(CACHE).then((c) => c.put(req, copy)).catch(() => {});
			}
			return res;
		} catch (err) {
			const hit = await fromCache(req);
			if (hit) return hit;
			throw err;
		}
	})());
});
