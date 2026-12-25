#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
"""Makes what the web flasher tab of the site needs, under flasher/ and firmware/.

  python3 tools/make_site.py flasher DIR   copy the flasher from a clone of dm32-web-cps-flasher (FLASHER_PIN), cut down
                                           to the DM-32UV and to the image in this repository
  python3 tools/make_site.py dm36 RFDIR     the Baofeng DM-36 from a clone of RadioFoundry (after its #607)
  python3 tools/make_site.py release       after tools/build.sh: the image, its manifest and the flasher's catalog

The flasher is MIT: RadioFoundry's, changed by lyra XE1POC. Every file keeps its header; what this script changes is in
EDITS. An edit that no longer fits stops the script.
"""
import hashlib, json, os, re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "flasher"
FLASHER_PIN = "5735525"
REPO = "https://github.com/AlpineRadioWaves/EasyDV"
EDITION = 4             # goes up when EDITS change: browsers fetch the modules again
LANGS = ("en", "es", "ru", "ja", "ko")
BOARDS = ("dm32", "db25d")
SCREEN_SUFFIX = {"dm32": "", "db25d": "-db25d"}       # docs/images/flasher-boot*.png, flasher-loader*.png

# cut out below: the card's functions, from its address to the next comment
RT950 = ('const RT950_FLASHER = ROOT + "flash/rt950/?lang=" + LANG;\n'
         'const RT950_SOURCE = "https://github.com/donttellmeimcute/RT-950-Pro-Web-Flasher/blob/main/firmware/README.md";\n'
         'const RT950_LICENSE = "https://github.com/Hertzz58/Radtel-RT950-Pro-Firmware/blob/6c4d419b71eba8e227d9c0de322a51bbb1b755fc/LICENSE";\n'
         '\n'
         'function rt950Card() {\n'
         '\treturn h("a", { class: "choice", href: RT950_FLASHER, "data-radio": "rt950pro" },\n'
         '\t\th("strong", {}, "Radtel RT-950 Pro"),\n'
         '\t\th("span", { class: "small" }, t("flash.rt950pro.experimental")),\n'
         '\t\th("span", { class: "small muted" }, t("flash.rt950pro.card")),\n'
         '\t\th("span", { class: "small" }, t("flash.rt950pro.open")));\n'
         '}\n'
         '\n'
         'function rt950SourceLinks() {\n'
         '\treturn h("p", { class: "small muted" }, "RT-950 Pro: ",\n'
         '\t\th("a", { href: RT950_SOURCE, target: "_blank", rel: "noopener noreferrer" }, t("flash.rt950pro.source")), " · ",\n'
         '\t\th("a", { href: RT950_LICENSE, target: "_blank", rel: "noopener noreferrer" }, t("flash.rt950pro.license")));\n'
         '}\n'
         '\n')

# the progress bar is the site's dial (site/dial.js); one line says to stay on the page, once
DOM = [
    ('export function progressBar(', 'import { dial } from "../../../site/dial.js?v=1";	// EasyDV: from the site\n\nexport function progressBar('),
    ('	const bar = h("span");\n	const text = h("span", { class: "small muted" });\n',
     '	const text = h("span", { class: "dial-label" }), big = h("span", { class: "dial-pct", "aria-hidden": "true" });\n'),
    ('{ class: "progress", role: "progressbar", "aria-valuemin": 0, "aria-valuemax": 100 }, bar);',
     '{ class: "dial", role: "progressbar", "aria-label": t("flash.progress.label"), "aria-valuemin": 0, "aria-valuemax": 100 });\n	const face = dial(track);'),
    ('h("p", { class: "notice bad progress-stay", hidden: true }, h("strong", {}, t("flash.stay_on_page")))',
     'h("span", { class: "dial-stay", hidden: true }, t("flash.stay_on_page"))'),
    ('	const el = h("div", {}, track, text, wait, warn);\n',
     '	const shown = h("div", { hidden: true }, h("div", { class: "dial-head" }, h("div", {}, text, warn, wait), big), track);\n'
     '	const el = h("div", { class: "dial-box" }, shown);\n'),
    ('		track.className = "progress";\n', '		face.stop();\n'),
    ('			bar.style.width = pct + "%";\n', '			shown.hidden = false;\n			face.set(done, total);\n'),
    ('			text.textContent = `${label} ${pct}%`.trim();\n', '			text.textContent = label;\n			big.textContent = `${pct} %`;\n'),
    ('			track.className = "progress active";\n', ''),
]

# A firmware file of the user's own (an older EasyDV, the original firmware, a backup) has a card on the start page and
# stands open on the pages that choose the firmware, not in a fold
OWN_FILE = [
    ('choice("update", "⟳"), choice("install", "⤓"), choice("backup", "⎘")',
     'choice("update", "⟳"), choice("install", "⤓"), choice("file", "▤"), choice("backup", "⎘")'),
    ('STEPS.update = ["update", "write", "done"];\n',
     'STEPS.update = ["update", "write", "done"];\nSTEPS.file = ["file"];	// EasyDV: what the file is says which task it goes on to\n'),
    ('|| { update: updateView, radio: radioView,', '|| { file: fileView, update: updateView, radio: radioView,'),
    ('const NO_TRANSFER = new Set(["radio",', 'const NO_TRANSFER = new Set(["file", "radio",'),
    # the file stays chosen when the radio answers
    ('	S.firmware = null;\n	S.buildOptions = { ...r.flash.fixed_options };\n', '	S.firmware = ownFile();\n	S.buildOptions = { ...r.flash.fixed_options };\n'),
    ('		? "p25-phase2" : S.current.preset || p.version?.preset;\n	S.firmware = null;\n',
     '		? "p25-phase2" : S.current.preset || p.version?.preset;\n	S.firmware = ownFile();\n'),
    ('					h("li", {}, t("flash.update.step_choose"))),\n',
     '					h("li", {}, t("flash.update.step_choose"))), ownFile() ? ownFileLine(draw) : null,\n'),
    ('custom ? customFirmwareOptions(draw) : null, backup, backupPanel, image, status));',
     'custom ? customFirmwareOptions(draw) : null, ownFileLine(draw), backup, backupPanel, ownFile() ? null : image, status));'),
    ('		const rel = selectedFirmwareRelease();\n		const busy = !!S.build && !S.build.error;\n		S.forward(',
     '		const rel = ownFile() ? { version: ownFile().manifest.version, size: ownFile().image.length, sha256: ownFile().manifest.image.sha256 } : selectedFirmwareRelease();\n'
     '		const busy = !!S.build && !S.build.error;\n		S.forward('),
    ('			h("p", { class: "small muted" }, t("flash.fw.codec")),\n			image,\n',
     '			ownFileLine(draw),\n			h("p", { class: "small muted" }, t("flash.fw.codec")),\n			ownFile() ? null : image,\n'),
    ('	const status = h("div");\n	const vendor = S.radio && backend().vendorRestore;\n',
     '	const status = h("div");\n	if (!S.radio) selectRadio(sideRadioData());	// EasyDV: from the sidebar\n	const vendor = S.radio && backend().vendorRestore;\n'),
    ('		const m = manifest || await forDevBuild(S.board, f.data);\n',
     '		const m = manifest || await forDevBuild(S.board, f.data);\n'
     '		if (!manifest) m.version = /easydv-(\\d+\\.\\d+\\.\\d+)/.exec(latin(f.data))?.[1] || m.version;\n'),
    ('function customFirmwareOptions(redraw) {\n', '''// EasyDV: the firmware from a file of the user's own
const latin = (data) => new TextDecoder("latin1").decode(data);
const ownFile = () => (S.firmware?.origin === "own" ? S.firmware : null);
const ownFileName = () => (/^\\d/.test(ownFile().manifest.version) ? `EasyDV ${ownFile().manifest.version}` : t("flash.file.other")) + ` (${ownFile().source})`;

// The file chosen and the way back to this site's image, or the picker for one
function ownFileLine(redraw) {
	const status = h("div");
	if (!ownFile()) return h("div", { class: "own-file" }, h("b", {}, t("flash.file.another")),
		filePicker(t("flash.build.own_image"), S.task === "update" ? ".bin,.zip" : ".bin", (f) => (S.task === "update" ? takeFile(f, status, redraw) : loadOwnImage(f, redraw))), status);
	return h("div", { class: "notice ok own-file" }, h("p", {}, t("flash.file.chosen", { what: ownFileName() })),
		button(t("flash.file.drop", { version: selectedFirmwareRelease()?.version || "" }), () => { S.firmware = null; S.c7want = null; redraw(); }, { quiet: true }));
}

function fileView() {
	const status = h("div");
	const go = (task, step) => () => { S.task = task; S.step = step; render(); };
	if (ownFile()) {
		const choice = (key, onclick) => h("button", { class: "choice", type: "button", onclick }, h("strong", {}, t(`flash.file.${key}`)), h("span", { class: "small muted" }, t(`flash.file.${key}_text`)));
		return panel(t("flash.task.file"), notice(t("flash.file.chosen", { what: ownFileName() }), "ok"), h("p", {}, h("b", {}, t("flash.file.runs"))),
			h("div", { class: "choice-grid" }, choice("on_easydv", go("update", 0)), sideRadio() === "db25d" ? null : choice("on_stock", go("install", 2))),
			h("p", { class: "small muted" }, h("a", { href: "#", onclick: (e) => { e.preventDefault(); S.firmware = null; render(); } }, t("flash.file.again"))));
	}
	return panel(t("flash.task.file"), h("p", {}, t("flash.file.lead")),
		h("ul", {}, (sideRadio() === "db25d" ? ["easydv"] : ["easydv", "stock", "backup"]).map((k) => h("li", {}, h("b", {}, t(`flash.file.is_${k}`)), " ", t(`flash.file.is_${k}_text`)))),
		h("div", { class: "own-file" }, filePicker(t("flash.file.pick"), ".bin,.zip", (f) => takeFile(f, status, render))), status);
}

// EasyDV and its kin are installed, the original firmware and a backup go to the restore
async function takeFile(f, status, redraw) {
	status.replaceChildren(h("p", { class: "muted" }, spinner(), f.name));
	const restore = () => { S.task = "restore"; S.step = 0; };
	try {
		if (!S.radio) selectRadio(sideRadioData());	// EasyDV: from the sidebar
		const files = await unzip(f.data).catch(() => null);
		if (files && bundleFolder(files) !== null) {
			S.bundle = await openBundle(f.data);
			await dropSerial();
			restore();
			return next();
		}
		if (!files && /easydv-\\d|RadioFoundry/.test(latin(f.data))) {
			await loadOwnImage(f, redraw);
			return status.replaceChildren();
		}
		await vendorRestoreFile(f, status, restore);
	} catch (e) {
		status.replaceChildren(failureNotice(e, f));
	}
}

function customFirmwareOptions(redraw) {
'''),
    ('async function vendorRestoreFile(f, status) {\n', 'async function vendorRestoreFile(f, status, taken = null) {\n'),
    ('	S.bundle = backend().vendorRestore(S.radio, opened.best, fb());\n', '	S.bundle = backend().vendorRestore(S.radio, opened.best, fb());\n	taken?.();\n'),
]

EDITS = {
    "js/flasher/dom.js": DOM,
    # the dial over the whole width, the sectors folded away
    "js/flasher/c7000ui.js": [
        # the full backup of a radio in testing only before its first install
        ('const requireFullBackup = () => flash().experimental === true;',
         '// EasyDV: a radio in testing gets its full backup before the first install; one that runs EasyDV (or RadioFoundry)\n'
         '// already has it, and an update reads the codec slot only, as on the DM-32UV\n'
         'const requireFullBackup = () => flash().experimental === true && !session().rfoundry;'),
        ('	const box = panel(t("flash.c7.write.title"), h("div", { class: "c7-grid" },\n		h("div", {}, cableBanner(),',
         '	const box = panel(t("flash.c7.write.title"), h("div", { class: "c7-top" }, prog.el, top.el), h("div", {},\n		h("div", {}, cableBanner(),'),
        ('			prog.el, status, map.el),\n		top.el), h("details"', '			status)), h("details"'),
        ('	out.append(panel(t("flash.c7.restore.title"), h("div", { class: "c7-grid" },\n'
         '		h("div", {}, cableBanner(), h("p", {}, romEntry(C(), boardId()) !== null ? t("flash.c7.restore.lead_rom")\n'
         '			: vendor ? t("flash.c7.restore.lead_vendor", { file: vendor }) : t("flash.c7.restore.lead")), prog.el, status, map.el), top.el)));',
         '	out.append(panel(t("flash.c7.restore.title"), h("div", { class: "c7-top" }, prog.el, top.el),\n'
         '		h("div", {}, cableBanner(), h("p", {}, romEntry(C(), boardId()) !== null ? t("flash.c7.restore.lead_rom")\n'
         '			: vendor ? t("flash.c7.restore.lead_vendor", { file: vendor }) : t("flash.c7.restore.lead")), status)));'),
        ('	out.append(panel(t("flash.c7.check.title"), h("div", { class: "c7-grid" },',
         '	out.append(panel(t("flash.c7.check.title"), prog.el, h("div", { class: "c7-grid" },'),
        ('			checks, prog.el, stopRead, status), top.el)));', '			checks, stopRead, status), top.el)));'),
        ('		el: h("div", {}, h("div", { class: "c7-map", role: "img", "aria-label": t("flash.c7.write.map_label") }, cells),',
         '		el: h("details", { class: "small" }, h("summary", {}, t("flash.c7.write.map_label")), h("div", { class: "c7-map", "aria-hidden": "true" }, cells),'),
        # EasyDV: a DM-32UV that doesn't answer in update mode: without power, then into update mode again, then install
        ('export function restartView() {\n	return connectPanel(() => {}, { restart: true });\n}',
         'export function restartView() {\n	const el = connectPanel(() => {}, { restart: true });\n'
         '	if (S().radio?.id !== "dm32") return el;\n'
         '	return h("div", {}, el, h("div", { class: "notice info" }, h("p", {}, h("b", {}, t("flash.restart.stuck_h"))),\n'
         '		h("ol", {}, ["stuck_1", "stuck_2", "stuck_3"].map((k) => h("li", {}, t(`flash.restart.${k}`))))));\n}'),
    ],
    # only this site's catalog, never another project's image
    "js/flasher/releases.js": [(
        "	return local ? [root] : [root, SYNCED_RELEASE_ROOT];", "	return [root];	// EasyDV: this site's catalog only"), (
        '	const local = ["localhost", "127.0.0.1", "[::1]"].includes(globalThis.location?.hostname);\n', "")],
    # one image, in English
    "js/flasher/languages.js": [(
        '	return [installed, page, "en"].find((code) => Object.hasOwn(languages, code));',
        '	return "original";	// EasyDV: the image has one language')],
    "js/flasher/custommodes.js": [(
        "	const available = releases.filter((release) => release.board === board);\n",
        '	if (releases.length) return "full";	// EasyDV: one image, also for a radio that runs a custom build\n'
        "	const available = releases.filter((release) => release.board === board);\n")],
    "js/flasher/app.js": [
        ('	if (!missing && transferStep()) app.append(h("p", { class: "notice bad" }, h("strong", {}, t("flash.stay_on_page"))));\n', ''),
        # nothing is asked of RadioFoundry's build service
        ('	if (S.sim || v.preset !== "custom" || v.off === undefined || !p.git) return null;\n',
         '	if (FLASH_LOG === false) return null;	// EasyDV: no build service\n'
         '	if (S.sim || v.preset !== "custom" || v.off === undefined || !p.git) return null;\n'),
        ('function radioLanguagePicker(redraw) {\n', 'function radioLanguagePicker(redraw) {\n	if (firmwareReleases().length < 2) return null;	// EasyDV: one image\n'),
        ('function firmwarePresetPicker(redraw) {\n', 'function firmwarePresetPicker(redraw) {\n	if (firmwareReleases().length < 2) return null;	// EasyDV: one image\n'),
        # the codeplug editor isn't part of this site
        ('choice("help", "?"), h("a", { class: "choice", href: HOME + "codeplug/index.html#dm32-clone" },\n'
         '					h("strong", {}, t("flash.dm32.clone")), h("span", { class: "small muted" }, t("flash.dm32.clone_text"))), '
         'h("a", { class: "choice", href: `${HOME}codeplug/index.html#startup-image` },\n'
         '					h("strong", {}, t("flash.task.startup_image")), h("span", { class: "small muted" }, t("flash.task.startup_image.text"))))),',
         'choice("help", "?"))),'),
        # only the DM-32UV: no card and no links for the Radtel RT-950
        ('	const rt950 = S.task === "install" && !S.sim;\n	if (rt950) list.append(rt950Card());\n', ''),
        ('list, rt950 ? rt950SourceLinks() : null,', 'list,'),
        (RT950, ''),
        # every EasyDV image has the satellites: nothing to say about it
        ('\tif (hasSatelliteTle(release)) {\n'
         '\t\tparagraphs.push(h("p", {}, t(release.variant === SATELLITE_PRESET ? "flash.tle.lean" : "flash.tle.enabled")));\n'
         '\t} else if (release?.board === "dm32" && firmwareReleases().some(hasSatelliteTle)) {\n'
         '\t\tparagraphs.push(h("p", {}, t("flash.tle.disabled")));\n'
         '\t}\n', ''),
        # the practice links stay in the flasher tab
        ('	return [link("#sim", t("flash.sim.try")), ...(open ? [" · ", link(`#sim=${open.id}-openfw`, t("flash.sim.try_openfw"))] : []),\n'
         '		...(c7 ? [" · ", link(`#sim=${c7.id}-stock`, t("flash.sim.try_c7000", { name: c7.model })),\n'
         '			" · ", link(`#sim=${c7.id}`, t("flash.sim.try_c7000_rfoundry"))] : [])];',
         '	if (sideRadio() !== "dm32") return [];	// the simulation is the DM-32UV\'s\n'
         '	return [link(`#flasher&sim=${c7.id}-stock`, t("flash.sim.try_c7000", { name: c7.model })),\n'
         '		" · ", link(`#flasher&sim=${c7.id}`, t("flash.sim.try_c7000_rfoundry"))];'),
        # the command line kit isn't part of this site: say which browser works instead
        ('		: kitView(missing))) ||', '		: panel(t("flash.support.none")))) ||'),
        ('	if (support.length) support.push(notice(t("flash.kit.start"), "info"));\n', ''),
        ('	if (S.sim || !S.radio) return null;\n	if (S.radio.id === "dm36")', '	if (S.radio?.id !== "dm36" || S.sim) return null;\n	if (S.radio.id === "dm36")'),
        # the DM-36 (python3 tools/make_site.py dm36): its guide is EasyDV's
        # an EasyDV image without its manifest: only on its own radio, by the board name it carries
        ('		if (S.radio.flash.experimental && !manifest) throw new Error(experimentalText(S.radio, "own_image"));\n',
         '		if (!manifest && ["dm32", "dm36"].includes(S.radio.flash.board)) {\n'
         '			const text = latin(f.data), dm36 = text.includes("Baofeng DM-36"), dm32 = text.includes("DM-32UV");\n'
         '			if (S.radio.flash.board === "dm36" ? !dm36 || dm32 : dm36)\n'
         '				throw new Error(t("flash.err.other_radio_image", { radio: S.radio.name }));\n'
         '		} else if (S.radio.flash.experimental && !manifest) throw new Error(experimentalText(S.radio, "own_image"));\n'),
        ('h("a", { href: ROOT + "firmware/dm36/source/dm36.md" }, t("flash.dm36.guide"))',
         'h("a", { href: S.radio.flash.experimental_guide, target: "_blank", rel: "noopener" }, t("flash.dm36.guide"))'),
        ('location.hash = ""; location.reload();', 'location.hash = "flasher"; location.reload();'),
        *OWN_FILE,
        # EasyDV: the radio chosen in the sidebar (site/main.js) says which tasks there are; the DB25-D PRO gets RadioFoundry's
        # installer for the first install (its backup holds the factory calibration, and it sets up the codec)
        ('function startView() {\n',
         'globalThis.addEventListener?.("easydv-radio", () => { if (!S.task) render(); });\n'
         'const sideRadio = () => globalThis.easydvRadio?.() || "dm32";\n'
         'const sideRadioData = () => S.data.radios.find((r) => r.id === sideRadio()) || S.data.radios[0];\n'
         'const RF_DB25D = "https://radiofoundry.org/flash/index.html#radio=db25d";\n\n'
         'function startView() {\n	const db25d = sideRadio() === "db25d", dm36 = sideRadio() === "dm36";\n'),
        ('	const choice = (task, icon) => h("button", { class: "choice", type: "button", onclick: () => { S.task = task; S.step = 0; render(); } },\n'
         '		h("strong", {}, `${icon} ${t(`flash.task.${task}`)}`), h("span", { class: "small muted" }, t(`flash.task.${task}.text`)));',
         '	const own = db25d ? "db25d" : dm36 ? "dm36" : null;\n'
         '	const text = (task) => (own ? tOr(`flash.task.${task}.text_${own}`, t(`flash.task.${task}.text`)) : t(`flash.task.${task}.text`));\n'
         '	// a task that starts by asking for the radio takes the sidebar\'s\n'
         '	const go = (task) => { S.task = task; S.step = 0; if (STEPS[task]?.[0] === "radio") { selectRadio(sideRadioData()); if (stepsFor()[0] === "radio") S.step = 1; } render(); };\n'
         '	const choice = (task, icon) => h("button", { class: "choice", type: "button", onclick: () => go(task) },\n'
         '		h("strong", {}, `${icon} ${t(`flash.task.${task}`)}`), h("span", { class: "small muted" }, text(task)));\n'
         '	const rfInstall = h("a", { class: "choice", href: RF_DB25D, target: "_blank", rel: "noopener noreferrer" },\n'
         '		h("strong", {}, `⤓ ${t("flash.task.install")}`), h("span", { class: "small muted" }, t("flash.task.install.text_db25d")));'),
        ('choice("update", "⟳"), choice("install", "⤓"), choice("file", "▤"), choice("backup", "⎘"), choice("restore", "↺"), choice("restart", "⏻"),\n				choice("help", "?"))),',
         '...(db25d ? [choice("update", "⟳"), rfInstall, choice("file", "▤"), choice("restart", "⏻")]\n'
         '				: [choice("update", "⟳"), choice("install", "⤓"), choice("file", "▤"), choice("backup", "⎘"), choice("restore", "↺"), dm36 ? null : choice("restart", "⏻")]),\n'
         '				choice("help", "?"))),'),
    ],
}
# what is different here (flasher/i18n/de.json is EasyDV's own)
TEXTS = {
    "en": {
        "flash.task.install.text": "Put EasyDV on a DM-32UV that has its original firmware, step by step.",
        "flash.task.update.text": "Put EasyDV on a DM-32UV that already runs EasyDV or another RadioFoundry firmware. Its channels and calibration stay.",
        "flash.update.title": "Update to EasyDV",
        "flash.update.lead": "The page reads which radio this is and what it runs, then installs EasyDV.",
        "flash.start.privacy": "The firmware you select, your backups and your radio's data stay on your computer. This page uploads nothing and counts no visits.",
        "flash.fw.lead": "The flasher checks size and SHA-256 before writing.",
        "flash.fw.self_text": "You can also install your own build: pick the .bin without the codec and, if you have it, its manifest.",
        "flash.done.ready": "EasyDV is running and P25, DMR and NXDN voice are available."},
    "es": {
        "flash.task.install.text": "Instala EasyDV paso a paso en un DM-32UV con su firmware original.",
        "flash.task.update.text": "Instala EasyDV en un DM-32UV que ya tiene EasyDV u otro firmware RadioFoundry. Conserva los canales y la calibración.",
        "flash.update.title": "Actualizar a EasyDV",
        "flash.update.lead": "La página detecta la radio y su firmware, y después instala EasyDV.",
        "flash.start.privacy": "El firmware que eliges, tus copias y los datos de la radio se quedan en tu computadora. Esta página no sube nada ni cuenta visitas.",
        "flash.fw.lead": "El flasher comprueba el tamaño y el SHA-256 antes de escribir.",
        "flash.fw.self_text": "También puedes instalar tu propia compilación: elige el .bin sin códec y, si lo tienes, su manifiesto.",
        "flash.done.ready": "EasyDV está en marcha y hay voz en P25, DMR y NXDN."},
    "ru": {
        "flash.task.install.text": "Пошаговая установка EasyDV на DM-32UV с заводской прошивкой.",
        "flash.task.update.text": "Установка EasyDV на DM-32UV, где уже есть EasyDV или другая прошивка RadioFoundry. Каналы и калибровка сохраняются.",
        "flash.update.title": "Обновление до EasyDV",
        "flash.update.lead": "Страница определит рацию и её прошивку, затем установит EasyDV.",
        "flash.start.privacy": "Прошивка, резервные копии и данные рации остаются на вашем компьютере. Страница ничего не отправляет и не считает посещения.",
        "flash.fw.lead": "Перед записью проверяются размер и SHA-256.",
        "flash.fw.self_text": "Можно установить и свою сборку: выберите .bin без кодека и, если есть, её манифест.",
        "flash.done.ready": "EasyDV работает, голос в P25, DMR и NXDN доступен."},
    "ja": {
        "flash.task.install.text": "純正ファームウェアの DM-32UV に EasyDV を手順に沿って書き込みます。",
        "flash.task.update.text": "EasyDV またはほかの RadioFoundry 系ファームウェアの DM-32UV に EasyDV を書き込みます。チャンネルと校正データは残ります。",
        "flash.update.title": "EasyDV に更新",
        "flash.update.lead": "無線機と現在のファームウェアを読み取り、EasyDV を書き込みます。",
        "flash.start.privacy": "選んだファームウェア、バックアップ、無線機のデータはお使いのコンピューターに残ります。このページは何も送信せず、訪問数も数えません。",
        "flash.fw.lead": "書き込み前にサイズと SHA-256 を確認します。",
        "flash.fw.self_text": "自分でビルドしたものも書き込めます。コーデックなしの .bin と、あればマニフェストを選んでください。",
        "flash.done.ready": "EasyDV が動作中で、P25、DMR、NXDN の音声が使えます。"},
    "ko": {
        "flash.task.install.text": "원래 펌웨어의 DM-32UV에 EasyDV를 단계별로 설치합니다.",
        "flash.task.update.text": "이미 EasyDV나 다른 RadioFoundry 펌웨어를 쓰는 DM-32UV에 EasyDV를 설치합니다. 채널과 보정 데이터는 유지됩니다.",
        "flash.update.title": "EasyDV로 업데이트",
        "flash.update.lead": "무전기와 현재 펌웨어를 확인한 다음 EasyDV를 설치합니다.",
        "flash.start.privacy": "선택한 펌웨어, 백업, 무전기 데이터는 사용자의 컴퓨터에 남습니다. 이 페이지는 아무것도 업로드하지 않고 방문 수도 세지 않습니다.",
        "flash.fw.lead": "쓰기 전에 크기와 SHA-256을 확인합니다.",
        "flash.fw.self_text": "직접 빌드한 펌웨어도 설치할 수 있습니다. 코덱이 없는 .bin과, 있다면 매니페스트를 선택하십시오.",
        "flash.done.ready": "EasyDV가 실행 중이며 P25, DMR, NXDN 음성을 사용할 수 있습니다."},
}
PROGRESS = {"en": "Progress", "es": "Progreso", "ru": "Ход работы", "ja": "進行状況", "ko": "진행률"}
# strings of tools and radios that are not here
DROP = ("editor.", "feature.", "state.", "flash.md9600", "flash.dm1701", "flash.uv390", "flash.rt950",
        "flash.rt10", "flash.dm1801pro", "flash.md380", "flash.extended",
        "flash.phase2", "flash.tle", "flash.module")


def imports(js, start):
    seen, todo = set(), [start]
    while todo:
        p = todo.pop()
        if p in seen:
            continue
        seen.add(p)
        text = (js / p).read_text()
        for m in re.finditer(r'(?:from|import)\s*\(?\s*"(\.[^"?]+)(?:\?[^"]*)?"', text):
            todo.append(os.path.normpath(os.path.join(os.path.dirname(p), m.group(1))))
    return sorted(seen)


def scoped(css):
    """The flasher's stylesheet for the flasher only: @scope keeps it off the rest of the page."""
    css = re.sub(r"/\*.*?\*/", "", css, flags=re.S)
    css = re.sub(r"(^|\n)(html|body|main|:root)\s*\{[^}]*\}", "\n", css)
    frames = re.findall(r"@keyframes [\w-]+ \{(?:[^{}]*\{[^{}]*\})*[^{}]*\}", css)
    css = re.sub(r"@keyframes [\w-]+ \{(?:[^{}]*\{[^{}]*\})*[^{}]*\}", "", css)
    return "\n".join(frames) + "\n@scope (.fl, dialog.confirm) {\n" + re.sub(r"\n\s*\n+", "\n", css).strip() + "\n}\n"


def flasher(src):
    head = subprocess.run(["git", "-C", src, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout
    if not head.startswith(FLASHER_PIN):
        sys.exit(f"{src} is at {head[:7]}, not at {FLASHER_PIN}")
    js = src / "static"
    for d in ("js", "data", "static", "css"):
        shutil.rmtree(OUT / d, ignore_errors=True)
    for p in imports(js, "js/flasher/app.js"):
        text = (js / p).read_text()
        for old, new in EDITS.get(p, []):
            if text.count(old) != 1:
                sys.exit(f"{p}: an edit does not fit: {old[:60]!r}")
            text = text.replace(old, new)
        text = re.sub(r'\?v=([0-9a-f]{10})"', rf'?v=\1-{EDITION}"', text)
        (OUT / p).parent.mkdir(parents=True, exist_ok=True)
        (OUT / p).write_text(text)
    (OUT / "css").mkdir(parents=True)
    css = (js / "css/site.css").read_text() + "\n" + (js / "css/station.css").read_text()
    (OUT / "css/flasher.css").write_text("/* SPDX-License-Identifier: MIT */\n/* Copyright (c) 2026 The RadioFoundry Authors; "
                                         "changes lyra XE1POC. Scoped by tools/make_site.py */\n" + scoped(css))
    shutil.copy(src / "LICENSE", OUT / "LICENSE")

    data = OUT / "data"
    data.mkdir()
    get = lambda n: json.loads((src / "data" / n).read_text())
    put = lambda n, d: (data / n).write_text(json.dumps(d, ensure_ascii=False, separators=(",", ":")) + "\n")
    radios = [r for r in get("radios.json")["radios"] if r["id"] in BOARDS]
    for r in radios:
        # EasyDV puts the DB25-D PRO on through an update: no install from its stock firmware here (RadioFoundry's
        # installer does that one), so it is no experiment on this site
        r["flash"].pop("experimental", None)
        r["flash"].pop("experiment", None)
    put("radios.json", {"radios": radios, "planned": []})
    for radio in radios:
        g = radio["gallery"]
        for pic in [radio.get("frame_image"), radio.get("image")] + [f"static/img/screens/{g}/{n}.png" for n in ("boot", "stub_entry")]:
            if pic and (src / pic).exists():
                (OUT / pic).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(src / pic, OUT / pic)
        # what the radio's screen shows on the flasher's picture of it
        (OUT / f"static/img/screens/{g}").mkdir(parents=True, exist_ok=True)
        for own, pic in (("flasher-boot", "boot"), ("flasher-loader", "stub_entry")):
            shutil.copy(ROOT / f"docs/images/{own}{SCREEN_SUFFIX[radio['id']]}.png", OUT / f"static/img/screens/{g}/{pic}.png")
    fb = get("flash-boards.json")
    maps = lambda m: {k: v for k, v in m.items() if v.get("board") in BOARDS}
    fb["boards"] = {b: fb["boards"][b] for b in BOARDS}
    fb["profiles"] = {k: v for k, v in fb["profiles"].items() if v.get("board") in BOARDS}
    fb["codec_maps"] = maps(fb["codec_maps"])
    c7 = fb["c7000"]
    c7["boards"] = {b: c7["boards"][b] for b in BOARDS}
    c7["profiles"] = [p for p in c7["profiles"] if p.get("board") in BOARDS]
    c7["codec_maps"] = maps(c7["codec_maps"])
    fb["f4stub"]["boards"] = {}
    put("flash-boards.json", fb)
    # the DM-36's part comes from RadioFoundry's own tree: python3 tools/make_site.py dm36 RFDIR
    if not (data / "flash-dm36.json").exists():
        put("flash-dm36.json", {"boards": {}, "c7000": {"boards": {}, "profiles": [], "codec_maps": {}}})
    for n in ("c7000-stub.json", "features.json", "variants.json"):
        put(n, get(n))
    put("firmware-languages.json", {})
    put("extended-radio.json", {})
    site = get("site.json")
    site.update(repo=REPO, community=REPO + "/issues", branch="main", reports={"sentry_dsn": ""}, beta="", release="")
    site.pop("tool", None)
    put("site.json", site)

    (OUT / "i18n").mkdir(exist_ok=True)
    for code in LANGS:
        page = (src / ("flash" if code == "es" else f"{code}/flash") / "index.html").read_text()
        text = json.loads(re.search(r'id="i18n">(.*?)</script>', page, re.S).group(1))
        for k in TEXTS[code]:
            if k not in text:
                sys.exit(f"{code}: no text {k}")
        text.update(TEXTS[code])
        text.update(json.loads((ROOT / "tools/flasher_texts.json").read_text())[code])  # the card "Firmware from a file"
        text["flash.progress.label"] = PROGRESS[code]
        (OUT / "i18n" / f"{code}.json").write_text(json.dumps(
            {k: v for k, v in text.items() if not k.startswith(DROP)}, ensure_ascii=False, indent=0) + "\n")


def dm36(rf):
    """The Baofeng DM-36 in the web flasher, from a clone of RadioFoundry (rf) at or after its DM-36 bring-up (#607): the
    board's flash data (flash-dm36.json: its program flash, codec slot, stub profile and protected areas, and the codec
    maps of its NRFB.01.015 / .020 / .026 firmware), its radios.json entry after the DM-32UV, and its drawings. The
    switches are EasyDV's DM-36 tree's (.work/dm36, tools/build_dm36.sh prepare). Supported since 0.14.2; the flasher
    still asks for a full backup before the first install (flash.experimental, which keeps the backup only)."""
    sys.path.insert(0, str(rf / "site"))
    from rfoundrysite import repo, device
    fb = repo.flash_boards()
    c7 = fb["c7000"]
    put = lambda n, d: (OUT / "data" / n).write_text(json.dumps(d, ensure_ascii=False, separators=(",", ":")) + "\n")
    put("flash-dm36.json", {"boards": {"dm36": fb["boards"]["dm36"]}, "c7000": {
        "boards": {"dm36": c7["boards"]["dm36"]}, "profiles": [p for p in c7["profiles"] if p.get("board") == "dm36"],
        "codec_maps": {k: v for k, v in c7["codec_maps"].items() if v.get("board") == "dm36"}}})
    reg = json.loads(subprocess.run([sys.executable, str(rf / "tools/boards.py"), "json", "--for", "site"], cwd=rf,
                                    capture_output=True, text=True, check=True).stdout)
    b = next(x for x in reg["boards"] if x["id"] == "dm36")
    tree = ROOT / ".work/dm36"
    query = lambda *a: subprocess.run(["make", "-s", "--no-print-directory", "-C", str(tree), "BOARD=dm36", *a],
                                      capture_output=True, text=True, check=True).stdout
    variants = [v["id"] for v in json.loads((OUT / "data/variants.json").read_text())["variants"]]
    config = {v: sorted(k for k, x in (l.split("=", 1) for l in query(*([] if v == "full" else [f"VARIANT={v}"]),
                                                                       "print-config").split()) if x == "y") for v in variants}
    img = device.render(b, b["name"])
    (OUT / "static/img/radios/dm36-frame.svg").write_text(img["frame"])
    shutil.copy(rf / "site/static/img/radios/src/dm36.svg", OUT / "static/img/radios/dm36.svg")
    flash = dict(b["flash"])
    flash.pop("bl2", None)
    # never the factory updater on this radio (hardware-dm36.md 3): the boot ROM, or the stub from a running EasyDV
    flash.update(update_mode=None, bootloader=[], bootloader_hold=[], first_stage=None, experimental=True,
                 experiment="dm36", experimental_guide=REPO + "/blob/main/docs/DM36.md")
    radio = {
        "id": "dm36", "name": b["name"], "maker": b["maker"], "model": b["model"], "also": b["also"], "kind": b["kind"],
        "order": 2, "status": "supported", "bands": b["bands"], "power": b["power"], "gallery": b["gallery"], "cpu": b["cpu"],
        "display": b["display"], "docs": b["docs"], "flash": flash, "backup": dict(b["backup"], stock="full", rfoundry="full"),
        "unsupported": list(b["unsupported"]), "unsupported_reasons": b["unsupported"],
        "not_written": list(b["not_written"]), "not_written_reasons": b["not_written"],
        "default_off": b["default_off"], "required": query("print-required").split(), "config": config, "screens": [],
        "codeplug": b["codeplug"], "volts": b["volts"], "clock": b["clock"], "variants": [],
        "variant_pattern": b["variant_pattern"], "variant_check": b["variant_check"],
        "support": "EasyDV on the DM-36.",
        "image": "static/img/radios/dm36.svg", "frame_image": "static/img/radios/dm36-frame.svg",
        "frame_geometry": img["geometry"]}
    radios = json.loads((OUT / "data/radios.json").read_text())
    radios["radios"] = [r for r in radios["radios"] if r["id"] != "dm36"]
    radios["radios"].insert(1, radio)
    put("radios.json", radios)
    print("flasher/data/flash-dm36.json, radios.json: the DM-36 with", len(config["full"]), "switches")


# Each radio's image (one VERSION for all of them since 0.14.0; named easydv-<radio>-<version> since 0.14.1): its version file, build script, source tree, file name and board in RadioFoundry's tools
IMAGES = (
    ("dm32", "VERSION", "tools/build.sh", ".work/base/build/current", "easydv-dm32uv-{v}", "dist/easydv-dm32uv-{v}.bin"),
    ("dm36", "VERSION", "tools/build_dm36.sh", ".work/dm36", "easydv-dm36-{v}", "dist/easydv-dm36-{v}.bin"),
    ("db25d", "VERSION", "tools/build_db25d.sh", ".work/db25d", "easydv-db25d-{v}", "dist/easydv-db25d-{v}.bin"),
)


def image_entry(board, version_file, script, tree, name, dist):
    version = (ROOT / version_file).read_text().strip()
    tree = ROOT / tree
    name = name.format(v=version)
    image = (ROOT / dist.format(v=version)).read_bytes()
    git = f"easydv-{version}"       # what the radio reports (GITVERSION in the build script)
    if git.encode() not in image:
        sys.exit(f"{dist.format(v=version)} holds another version: run {script}")
    options = re.findall(r"CONFIG_\w+=[yn]", (ROOT / script).read_text())
    config = subprocess.run(["make", "-s", "-C", str(tree), f"BOARD={board}", "RFOUNDRY_PRESET=custom", *options, "print-config"],
                            capture_output=True, text=True, check=True).stdout
    switches = re.findall(r"^(\w+)=([yn])$", config, re.M)
    if not switches:
        sys.exit("no switches in make print-config:\n" + config[:400])
    code = (f"import sys, json; sys.path.insert(0, {str(tree / 'tools/rfoundry')!r}); from rfoundry import boards, manifest as mf; "
            "a = json.load(sys.stdin); image = open(a['file'], 'rb').read(); "
            "m = mf.generate(boards.BOARDS[a['board']], image, a['version'], a['git'], a['on'], a['cc'], file_name=a['name']); "
            "mf.verify({**m}, image, a['board']); print(json.dumps(m))")
    compiler = subprocess.run([os.environ.get("CROSS", str(ROOT / ".work/base/toolchain/bin/csky-elf-")) + "gcc", "--version"],
                              capture_output=True, text=True).stdout.splitlines()[0]
    on = ",".join(n for n, v in switches if v == "y")
    # each tree's own tools in a process of its own: the two trees' rfoundry packages differ
    man = json.loads(subprocess.run([sys.executable, "-c", code], input=json.dumps(dict(
        file=str(ROOT / dist.format(v=version)), board=board, version=version, git=git, on=on, cc=compiler, name=name + ".bin")),
        capture_output=True, text=True, check=True).stdout)
    man.update(git=git, variant="full", off=",".join(n for n, v in switches if v == "n"),
               git_time=int(subprocess.run(["git", "-C", str(ROOT), "log", "-1", "--format=%ct", "--", version_file],
                                           capture_output=True, text=True, check=True).stdout))
    fw = ROOT / "firmware"
    (fw / f"{name}.bin").write_bytes(image)
    (fw / f"{name}.json").write_text(json.dumps(man, indent=2) + "\n")
    print(f"firmware/{name}.bin, {len(image)} bytes, {len(on.split(','))} switches on")
    return name, {"board": board, "variant": "full", "version": version, "name": f"EasyDV {version}", "git": git,
                  "git_time": man["git_time"], "features": man["features"], "off": man["off"],
                  "image": f"../firmware/{name}.bin", "manifest": f"../firmware/{name}.json", "size": len(image),
                  "sha256": man["image"]["sha256"]}


def release(only=None):
    """The images of every radio, or of one board: the others' stay as they are in the catalog"""
    fw = ROOT / "firmware"
    fw.mkdir(exist_ok=True)
    catalog = OUT / "data/releases.json"
    have = {e["board"]: e for e in json.loads(catalog.read_text())["releases"]} if only else {}
    names, entries = [], []
    for img in IMAGES:
        if only and img[0] != only:
            entry = have[img[0]]
            name = Path(entry["image"]).stem
        else:
            name, entry = image_entry(*img)
        names.append(name)
        entries.append(entry)
    for old in fw.glob("easydv-*"):
        if old.stem not in names:
            old.unlink()
    (fw / "SHA256SUMS").write_text("".join(f"{hashlib.sha256((fw / n).read_bytes()).hexdigest()}  {n}\n"
                                           for name in names for n in (f"{name}.bin", f"{name}.json")))
    (OUT / "data/releases.json").write_text(json.dumps({"releases": entries}, separators=(",", ":")) + "\n")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "flasher":
        flasher(Path(sys.argv[2]).resolve())
    elif len(sys.argv) == 3 and sys.argv[1] == "dm36":
        dm36(Path(sys.argv[2]).resolve())
    elif sys.argv[1:2] == ["release"] and len(sys.argv) <= 3 and all(a in [i[0] for i in IMAGES] for a in sys.argv[2:]):
        release(*sys.argv[2:])
    else:
        sys.exit(__doc__)
    subprocess.run([sys.executable, str(ROOT / "tools/make_sw.py")], check=True)	# the offline copy follows the site
