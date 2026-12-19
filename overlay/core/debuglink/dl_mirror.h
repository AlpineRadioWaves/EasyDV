// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The screen to a computer, row by row as it changes (CONFIG_SCREEN_MIRROR): a SCREENSHOT request of two bytes,
// 4 and flags (bit 0: every row again). Unlike a screenshot it never holds the UI's drawing. Reply after the status:
// width u16, height u16, flags u8 (bit 0: more rows wait, bit 1: a frame is being drawn, ask again), 0 u8,
// first row u16, rows u16, the palette (16 RGB565; of no use with bit 1) of these rows, then the rows at 4 bpp as one LZ4 block
#ifndef EASYDV_DL_MIRROR_H
#define EASYDV_DL_MIRROR_H
#include <stdint.h>
#include <stddef.h>

#define DL_MIRROR	4u
#define DL_MIRROR_HDR	43u

size_t dl_mirror_reply(uint8_t flags, uint8_t *out, size_t cap);

#endif
