// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The screen to a computer, row by row as it changes (dl_mirror.h)
#include "debuglink/dl_mirror.h"
#include "debuglink/dl_frame.h"
#include "cps/cps_lz4.h"
#include "ui/gfx.h"

#if defined(CONFIG_SCREEN_MIRROR) && CONFIG_SCREEN_MIRROR

#define ROWS_MAX	80	// one encode stays well under a millisecond's worth of rows
#define GAP_MAX		2	// unchanged rows sent along rather than in a reply of their own

static void put16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

size_t dl_mirror_reply(uint8_t flags, uint8_t *out, size_t cap)
{
	int width, height;
	uint32_t before, after;
	uint32_t stride = gfx_mirror_size(&width, &height);

	if (stride == 0u || cap < DL_MIRROR_HDR + stride + stride / 255u + 16u) {
		out[0] = DL_ST_UNAVAILABLE;
		return 1;
	}
	if (flags & 1u) {
		gfx_mirror_mark(0, height, true);
	}
	out[0] = DL_ST_OK;
	put16(out + 1, (uint32_t)width);
	put16(out + 3, (uint32_t)height);
	out[5] = out[6] = 0;
	put16(out + 7, 0);
	put16(out + 9, 0);
	for (int i = 0; i < 16; i++) {
		put16(out + 11 + 2 * i, gfx_palette((uint8_t)i));
	}
	int first = gfx_mirror_next(0);
	if (!gfx_frame_idle(&before)) {
		out[5] = 2;
		return DL_MIRROR_HDR;
	}
	if (first < 0) {
		return DL_MIRROR_HDR;
	}
	int n = 1;
	while (n < ROWS_MAX) {
		int next = gfx_mirror_next(first + n);
		if (next < 0 || next > first + n + GAP_MAX || next - first >= ROWS_MAX) {
			break;
		}
		n = next - first + 1;
	}
	// Taken before they are read: a row the UI changes meanwhile is marked again
	const uint8_t *fb = (const uint8_t *)gfx_framebuffer() + (uint32_t)first * stride;
	uint32_t room = (uint32_t)cap - DL_MIRROR_HDR, size;
	for (;;) {
		gfx_mirror_mark(first, first + n, false);
		size = cps_lz4_encode(fb, (uint32_t)n * stride, out + DL_MIRROR_HDR, 0, room);
		if (size <= room) {
			break;
		}
		gfx_mirror_mark(first, first + n, true);
		n = n > 1 ? n / 2 : 1;
	}
	if (!gfx_frame_idle(&after) || after != before) {	// drawn over while it was read: again, later
		gfx_mirror_mark(first, first + n, true);
		out[5] = 2;
		return DL_MIRROR_HDR;
	}
	out[5] = gfx_mirror_next(0) >= 0 ? 1 : 0;
	put16(out + 7, (uint32_t)first);
	put16(out + 9, (uint32_t)n);
	return DL_MIRROR_HDR + size;
}

#endif
