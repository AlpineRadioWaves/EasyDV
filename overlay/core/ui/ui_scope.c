// SPDX-License-Identifier: MIT
// Copyright (c) 2026 OE4JHW (EasyDV)
// EasyDV: the bandscope (TOOLS > BANDSCOPE). The radio core sweeps RADIO_SCOPE_BINS steps around the frequency in use
// and reads the level of each (MC_SCOPE, radio_sm.c monitor_scope_tick); this screen shows the last sweep as bars and
// the sweeps before it as a waterfall, the newest row at the top. The knob, or Up / Down, moves the cursor (at an
// edge the range moves along), 1 / 3 make the steps narrower / wider, OK goes to the cursor's frequency, in the mode
// in use (the VFO), and Back leaves the radio as it was. The receiver only sweeps here: the speaker stays off.
#include "config.h"
#include "ui_nav.h"
#if UI_SCOPE
#include "fmt.h"
#include "gfx.h"
#include "board.h"
#include "ui_side.h"

#define BINS		RADIO_SCOPE_BINS
#define FALL_ROWS	48u	// the sweeps kept for the waterfall
#define LEVELS		10u
#define FLOOR_DBM	(-125)	// level 0 and the bars' foot
#define TOP_DBM		(-55)	// the strongest level and the bars' head

static const uint32_t steps[] = { 12500, 25000, 50000, 100000 };
static uint8_t step_i = 1;	// 25 kHz: 1.6 MHz across
static uint32_t lo_hz;		// the sweep's first step
static uint8_t cursor;		// the bin the cursor is on
static uint8_t fall[FALL_ROWS][BINS];	// levels 0..9, fall[fall_top] the newest
static uint8_t fall_top, fall_n;
static uint16_t seen_sweep;
static bool running;

static uint32_t step_hz(void) { return steps[step_i]; }
static uint32_t bin_hz(uint8_t i) { return lo_hz + i * step_hz(); }

static uint8_t level(int8_t dbm)
{
	if (dbm == -128 || dbm <= FLOOR_DBM)
		return 0;
	int l = (dbm - FLOOR_DBM) * (int)LEVELS / (TOP_DBM - FLOOR_DBM);
	return (uint8_t)(l >= (int)LEVELS ? (int)LEVELS - 1 : l);
}

static void start(uint32_t centre)
{
	uint32_t s = step_hz();
	centre = (centre + s / 2u) / s * s;
	lo_hz = centre > (BINS / 2u) * s ? centre - (BINS / 2u) * s : s;
	radio_req_monitor_scan(RADIO_MONITOR_STOP);
	running = radio_req_monitor_scan_start(lo_hz, lo_hz + (BINS - 1u) * s, s, -150, MC_SCOPE);
	fall_n = 0;
	seen_sweep = 0;
	ui_dirty();
}

static void scope_enter(void)
{
	cursor = BINS / 2u;
	start(ui_view()->ch.rx_hz);
}

static void scope_leave(void)
{
	radio_req_monitor_scan(RADIO_MONITOR_STOP);
	running = false;
}

static void take_sweep(const radio_monitor_view_t *m)
{
	if (m->scope_sweep == seen_sweep)
		return;
	seen_sweep = m->scope_sweep;
	fall_top = (uint8_t)((fall_top + FALL_ROWS - 1u) % FALL_ROWS);
	for (unsigned i = 0; i < BINS; i++)
		fall[fall_top][i] = level(m->scope[i]);
	if (fall_n < FALL_ROWS)
		fall_n++;
}

static void sb_mhz(sbuf_t *b, uint32_t hz)
{
	sb_u32(b, hz / 1000000u, 1);
	sb_chr(b, '.');
	sb_u32(b, hz / 1000u % 1000u, 3);
}

static void scope_draw(void)
{
	const radio_view_t *v = ui_view();
	const radio_monitor_view_t *m = &v->monitor_scan;
	const font_t *font = ui_layout.small, *tiny = ui_layout.tiny;
	// the waterfall's colors, weak to strong, the same in every theme (as the audio waterfall's)
	static const color_t pal[LEVELS] = {
		RGB565(0, 0, 0), RGB565(0, 0, 0x70), RGB565(0x10, 0x30, 0xD0), RGB565(0, 0x90, 0xFF), RGB565(0, 0xE0, 0xD0),
		RGB565(0x40, 0xD8, 0x60), RGB565(0xC8, 0xF0, 0), RGB565(0xFF, 0xD0, 0), RGB565(0xFF, 0x70, 0),
		RGB565(0xFF, 0x30, 0x30)
	};
	char text[28];
	sbuf_t b;
	if (running && m->state != MC_OFF)
		take_sweep(m);
	gfx_clear(ui_col.bg);
	sb_init(&b, text, sizeof text);
	sb_mhz(&b, (uint32_t)BINS * step_hz());
	sb_str(&b, " MHz");
	int y = ui_draw_top(v, &ui_st, TR(EASY_SCOPE, "Bandscope"), text) + 2;
	int w = gfx_width();

	// the cursor's frequency and its level
	sb_init(&b, text, sizeof text);
	sb_freq(&b, bin_hz(cursor));
	gfx_text(font, 0, y, text, ui_col.fg);
	sb_init(&b, text, sizeof text);
	int8_t here = m->scope[cursor];
	if (running && m->state != MC_OFF && here != -128) {
		sb_i32(&b, here);
		sb_str(&b, " dBm");
	} else {
		sb_str(&b, "-- dBm");
	}
	gfx_text(font, w - gfx_text_width(font, text), y, text, ui_col.fg);
	y += font->h + 3;

	int bottom = ui_layout.hint_y - 2;
	if (!running || m->state == MC_OFF || m->restore_fault) {
		const char *why = TR(EASY_SCOPE_OFF, "Receiver busy");
		gfx_text(font, (w - gfx_text_width(font, why)) / 2, (y + bottom) / 2, why, ui_col.dim);
		ui_draw_bottom(&ui_st, TR(EASY_SCOPE_HINT, "Knob Pick  OK Go  1/3 Span"));
		ui_draw_banner(&ui_st);
		return;
	}
	int bw = w / (int)BINS, x0 = (w - bw * (int)BINS) / 2;
	int avail = bottom - y - tiny->h - 2;
	int spec_h = avail * 2 / 5, fall_y = y + spec_h + tiny->h + 3, fall_h = bottom - fall_y;
	int row_h = fall_h / (int)FALL_ROWS > 0 ? fall_h / (int)FALL_ROWS : 1;
	int cx = x0 + (int)cursor * bw + bw / 2;

	// the last sweep: bars, the cursor's in the accent color; a fine grid behind
	for (int k = 1; k < 4; k++)
		gfx_hline(x0, y + spec_h * k / 4, bw * (int)BINS, ui_col.line);
	for (unsigned i = 0; i < BINS; i++) {
		int8_t d = m->scope[i];
		if (d == -128)
			continue;
		int hh = d <= FLOOR_DBM ? 1 : d >= TOP_DBM ? spec_h : (d - FLOOR_DBM) * spec_h / (TOP_DBM - FLOOR_DBM);
		if (hh < 1)
			hh = 1;
		gfx_fill(x0 + (int)i * bw, y + spec_h - hh, bw > 1 ? bw - 1 : 1, hh, i == cursor ? ui_col.focus : ui_col.fg);
	}
	gfx_vline(cx, y, spec_h, ui_col.focus);

	// the range under it: its ends, and the middle in the accent color
	int ly = y + spec_h + 1;
	sb_init(&b, text, sizeof text);
	sb_mhz(&b, bin_hz(0));
	gfx_text(tiny, x0, ly, text, ui_col.dim);
	sb_init(&b, text, sizeof text);
	sb_mhz(&b, bin_hz(BINS - 1u));
	gfx_text(tiny, x0 + bw * (int)BINS - gfx_text_width(tiny, text), ly, text, ui_col.dim);
	sb_init(&b, text, sizeof text);
	sb_str(&b, step_hz() % 1000u ? "12.5K" : "");
	if (step_hz() % 1000u == 0) {
		sb_u32(&b, step_hz() / 1000u, 1);
		sb_chr(&b, 'K');
	}
	gfx_text(tiny, (w - gfx_text_width(tiny, text)) / 2, ly, text, ui_col.dim);

	// the waterfall, the newest sweep at the top
	gfx_fill(x0, fall_y, bw * (int)BINS, fall_h, pal[0]);
	for (unsigned r = 0; r < fall_n && (int)(r + 1u) * row_h <= fall_h; r++) {
		const uint8_t *row = fall[(fall_top + r) % FALL_ROWS];
		for (unsigned c = 0, from; c < BINS;) {
			uint8_t l = row[c];
			for (from = c++; c < BINS && row[c] == l; c++)
				;
			if (l)
				gfx_fill(x0 + (int)from * bw, fall_y + (int)r * row_h, (int)(c - from) * bw, row_h, pal[l]);
		}
	}
	gfx_vline(cx, fall_y, fall_h, ui_col.focus);
	ui_draw_bottom(&ui_st, TR(EASY_SCOPE_HINT, "Knob Pick  OK Go  1/3 Span"));
	ui_draw_banner(&ui_st);
}

static void move(int d)
{
	int c = (int)cursor + d;
	if (c >= 0 && c < (int)BINS) {
		cursor = (uint8_t)c;
		ui_dirty();
		return;
	}
	// past an edge: the range moves a quarter on, the cursor stays on its frequency
	uint32_t hz = bin_hz(cursor) + (d > 0 ? step_hz() : (uint32_t)-step_hz());
	if (!board_in_band(hz, false))
		return;
	uint32_t centre = d > 0 ? bin_hz(BINS / 2u) + (BINS / 4u) * step_hz() : bin_hz(BINS / 2u) - (BINS / 4u) * step_hz();
	start(centre);
	cursor = (uint8_t)((hz - lo_hz) / step_hz() < BINS ? (hz - lo_hz) / step_hz() : BINS / 2u);
}

static bool scope_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	if (ev->action == ACT_ENC_STEP && ev->gesture == GESTURE_DOWN) {
		move(ev->value);
		return true;
	}
	if (press && (ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN)) {
		move(ev->action == ACT_NAV_DOWN ? 1 : -1);
		return true;
	}
	if (ev->gesture == GESTURE_PRESS && (ev->action == ACT_DIGIT_1 || ev->action == ACT_DIGIT_3)) {
		uint32_t hz = bin_hz(cursor);
		if (ev->action == ACT_DIGIT_1 && step_i > 0)
			step_i--;
		else if (ev->action == ACT_DIGIT_3 && step_i + 1u < sizeof steps / sizeof steps[0])
			step_i++;
		else
			return true;
		start(hz);
		cursor = BINS / 2u;
		return true;
	}
	if (ev->gesture == GESTURE_PRESS && ev->action == ACT_SELECT) {
		uint32_t hz = bin_hz(cursor);
		scope_leave();
		ui_go_home();
		ui_side_tune(hz);	// once the radio is back on its own channel or VFO
		return true;
	}
	return false;
}

const ui_scr_def_t ui_scope_screen = {
	.name = "bandscope", .flags = SF_FIELD, .prefix = TRN(EASY_SCOPE, "Bandscope"),
	.draw = scope_draw, .key = scope_key, .enter = scope_enter, .leave = scope_leave,
};
#endif
