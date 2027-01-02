// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2027 OE4JHW (EasyDV)
// EasyDV: APRS RADAR (TOOLS). The APRS stations heard with a position, around our own (GPS, or the one set by hand),
// north up: moving ones green with an arrow their way, the others blue, the chosen one orange with its distance,
// direction, speed and course below. Left / right choose a station (nearest first), * the range, OK its details,
// where # opens a chat with it in the messenger. The stations are the APRS engine's; this only draws them.
#include "config.h"
#include "ui_nav.h"
#if CONFIG_SIDE_MENU && CONFIG_APRS_RX
#include <string.h>
#include "ui_side.h"
#include "ui_svc.h"
#include "ui_svc_aprs.h"
#include "ui_app.h"
#include "ui_screens.h"
#include "ui_chat.h"
#include "fmt.h"
#include "gfx.h"
#include "hal_time.h"

#define C_OR	(side_colors->accent)
#define C_AM	(side_colors->soft)
#define C_PN	(side_colors->panel)
#define C_WH	(side_colors->text)
#define C_GR	(side_colors->gray)
#define C_BK	(side_colors->bg)
#define C_GRN	(side_colors->green)
#define C_BLU	RGB565(0x0A, 0x84, 0xFF)
#define C_RING	RGB565(0x46, 0x46, 0x46)
#define MAX_PTS	12u

typedef struct {
	char call[AX25_CALL_LEN + 4];
	uint32_t m;
	uint16_t deg, course;
	bool moving;
} pt_t;

static const uint16_t ranges_km[] = { 2, 5, 10, 25, 50, 100 };
static uint8_t range_i = 3;		// 25 km
static pt_t pts[MAX_PTS];		// in range, nearest first
static uint8_t n_pts, n_pos;		// n_pos: all with a position, in range or not
static char sel_call[AX25_CALL_LEN + 4];
static uint32_t drawn_ms;

// sin(deg) times 256, for 0..90
static const uint16_t sin_q[91] = {
	0, 4, 9, 13, 18, 22, 27, 31, 36, 40, 44, 49, 53, 58, 62, 66, 71, 75,
	79, 83, 88, 92, 96, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 139, 143, 147,
	150, 154, 158, 161, 165, 168, 171, 175, 178, 181, 184, 187, 190, 193, 196, 199, 202, 204,
	207, 210, 212, 215, 217, 219, 222, 224, 226, 228, 230, 232, 234, 236, 237, 239, 241, 242,
	243, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 254, 255, 255, 255, 256, 256, 256,
	256
};

static int isin(int deg)
{
	deg %= 360;
	if (deg < 0)
		deg += 360;
	return deg <= 90 ? sin_q[deg] : deg <= 180 ? sin_q[180 - deg] : deg <= 270 ? -(int)sin_q[deg - 180] :
		-(int)sin_q[360 - deg];
}

static void line(int x0, int y0, int x1, int y1, color_t c)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
	int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
	for (;;) {
		gfx_pixel(x0, y0, c);
		gfx_pixel(x0 + 1, y0, c);
		if (x0 == x1 && y0 == y1)
			break;
		int e2 = 2 * e;
		if (e2 >= dy) {
			e += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			e += dx;
			y0 += sy;
		}
	}
}

static void ring(int cx, int cy, int r, color_t c)
{
	int x = r, y = 0, e = 1 - r;
	while (x >= y) {
		gfx_pixel(cx + x, cy + y, c); gfx_pixel(cx - x, cy + y, c); gfx_pixel(cx + x, cy - y, c); gfx_pixel(cx - x, cy - y, c);
		gfx_pixel(cx + y, cy + x, c); gfx_pixel(cx - y, cy + x, c); gfx_pixel(cx + y, cy - x, c); gfx_pixel(cx - y, cy - x, c);
		y++;
		if (e < 0)
			e += 2 * y + 1;
		else {
			x--;
			e += 2 * (y - x) + 1;
		}
	}
}

static void dot(int cx, int cy, int r, color_t c)
{
	for (int y = -r; y <= r; y++)
		for (int x = -r; x <= r; x++)
			if (x * x + y * y <= r * r + r)
				gfx_pixel(cx + x, cy + y, c);
}

// An arrow from x, y of len pixels, pointing at deg (0 north, clockwise)
static void arrow(int x, int y, int deg, int len, color_t c)
{
	int ex = x + len * isin(deg) / 256, ey = y - len * isin(deg + 90) / 256;
	line(x, y, ex, ey, c);
	for (int s = -1; s <= 1; s += 2) {
		int a = deg + 180 + s * 30;
		line(ex, ey, ex + 6 * isin(a) / 256, ey - 6 * isin(a + 90) / 256, c);
	}
}

static const char *point_name(uint16_t deg)
{
	static const char *const n[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
	return n[(deg * 2u + 45u) / 90u % 8u];
}

static void sb_km(sbuf_t *b, uint32_t m)
{
	if (m < 100000u) {
		sb_u32(b, m / 1000u, 1);
		sb_chr(b, '.');
		sb_u32(b, m % 1000u / 100u, 1);
	} else {
		sb_u32(b, (m + 500u) / 1000u, 1);
	}
	sb_str(b, " KM");
}

// ui_sb_age's "4s ago" in the side menu's capitals
static void age_text(char *out, size_t len, uint32_t ms)
{
	ui_sb_age(out, len, ms);
	for (char *c = out; *c; c++)
		if (*c >= 'a' && *c <= 'z')
			*c = (char)(*c - 'a' + 'A');
}

static bool own_position(void)
{
	uint32_t m;
	uint16_t deg;
	aprs_view_t av;
	return ui_svc_range_to(0, 0, &m, &deg) || (ui_svc_aprs_view(&av) && av.pos_valid);
}

// The stations with a position, those in range into pts, nearest first; the choice kept on its call sign
static void gather(void)
{
	uint32_t lim = ranges_km[range_i] * 1000u;
	aprs_station_t s;
	n_pts = n_pos = 0;
	for (uint8_t i = 0; i < ui_svc_aprs_station_count(); i++) {
		uint32_t m;
		uint16_t deg;
		if (!ui_svc_aprs_station(i, &s) || !ui_svc_aprs_range(&s, &m, &deg))
			continue;
		n_pos++;
		if (m > lim || n_pts >= MAX_PTS)
			continue;
		uint8_t at = n_pts;
		while (at > 0 && pts[at - 1].m > m) {
			pts[at] = pts[at - 1];
			at--;
		}
		pt_t *p = &pts[at];
		str_copy(p->call, sizeof p->call, s.call);
		p->m = m;
		p->deg = deg;
		p->moving = s.speed_kn != 0xFFFFu && s.speed_kn != 0 && s.course != 0xFFFFu;
		p->course = s.course;
		n_pts++;
	}
}

static int sel_index(void)
{
	for (uint8_t i = 0; i < n_pts; i++)
		if (strcmp(pts[i].call, sel_call) == 0)
			return i;
	if (n_pts == 0)
		return -1;
	str_copy(sel_call, sizeof sel_call, pts[0].call);
	return 0;
}

static int mid(int y, int h, const font_t *f) { return y + (h - f->h) / 2; }
static void right(const font_t *f, int x1, int y, const char *s, color_t c) { gfx_text(f, x1 - gfx_text_width(f, s), y, s, c); }

static int top(const char *title, const char *info, color_t tc)
{
	const font_t *f = ui_layout.tiny;
	const radio_view_t *v = ui_view();
	gfx_clear(C_BK);
	gfx_reserve(C_BLU);
	gfx_reserve(C_RING);
	ui_side_strip(v, v->state, "APRS RADAR", ui_layout.strip_h);
	int y = ui_layout.strip_h + 3;
	gfx_text(f, 4, y, title, tc);
	right(f, gfx_width() - 4, y, info, C_GR);
	return y + f->h + 3;
}

static void bottom(const char *hint)
{
	ui_draw_bottom(&ui_st, hint);
	ui_draw_banner(&ui_st);
}

static void centered(int y, const char *s, color_t c)
{
	const font_t *f = ui_layout.small;
	gfx_text(f, (gfx_width() - gfx_text_width(f, s)) / 2, y, s, c);
}

static void radar_draw(void)
{
	char title[20], info[16];
	sbuf_t b;
	gather();
	int si = sel_index();
	sb_init(&b, title, sizeof title);
	sb_str(&b, "RANGE ");
	sb_u32(&b, ranges_km[range_i], 1);
	sb_str(&b, " KM");
	sb_init(&b, info, sizeof info);
	if (n_pts < n_pos) {
		sb_u32(&b, n_pts, 1);
		sb_str(&b, " OF ");
		sb_u32(&b, n_pos, 1);
	} else {
		sb_u32(&b, n_pts, 1);
		sb_str(&b, n_pts == 1 ? " STATION" : " STATIONS");
	}
	int y0 = top(title, info, C_OR);
	const font_t *t = ui_layout.tiny, *s = ui_layout.small;
	int w = gfx_width(), foot = ui_layout.hint_y;
	int panel_h = s->h + 2 * t->h + 10, panel_y = foot - panel_h - 2;
	if (!own_position()) {
		centered(y0 + 40, "NO OWN POSITION", C_WH);
		centered(y0 + 40 + s->h + 6, "GPS, OR TOOLS > POSITION", C_GR);
		bottom("BACK");
		return;
	}
	int r = (panel_y - y0 - t->h - 6) / 2, rmax = w / 2 - 10;
	r = r > rmax ? rmax : r;
	int cx = w / 2, cy = y0 + t->h + 2 + r;
	uint16_t km = ranges_km[range_i];
	ring(cx, cy, r, C_RING);
	ring(cx, cy, r * 3 / 5, C_RING);
	ring(cx, cy, r / 5, C_RING);
	gfx_hline(cx - r, cy, 2 * r + 1, C_RING);
	gfx_vline(cx, cy - r, 2 * r + 1, C_RING);
	gfx_text(t, cx - gfx_text_width(t, "N") / 2, cy - r - t->h - 1, "N", C_OR);
	for (int k = 1; k <= 3; k += 2) {		// the inner rings' distances, right of the middle
		char lab[8];
		sb_init(&b, lab, sizeof lab);
		uint32_t tenths = km * (uint32_t)k * 2u;	// k fifths of the range
		sb_u32(&b, tenths / 10u, 1);
		if (tenths % 10u) {
			sb_chr(&b, '.');
			sb_u32(&b, tenths % 10u, 1);
		}
		gfx_text(t, cx + r * k / 5 + 3, cy + 2, lab, C_RING);
	}
	for (int dy = 0; dy <= 9; dy++) {		// we: a white arrow head, north up
		int half = dy * 5 / 9;
		gfx_hline(cx - half, cy - 5 + dy, 2 * half + 1, C_WH);
	}
	for (int pass = 0; pass < 2; pass++) {		// the chosen one last, over the others
		for (uint8_t i = 0; i < n_pts; i++) {
			if ((pass == 1) != ((int)i == si))
				continue;
			const pt_t *p = &pts[i];
			int d = (int)((uint64_t)p->m * (uint32_t)r / (km * 1000u));
			int x = cx + d * isin(p->deg) / 256, y = cy - d * isin(p->deg + 90) / 256;
			color_t c = (int)i == si ? C_OR : p->moving ? C_GRN : C_BLU;
			dot(x, y, 3, c);
			if (p->moving)
				arrow(x, y, p->course, 12, c);
			char lab[12];
			const char *dash = strchr(p->call, '-');
			size_t n = dash ? (size_t)(dash - p->call) : strlen(p->call);
			n = n < sizeof lab - 1 ? n : sizeof lab - 1;
			memcpy(lab, p->call, n);
			lab[n] = 0;
			int tw = gfx_text_width(t, lab), lx = x + 7, ly = y - t->h / 2;
			if (lx + tw > w - 2)
				lx = x - 7 - tw;
			if ((int)i == si)
				gfx_fill(lx - 2, ly - 1, tw + 4, t->h + 2, C_AM);
			gfx_text(t, lx, ly, lab, (int)i == si ? C_OR : C_WH);
		}
	}
	gfx_fill(0, panel_y, w, panel_h, C_AM);
	gfx_fill(0, panel_y, 3, panel_h, C_OR);
	if (si < 0) {
		gfx_text(s, 8, mid(panel_y, panel_h, s), n_pos ? "NONE IN RANGE: * WIDER" : "NO STATION HEARD YET", C_WH);
		bottom("* RANGE  BACK");
		return;
	}
	aprs_station_t st;
	const pt_t *p = &pts[si];
	bool have = ui_svc_aprs_station_find(p->call, &st);
	int y = panel_y + 3;
	gfx_text(s, 8, y, p->call, C_OR);
	if (have) {
		char age[16];
		age_text(age, sizeof age, ui_st.now_ms - (st.pos_ms ? st.pos_ms : st.heard_ms));
		right(t, w - 6, mid(y, s->h, t), age, C_GR);
	}
	y += s->h + 2;
	char txt[32];
	sb_init(&b, txt, sizeof txt);
	sb_km(&b, p->m);
	sb_chr(&b, ' ');
	sb_str(&b, point_name(p->deg));
	sb_str(&b, "  ");
	sb_u32(&b, p->deg, 1);
	sb_str(&b, GLYPH_DEGREE);
	gfx_text(t, 8, y, txt, C_WH);
	y += t->h + 2;
	sb_init(&b, txt, sizeof txt);
	if (have && p->moving) {
		sb_u32(&b, ((uint32_t)st.speed_kn * 1852u + 500u) / 1000u, 1);
		sb_str(&b, " KM/H  COURSE ");
		sb_u32(&b, st.course, 1);
		sb_str(&b, GLYPH_DEGREE);
	} else {
		sb_str(&b, "NOT MOVING");
	}
	gfx_text(t, 8, y, txt, C_GR);
	bottom("< > STATION  * RANGE  OK");
}

static bool radar_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	int d = 0;
	if (ev->action == ACT_ENC_STEP)
		d = ev->value > 0 ? 1 : -1;
	else if (press && (ev->action == ACT_NAV_RIGHT || ev->action == ACT_NAV_DOWN))
		d = 1;
	else if (press && (ev->action == ACT_NAV_LEFT || ev->action == ACT_NAV_UP))
		d = -1;
	if (d) {
		gather();
		int i = sel_index();
		if (i >= 0) {
			i = (i + d + n_pts) % n_pts;
			str_copy(sel_call, sizeof sel_call, pts[i].call);
		}
		ui_dirty();
		return true;
	}
	if (ev->action == ACT_QUICK) {
		if (ev->gesture == GESTURE_PRESS) {
			range_i = (uint8_t)((range_i + 1u) % (sizeof ranges_km / sizeof ranges_km[0]));
			ui_dirty();
		}
		return true;
	}
	if (ev->action == ACT_SELECT && ev->gesture == GESTURE_PRESS) {
		gather();
		if (sel_index() >= 0)
			ui_push(SCR_RADAR_ST, 0);
		return true;
	}
	return false;
}

const ui_scr_def_t ui_radar_screen = {
	.name = "aprs radar", .prefix = TR_NONE, .hint = TR_NONE, .key = radar_key, .draw = radar_draw,
};

// --- one station ---

static void row(int y, int h, const char *l, const char *val)
{
	const font_t *lf = ui_layout.tiny, *vf = ui_layout.small;
	char out[24];
	int x1 = gfx_width() - 5, room = x1 - 6 - gfx_text_width(lf, l) - 8;
	gfx_fill(0, y, gfx_width(), h - 1, C_PN);
	gfx_text(lf, 6, mid(y, h - 1, lf), l, C_GR);
	const font_t *f = gfx_text_width(vf, val) <= room ? vf : lf;
	gfx_text_fit(f, val, room, out, sizeof out);
	right(f, x1, mid(y, h - 1, f), out, C_WH);
}

static void st_draw(void)
{
	aprs_station_t s;
	uint32_t m = 0;
	uint16_t deg = 0;
	char age[16] = "", txt[32];
	sbuf_t b;
	bool have = ui_svc_aprs_station_find(sel_call, &s);
	bool range = have && ui_svc_aprs_range(&s, &m, &deg);
	if (have)
		age_text(age, sizeof age, ui_st.now_ms - s.heard_ms);
	int y = top(sel_call, age, C_OR);
	const font_t *t = ui_layout.tiny;
	int w = gfx_width(), h = ui_layout.row_h > 0 ? ui_layout.row_h : 24;
	if (!have) {
		centered(y + 30, "NO LONGER HEARD", C_WH);
		bottom("OK RADAR  BACK");
		return;
	}
	if (range) {
		sb_init(&b, txt, sizeof txt);
		sb_km(&b, m);
		row(y, h, "DISTANCE", txt);
		y += h;
		sb_init(&b, txt, sizeof txt);
		sb_u32(&b, deg, 1);
		sb_str(&b, GLYPH_DEGREE " ");
		sb_str(&b, point_name(deg));
		row(y, h, "DIRECTION", txt);
		y += h;
	}
	if (s.speed_kn != 0xFFFFu) {
		sb_init(&b, txt, sizeof txt);
		sb_u32(&b, ((uint32_t)s.speed_kn * 1852u + 500u) / 1000u, 1);
		sb_str(&b, " KM/H");
		row(y, h, "SPEED", txt);
		y += h;
	}
	if (s.course != 0xFFFFu) {
		sb_init(&b, txt, sizeof txt);
		sb_u32(&b, s.course, 1);
		sb_str(&b, GLYPH_DEGREE " ");
		sb_str(&b, point_name(s.course));
		row(y, h, "COURSE", txt);
		y += h;
	}
	row(y, h, "VIA", s.direct ? "DIRECT" : "DIGIPEATER");
	y += h + 4;
	int cr = 20, ccx = w - cr - 8, ccy = y + t->h + cr;
	if (s.text[0]) {
		gfx_text(t, 6, y, "COMMENT", C_GR);
		char out[24];
		gfx_text_fit(t, s.text, ccx - cr - 12, out, sizeof out);
		gfx_text(t, 6, y + t->h + 3, out, C_WH);
	}
	if (range && ccy + cr < ui_layout.hint_y) {		// which way to look
		ring(ccx, ccy, cr, C_RING);
		gfx_text(t, ccx - gfx_text_width(t, "N") / 2, ccy - cr - t->h + 2, "N", C_GR);
		arrow(ccx - (cr - 6) * isin(deg) / 256, ccy + (cr - 6) * isin(deg + 90) / 256, deg, 2 * (cr - 6), C_OR);
	}
	bottom(UI_CHAT ? "OK RADAR  # MESSAGE  BACK" : "OK RADAR  BACK");
}

static bool st_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT;
	if (ev->action == ACT_SELECT) {
		ui_pop();
		return true;
	}
#if UI_CHAT
	if (ev->action == ACT_CONTEXT) {
		ui_chat_open_aprs(sel_call);
		return true;
	}
#endif
	return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT;
}

const ui_scr_def_t ui_radar_st_screen = {
	.name = "aprs radar station", .prefix = TR_NONE, .hint = TR_NONE, .key = st_key, .draw = st_draw,
};

// Every UI tick: the ages and the stations move on
void ui_radar_tick(void)
{
	uint8_t scr = ui_frame()->scr;
	if (scr != SCR_RADAR && scr != SCR_RADAR_ST)
		return;
	uint32_t now = hal_millis();
	if (now - drawn_ms >= 1000u) {
		drawn_ms = now;
		ui_dirty();
	}
}
#endif
