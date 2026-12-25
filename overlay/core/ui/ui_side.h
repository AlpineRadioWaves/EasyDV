// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The side menu Home (CONFIG_SIDE_MENU): every mode, the channels, the zones and the setup in a menu on the left that
// the two side keys walk, and beside it the fields of the mode, typed straight in. No codeplug is needed.
#ifndef UI_SIDE_H
#define UI_SIDE_H

#include "ui/gfx.h"
#include <stdbool.h>
#include <stdint.h>
#include "hal_input.h"
#include "radio/radio.h"
#include "ui/ui_svc.h"

#if CONFIG_SIDE_MENU
// What the radio forgets when it is switched off, kept in the codeplug's settings area. Little endian, packed by hand
#define SIDE_MODES	7
#define SIDE_KV_KEY	0x7E01u		// VFO A; VFO B the next
#define SIDE_KV_VERSION	1u
#define SIDE_KV_OLD	(2u + SIDE_MODES * 8u + 12u + 12u + 10u + 24u)	// up to 0.5: without the channel
#define SIDE_KV_LEN	(SIDE_KV_OLD + 7u)

// The broadcast stations and whether the meter shows: the version, how many, flags (1: the meter), 0, then for each the
// frequency in 10 kHz and 8 characters of its name, sorted by frequency
#define SIDE_FM_KEY	0x7E03u
#define SIDE_FM_MAX	20
#define SIDE_FM_ROW	10u
#define SIDE_FM_LEN	(4u + SIDE_FM_MAX * SIDE_FM_ROW)
// The air band's stations, the same way: the channel in 5 kHz as it is called (118.705 is 23741) and 10 characters
#define SIDE_AIR_KEY	0x7E04u
#define SIDE_AIR_ROW	12u
#define SIDE_AIR_LEN	(4u + SIDE_FM_MAX * SIDE_AIR_ROW)
// Each mode's microphone gain: the version, then the steps in the side menu's order
#define SIDE_LEVEL_KEY	0x7E05u
#define SIDE_LEVEL_LEN	(1u + SIDE_MODES)
// In byte 2 of the broadcast ones, beside the S meter (bit 0): no hints on the start screen (SET > START HINTS OFF)
#define SIDE_FM_NO_HINTS	2u
#define SIDE_FM_METER		1u
#define SIDE_FM_FALL		4u	// the waterfall in place of the needle
#define SIDE_FM_MDC		16u	// SET > MDC ID is ON
#define SIDE_FM_AUT_ASK		32u	// SET > AUTO MODE is ASK: AUT asks before it goes to the mode it hears
#define SIDE_FM_AUT_HANG	192u	// ... and its mode hang time, bits 7:6: 0 30 s, 1 60 s, 2 STAY, 3 10 s

// The CUSTOM theme's colors, from the codeplug editor: the version (1), then the eight colors of side_colors_t in its
// order, RGB565 little endian. Without it the theme is white on black, as the one it took the place of
#define SIDE_THEME_KEY	0x7E07u
#define SIDE_THEME_LEN	(1u + 8u * 2u)

// The look's colors (Settings > Display > Theme): bg is also the text on the accent, on the hint row and on the pill
typedef struct {
	color_t bg, text, panel, gray, accent, soft, red, green;
} side_colors_t;
extern const side_colors_t *side_colors;
void ui_side_theme(uint8_t theme);	// UI_THEME_DARK orange, UI_THEME_HIGH_CONTRAST CUSTOM (SIDE_THEME_KEY), UI_THEME_LIGHT black on white

#define SIDE_ORANGE	RGB565(0xFF, 0x9A, 0x1F)
#define SIDE_AMBER	RGB565(0x40, 0x28, 0x00)
#define SIDE_PANEL	RGB565(0x20, 0x20, 0x20)
#define SIDE_WHITE	RGB565(0xF8, 0xF4, 0xF0)
#define SIDE_GRAY	RGB565(0xB0, 0xB0, 0xB0)

void ui_side_init(void);
bool ui_side_look(const radio_view_t *v);	// this panel has the look (dual watch too)
bool ui_side_on(const radio_view_t *v);		// false where the classic Home has to show (dual watch, small panels)
bool ui_side_meter(void);			// the needle follows every level the radio core has
bool ui_side_editing(void);			// P1 / P2 are arrows now, whatever they are set to
void ui_side_tick(const radio_view_t *v, uint32_t now_ms);
void ui_side_tune(uint32_t hz);			// EasyDV: the bandscope's OK: this frequency, in the mode in use (VFO)
void ui_side_draw(const radio_view_t *v);
bool ui_side_key(const radio_view_t *v, const input_event_t *ev);
void ui_side_quick_move(uint8_t *focus, int dx, int dy);	// quick settings: the arrows on its tiles
void ui_side_quick_draw(const radio_view_t *v);
bool ui_side_talk_page(void);
bool ui_side_reverse(const radio_view_t *v);	// holding # in FM. false: not this key's page
void ui_side_vfo_toggle(const radio_view_t *v);
#if CONFIG_DUAL_WATCH
// A and B, each on its VFO or on a channel. r: where each one is, ch: the channel it was on last, if ok. The one in use
uint8_t ui_side_bands(ui_dual_ref_t r[2], ui_dual_ref_t ch[2], bool ok[2]);
void ui_side_bands_set(const ui_dual_ref_t r[2], uint8_t sel);	// dual watch moved them
bool ui_side_dual_key(const radio_view_t *v, const input_event_t *ev);
#endif
// the look, for the screens ui_screens.c draws: the strip (mode: a word instead of the channel), capitals
void ui_side_strip(const radio_view_t *v, radio_state_t st, const char *mode, int h);
void ui_side_upper(char *s);
void ui_side_splash(const char *board_name, const char *version, const char *line1, const char *line2);
// The start screen at power on. ui_side_boot_hints before it is drawn: true if it gets the hints (SET > START HINTS).
// ui_side_boot_drawn: it was drawn with them (not the owner's own picture); then ui_side_boot_bar while it shows (left
// of total ms) and ui_side_boot_end when it goes
bool ui_side_boot_hints(void);
bool ui_side_start_hints(void);			// ALL SETTINGS > Display > Start hints
void ui_side_start_hints_set(bool on);
bool ui_side_boot_drawn(void);
void ui_side_boot_bar(uint32_t left, uint32_t total);
void ui_side_boot_end(void);
void ui_side_menu_step(int dir);		// SK1 (-1) and SK2 (+1)
void ui_side_tx_mic(const radio_view_t *v, int dir);	// P1 (-1) and P2 (+1) while PTT transmits

// --- ui_svc_storage.c ---
#define SIDE_ZONE_NEW	0xFFFFu
// Save what the VFO is set to. number 0: a new channel, put in zone (SIDE_ZONE_NEW: a zone made for it); else that
// channel is overwritten and zone is not used. tg: the group PTT calls (0 none), stored as a contact when it isn't
// one. false: another write is still going on. The end: ui_svc_side_saved, or UI_EV_SAVE_FAILED
bool ui_svc_side_save(const channel_t *ch, uint16_t number, uint16_t zone, uint32_t tg);
// The channel the last save wrote, once (0 none), and the zone a new one went to, else SIDE_ZONE_NEW
uint16_t ui_svc_side_saved(uint16_t *zone);
bool ui_svc_side_store(const uint8_t *rec, uint16_t len);	// two records of SIDE_KV_LEN
bool ui_svc_side_fm_store(const uint8_t *rec);		// SIDE_FM_LEN. false: another write is going on
bool ui_svc_side_air_store(const uint8_t *rec);		// SIDE_AIR_LEN, the same way
bool ui_svc_side_level_store(const uint8_t *rec);	// SIDE_LEVEL_LEN
bool ui_svc_side_station_store(const uint8_t *rec);	// SIDE_STATION_LEN (ui_side_station.h)
#endif
#endif
