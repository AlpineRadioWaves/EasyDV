// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The site's service worker, written by tools/make_sw.py from tools/sw.template.js: do not edit sw.js itself.
// Online: the network first, so the site is never older than on GitHub. Offline: the copy made at installation.
"use strict";
const VERSION = "886501a952b8";
const CACHE = "easydv-" + VERSION;
const FILES = [
 "./",
 "index.html",
 "manifest.webmanifest",
 "site/codeplug.css",
 "site/codeplug.js",
 "site/cps-cols.js",
 "site/cps-grid.js",
 "site/cps-model.js",
 "site/cps-radio.js",
 "site/dial.js",
 "site/fonts/sora-latin-ext-wght-normal.woff2",
 "site/fonts/sora-latin-wght-normal.woff2",
 "site/i18n.js",
 "site/ids.js",
 "site/idsdb.js",
 "site/main.js",
 "site/mirror-link.js",
 "site/mirror.js",
 "site/projects/easysa-1.png",
 "site/projects/easysa-lite.png",
 "site/projects/easyvna-1.png",
 "site/projects/easyvna-2.png",
 "site/projects/easyvna-3.png",
 "site/sat-link.js",
 "site/satellites.js",
 "site/style.css",
 "flasher/css/flasher.css",
 "flasher/data/c7000-stub.json",
 "flasher/data/extended-radio.json",
 "flasher/data/features.json",
 "flasher/data/firmware-languages.json",
 "flasher/data/flash-boards.json",
 "flasher/data/flash-dm36.json",
 "flasher/data/radios.json",
 "flasher/data/releases.json",
 "flasher/data/site.json",
 "flasher/data/variants.json",
 "flasher/i18n/de.json",
 "flasher/i18n/en.json",
 "flasher/i18n/es.json",
 "flasher/i18n/ja.json",
 "flasher/i18n/ko.json",
 "flasher/i18n/ru.json",
 "flasher/js/codeplug/bootimage.js",
 "flasher/js/codeplug/channelmodes.js",
 "flasher/js/codeplug/detect.js",
 "flasher/js/codeplug/fastlink.js",
 "flasher/js/codeplug/fields.js",
 "flasher/js/codeplug/iddb.js",
 "flasher/js/codeplug/image.js",
 "flasher/js/codeplug/kv.js",
 "flasher/js/codeplug/mode_am.js",
 "flasher/js/codeplug/mode_dstar.js",
 "flasher/js/codeplug/mode_m17.js",
 "flasher/js/codeplug/mode_nxdn.js",
 "flasher/js/codeplug/mode_p25.js",
 "flasher/js/codeplug/mode_t3.js",
 "flasher/js/codeplug/mode_ysf.js",
 "flasher/js/codeplug/modebytes.js",
 "flasher/js/codeplug/model.js",
 "flasher/js/codeplug/modes.js",
 "flasher/js/codeplug/records.js",
 "flasher/js/codeplug/rt950-format.js",
 "flasher/js/codeplug/rt950-transport.js",
 "flasher/js/codeplug/stock_baofeng.js",
 "flasher/js/codeplug/stock_tyt.js",
 "flasher/js/codeplug/transport.js",
 "flasher/js/diag.js",
 "flasher/js/flasher/adapter.js",
 "flasher/js/flasher/app.js",
 "flasher/js/flasher/backends.js",
 "flasher/js/flasher/backup.js",
 "flasher/js/flasher/beta.js",
 "flasher/js/flasher/bfloader.js",
 "flasher/js/flasher/bootkey.js",
 "flasher/js/flasher/buildfit.js",
 "flasher/js/flasher/bytes.js",
 "flasher/js/flasher/c7000.js",
 "flasher/js/flasher/c7000ui.js",
 "flasher/js/flasher/c7000v1.js",
 "flasher/js/flasher/codecmap.js",
 "flasher/js/flasher/codecsave.js",
 "flasher/js/flasher/custommodes.js",
 "flasher/js/flasher/decide.js",
 "flasher/js/flasher/dfu.js",
 "flasher/js/flasher/dom.js",
 "flasher/js/flasher/explain.js",
 "flasher/js/flasher/f4stub.js",
 "flasher/js/flasher/fake.js",
 "flasher/js/flasher/fakec7000.js",
 "flasher/js/flasher/iap.js",
 "flasher/js/flasher/iapui.js",
 "flasher/js/flasher/langsuggest.js",
 "flasher/js/flasher/languages.js",
 "flasher/js/flasher/link.js",
 "flasher/js/flasher/lz4.js",
 "flasher/js/flasher/manifest.js",
 "flasher/js/flasher/manual.js",
 "flasher/js/flasher/migrate.js",
 "flasher/js/flasher/netmode.js",
 "flasher/js/flasher/nocodec.js",
 "flasher/js/flasher/openfw.js",
 "flasher/js/flasher/origbackup.js",
 "flasher/js/flasher/origversion.js",
 "flasher/js/flasher/plan.js",
 "flasher/js/flasher/protect.js",
 "flasher/js/flasher/radiotop.js",
 "flasher/js/flasher/readers.js",
 "flasher/js/flasher/releases.js",
 "flasher/js/flasher/restore.js",
 "flasher/js/flasher/select.js",
 "flasher/js/flasher/stephistory.js",
 "flasher/js/flasher/stockfw.js",
 "flasher/js/flasher/stub.js",
 "flasher/js/flasher/trail.js",
 "flasher/js/flasher/update.js",
 "flasher/js/flasher/usbserial.js",
 "flasher/js/flasher/usmart.js",
 "flasher/js/flasher/variant.js",
 "flasher/js/flasher/vendorfile.js",
 "flasher/js/flasher/version.js",
 "flasher/js/flasher/zip.js",
 "flasher/js/i18n.js",
 "flasher/js/problemreport.js",
 "flasher/js/report.js",
 "flasher/js/support.js",
 "flasher/static/img/radios/db25d-frame.svg",
 "flasher/static/img/radios/db25d.svg",
 "flasher/static/img/radios/dm32-frame.svg",
 "flasher/static/img/radios/dm32.svg",
 "flasher/static/img/radios/dm36-frame.svg",
 "flasher/static/img/radios/dm36.svg",
 "flasher/static/img/screens/160x128/boot.png",
 "flasher/static/img/screens/160x128/stub_entry.png",
 "flasher/static/img/screens/240x320i10x5/boot.png",
 "flasher/static/img/screens/240x320i10x5/stub_entry.png",
 "docs/images/air-meter.png",
 "docs/images/air.png",
 "docs/images/aprs-radar-station.png",
 "docs/images/aprs-radar.png",
 "docs/images/auto-ask.png",
 "docs/images/auto-heard.png",
 "docs/images/auto-menu.png",
 "docs/images/auto.png",
 "docs/images/bandscope.png",
 "docs/images/chan.png",
 "docs/images/db25d/auto.png",
 "docs/images/db25d/autoask.png",
 "docs/images/db25d/autoheard.png",
 "docs/images/db25d/automenu.png",
 "docs/images/db25d/autowent.png",
 "docs/images/db25d/call.png",
 "docs/images/db25d/chan.png",
 "docs/images/db25d/dstar.png",
 "docs/images/db25d/fm.png",
 "docs/images/db25d/held.png",
 "docs/images/db25d/home.png",
 "docs/images/db25d/m17.png",
 "docs/images/db25d/meter.png",
 "docs/images/db25d/micgain.png",
 "docs/images/db25d/modeset.png",
 "docs/images/db25d/nxdn.png",
 "docs/images/db25d/p25.png",
 "docs/images/db25d/quick.png",
 "docs/images/db25d/recent.png",
 "docs/images/db25d/save.png",
 "docs/images/db25d/savezone.png",
 "docs/images/db25d/setup.png",
 "docs/images/db25d/squelch.png",
 "docs/images/db25d/station.png",
 "docs/images/db25d/stations.png",
 "docs/images/db25d/tools.png",
 "docs/images/db25d/txmic.png",
 "docs/images/db25d/typing.png",
 "docs/images/db25d/value.png",
 "docs/images/db25d/wheel.png",
 "docs/images/db25d/ysf.png",
 "docs/images/db25d/zones.png",
 "docs/images/dm36/fm.png",
 "docs/images/dm36/home.png",
 "docs/images/dm36/station.png",
 "docs/images/dm36/txmic.png",
 "docs/images/dmr.png",
 "docs/images/dstar.png",
 "docs/images/dual.png",
 "docs/images/fall.png",
 "docs/images/flasher-boot-db25d.png",
 "docs/images/flasher-boot.png",
 "docs/images/flasher-loader-db25d.png",
 "docs/images/flasher-loader.png",
 "docs/images/fm.png",
 "docs/images/freq-scan-zone.png",
 "docs/images/freq-scan.png",
 "docs/images/hearing-cc.png",
 "docs/images/hold-keys.png",
 "docs/images/m17.png",
 "docs/images/mdc-rx.png",
 "docs/images/mdc-set.png",
 "docs/images/messenger-list.png",
 "docs/images/messenger.png",
 "docs/images/meter.png",
 "docs/images/mic-gain.png",
 "docs/images/nxdn.png",
 "docs/images/p25.png",
 "docs/images/quick.png",
 "docs/images/radio-ids.png",
 "docs/images/radio-meter.png",
 "docs/images/radio.png",
 "docs/images/recent-entry.png",
 "docs/images/recent.png",
 "docs/images/reverse.png",
 "docs/images/rx.png",
 "docs/images/sat-passes.png",
 "docs/images/sat-position.png",
 "docs/images/sat-track.png",
 "docs/images/sat-utc.png",
 "docs/images/save-zone.png",
 "docs/images/save.png",
 "docs/images/settings.png",
 "docs/images/setup.png",
 "docs/images/sstv-rx.png",
 "docs/images/sstv-tx.png",
 "docs/images/start.png",
 "docs/images/station-list.png",
 "docs/images/station.png",
 "docs/images/talk-to.png",
 "docs/images/theme-dark.png",
 "docs/images/theme-light.png",
 "docs/images/tone-1750.png",
 "docs/images/tools.png",
 "docs/images/typing.png",
 "docs/images/vfo-step-list.png",
 "docs/images/vfo-step.png",
 "docs/images/vox.png",
 "docs/images/ysf.png",
 "docs/images/zones.png",
 "docs/icons/icon-180.png",
 "docs/icons/icon-192-maskable.png",
 "docs/icons/icon-192.png",
 "docs/icons/icon-512-maskable.png",
 "docs/icons/icon-512.png"
];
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
