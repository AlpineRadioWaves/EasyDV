// EasyDV site, codeplug editor: the radio's codeplug over the programming cable
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW
import { CpsSerial } from "../flasher/js/codeplug/transport.js";

export async function identify(stream, radios) {
	const link = new CpsSerial(stream, { cable: true });
	await link.identify(radios);
	if (link.probe.version?.programming_locked === "1") throw new Error("programming_locked");
	if ((await link.storage())?.region === "foreign") throw new Error("foreign");
	return link;
}

// The channels, zones, contacts and settings; the DMR ID database stays where it is
export const readImage = (link, o) => link.read({ iddb: false, ...o });

// What differs from have, checked by reading back; then the radio takes the new codeplug. Gives the number of blocks
export async function writeImage(link, want, have, progress = () => {}) {
	const { plan } = await link.write(want, have, { iddb: false, progress: (a, b) => progress("write", a, b) });
	if (!plan.length) return 0;
	await link.verify(want, plan, { progress: (a, b) => progress("verify", a, b) });
	await link.finish();
	return plan.length;
}
