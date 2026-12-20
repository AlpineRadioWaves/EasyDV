// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// FM satellites in the side menu's look (holding 9): the next passes, one satellite with its Doppler shift, and the two
// things a radio without GPS reception has to be told: where it is (locator, decimal degrees or degrees, minutes and
// seconds) and what time it is (UTC). The predictions and the tuning are core/satellite's.
#include "config.h"
#if CONFIG_SIDE_MENU && CONFIG_SATELLITE_TLE
#include <string.h>
#include "ui_side.h"
#include "ui_nav.h"
#include "ui_svc.h"
#include "ui_app.h"
#include "ui_screens.h"
#include "fmt.h"
#include "gfx.h"
#include "hal_time.h"
#include "position/position.h"
#include "satellite/tracking.h"

#define C_OR	(side_colors->accent)
#define C_AM	(side_colors->soft)
#define C_PN	(side_colors->panel)
#define C_WH	(side_colors->text)
#define C_GR	(side_colors->gray)
#define C_BK	(side_colors->bg)
#define C_RED	(side_colors->red)
#define C_GRN	(side_colors->green)
#define TAP_MS		1000u
#define RESCAN_MS	2000u	// how often the page asks for passes; they are only predicted again when they have to be
#define OLD_DAYS	14u
#define DEG		10000000

static int mid(int y, int h, const font_t *f) { return y + (h - f->h) / 2; }
static void right(const font_t *f, int x1, int y, const char *s, color_t c) { gfx_text(f, x1 - gfx_text_width(f, s), y, s, c); }

static void row(int y, int h, const char *l, const char *val, bool sel, color_t c)
{
	const font_t *lf = ui_layout.tiny, *vf = ui_layout.small;
	char out[24];
	int x1 = gfx_width() - 5, room = x1 - 6 - gfx_text_width(lf, l) - 8;
	gfx_fill(0, y, gfx_width(), h - 1, sel ? C_AM : C_PN);
	gfx_text(lf, 6, mid(y, h - 1, lf), l, sel ? C_WH : C_GR);
	const font_t *f = gfx_text_width(vf, val) <= room ? vf : lf;
	gfx_text_fit(f, val, room, out, sizeof out);
	right(f, x1, mid(y, h - 1, f), out, sel ? C_OR : c);
}

// The strip and a page's title: the first row's y
static int top(const char *title, const char *info, color_t c)
{
	const font_t *f = ui_layout.tiny;
	const radio_view_t *v = ui_view();
	gfx_clear(C_BK);
	ui_side_strip(v, v->state, "SATELLITE", ui_layout.strip_h);
	int y = ui_layout.strip_h + 3;
	gfx_text(f, 4, y, title, C_OR);
	right(f, gfx_width() - 4, y, info, c);
	return y + f->h + 3;
}

static void bottom(const char *hint)
{
	ui_draw_bottom(&ui_st, hint);
	ui_draw_banner(&ui_st);
}

static void sb_2(sbuf_t *b, uint32_t v, char after)
{
	sb_u32(b, v, 2);
	if (after != 0)
		sb_chr(b, after);
}

static void sb_span(sbuf_t *b, uint32_t s)	// 1:05:09, 5:09
{
	if (s >= 3600u) {
		sb_u32(b, s / 3600u, 1);
		sb_chr(b, ':');
		sb_2(b, s / 60u % 60u, ':');
	} else {
		sb_u32(b, s / 60u, 1);
		sb_chr(b, ':');
	}
	sb_2(b, s % 60u, 0);
}

static void sb_clock(sbuf_t *b, uint32_t utc, bool sec)
{
	sb_2(b, utc / 3600u % 24u, ':');
	sb_2(b, utc / 60u % 60u, sec ? ':' : 0);
	if (sec)
		sb_2(b, utc % 60u, 0);
}

// --- places ---

static void locator(char out[7], int32_t lat, int32_t lon)
{
	uint32_t lo = (uint32_t)lon + 1800000000u, la = (uint32_t)lat + 900000000u;
	lo = lo >= 3600000000u ? 3599999999u : lo;
	la = la >= 1800000000u ? 1799999999u : la;
	out[0] = (char)('A' + lo / 200000000u);
	out[1] = (char)('A' + la / 100000000u);
	out[2] = (char)('0' + lo % 200000000u / 20000000u);
	out[3] = (char)('0' + la % 100000000u / 10000000u);
	out[4] = (char)('A' + lo % 20000000u / 10000u * 24u / 2000u);
	out[5] = (char)('A' + la % 10000000u / 10000u * 24u / 1000u);
	out[6] = 0;
}

// Its middle. 4 characters or 6
static bool from_locator(const char *s, uint8_t len, int32_t *lat, int32_t *lon)
{
	if (len != 4u && len != 6u)
		return false;
	for (uint8_t i = 0; i < len; i++) {
		char lo = i / 2u == 1u ? '0' : 'A', hi = i < 2u ? 'R' : i < 4u ? '9' : 'X';
		if (s[i] < lo || s[i] > hi)
			return false;
	}
	int64_t o = (int64_t)(s[0] - 'A') * 20 * DEG + (int64_t)(s[2] - '0') * 2 * DEG - (int64_t)180 * DEG;
	int64_t a = (int64_t)(s[1] - 'A') * 10 * DEG + (int64_t)(s[3] - '0') * DEG - (int64_t)90 * DEG;
	o += len == 6u ? (int64_t)(2 * (s[4] - 'A') + 1) * DEG / 24 : DEG;
	a += len == 6u ? (int64_t)(2 * (s[5] - 'A') + 1) * DEG / 48 : DEG / 2;
	*lat = (int32_t)a;
	*lon = (int32_t)o;
	return true;
}

static uint32_t size_of(int32_t v) { return v < 0 ? 0u - (uint32_t)v : (uint32_t)v; }

// --- the passes ---

static uint32_t ask_ms, drawn_s;

enum { SAT_POS, SAT_UTC, SAT_SETS };

static uint8_t pass_rows(void)
{
	uint8_t n;
	ui_svc_satellite_scan_state(NULL, NULL, NULL, &n);
	return n;
}

static void passes_enter(void)
{
	ui_svc_sat_clock_open();
	ask_ms = 0;
}

void ui_satellite_passes_tick(void)
{
	uint8_t scr = ui_frame()->scr;
	if (scr != SCR_SATELLITE_PASSES && scr != SCR_SATELLITE && scr != SCR_SAT_POS && scr != SCR_SAT_UTC)
		return;
	uint32_t now = hal_millis();
	if (scr == SCR_SATELLITE_PASSES && (ask_ms == 0 || now - ask_ms >= RESCAN_MS)) {
		ask_ms = now | 1u;
		(void)ui_svc_satellite_scan(true);
	}
	ui_sat_observer_t o;
	ui_svc_sat_observer(&o);
	uint32_t s = o.clock != POSITION_CLOCK_NONE ? o.utc_s : now / 1000u;
	if (s != drawn_s) {
		drawn_s = s;
		ui_dirty();
	}
}

static void __attribute__((noinline)) pass_row(int y, int h, uint8_t i, bool sel)
{
	const font_t *f = ui_layout.small, *t = ui_layout.tiny;
	radio_satellite_pass_t p;
	satellite_record_brief_t s;
	char name[20], b1[16];
	sbuf_t b;
	int w = gfx_width();
	gfx_fill(0, y, w, h - 1, sel ? C_AM : C_PN);
	if (!ui_svc_satellite_pass(i, &p) || !ui_svc_satellite_pass_summary(p.record_index, &s))
		return;
	sb_init(&b, b1, sizeof b1);
	sb_u32(&b, p.maximum_elevation_deg, 1);
	sb_str(&b, GLYPH_DEGREE);
	right(t, w - 5, mid(y, h - 1, t), b1, sel ? C_WH : p.maximum_elevation_deg >= 30u ? C_GRN : C_GR);
	sb_init(&b, b1, sizeof b1);
	p.visible_now = p.visible_now || p.aos_minutes == 0;	// risen since the search
	if (p.visible_now) {
		sb_str(&b, "NOW");
	} else {
		sb_u32(&b, p.aos_minutes / 60u, 1);
		sb_chr(&b, ':');
		sb_2(&b, p.aos_minutes % 60u, 0);
	}
	int x = w - 5 - 4 * t->w;
	right(f, x, mid(y, h - 1, f), b1, p.visible_now ? C_GRN : sel ? C_OR : C_WH);
	x -= gfx_text_width(f, b1) + 8;
	str_copy(b1, sizeof b1, s.name);
	ui_side_upper(b1);
	gfx_text_fit(f, b1, x - 6, name, sizeof name);
	gfx_text(f, 6, mid(y, h - 1, f), name, sel ? C_OR : C_WH);
}

static void passes_draw(void)
{
	ui_frame_t *fr = ui_frame();
	const font_t *t = ui_layout.tiny;
	uint8_t status, done, total, n;
	ui_sat_observer_t o;
	char txt[24];
	sbuf_t b;
	uint32_t epoch;
	uint16_t days;
	ui_svc_satellite_scan_state(&status, &done, &total, &n);
	ui_svc_sat_observer(&o);
	sb_init(&b, txt, sizeof txt);
	bool old = false;
	if (ui_svc_satellite_oldest_tle_epoch(&epoch) && ui_svc_satellite_tle_age(epoch, &days)) {
		old = days >= OLD_DAYS;
		sb_str(&b, "ORBITS ");
		sb_u32(&b, days, 1);
		sb_str(&b, " D OLD");
	}
	int y = top("NEXT PASSES", txt, old ? C_RED : C_GR), h = t->h + 9, rows = (ui_layout.hint_y - y) / h;
	int sets = y + (rows - SAT_SETS) * h, fit = rows - SAT_SETS;
	if (fr->focus >= n + SAT_SETS)
		fr->focus = 0;
	int first = fr->focus < n && fr->focus >= fit ? fr->focus - fit + 1 : 0;
	for (int i = first; i < n && i < first + fit; i++)
		pass_row(y + (i - first) * h, h, (uint8_t)i, i == fr->focus);
	// What is missing, or what is going on
	const char *l1 = NULL, *l2 = "";
	if (total == 0) {
		l1 = "NO ORBITS STORED";
		l2 = "LOAD THEM ON THE WEBSITE";
	} else if (o.src == POSITION_SRC_NONE) {
		l1 = "NO GPS, NO POSITION";
		l2 = "SET YOUR LOCATOR BELOW";
	} else if (o.clock == POSITION_CLOCK_NONE) {
		l1 = "NO GPS, NO TIME";
		l2 = "SET UTC BELOW";
	} else if (status == RADIO_SAT_SCAN_COMPLETE) {
		if (n == 0)
			l1 = "NO PASS IN 24 HOURS";
	} else {
		sb_init(&b, txt, sizeof txt);
		sb_str(&b, "PREDICTING ");
		sb_u32(&b, done + 1u < total ? done + 1u : total, 1);
		sb_chr(&b, '/');
		sb_u32(&b, total, 1);
		l1 = txt;
	}
	if (l1 != NULL && n + 1 < fit) {
		int ty = y + n * h + 5;
		gfx_text(t, 6, ty, l1, C_WH);
		gfx_text(t, 6, ty + t->h + 3, l2, C_GR);
	}
	char val[24];
	sb_init(&b, val, sizeof val);
	if (o.src != POSITION_SRC_NONE) {
		char loc[7];
		locator(loc, o.lat, o.lon);
		sb_str(&b, o.src == POSITION_SRC_GPS ? "GPS " : "");
		sb_str(&b, loc);
	} else {
		sb_str(&b, "SET");
	}
	row(sets, h, "MY POSITION", val, fr->focus == n + SAT_POS, o.src != POSITION_SRC_NONE ? C_WH : C_RED);
	sb_init(&b, val, sizeof val);
	if (o.clock != POSITION_CLOCK_NONE)
		sb_clock(&b, o.utc_s, true);
	else
		sb_str(&b, "SET");
	row(sets + h, h, "UTC", val, fr->focus == n + SAT_UTC, o.clock != POSITION_CLOCK_NONE ? C_WH : C_RED);
	bottom(fr->focus < n ? "OK TRACKS  BACK" : "OK OPENS  BACK");
}

// -1, 1 for the keys that go up and down, 0 for the others
static int go(const input_event_t *ev, bool sides)
{
	if (ev->action == ACT_ENC_STEP)
		return ev->value < 0 ? -1 : 1;
	if (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_REPEAT)
		return 0;
	if (ev->action == ACT_NAV_UP || ev->action == ACT_MENU_UP || (sides && ev->action == ACT_NAV_LEFT))
		return -1;
	return ev->action == ACT_NAV_DOWN || ev->action == ACT_MENU_DOWN || (sides && ev->action == ACT_NAV_RIGHT);
}

static void focus_by(int dir, int n)
{
	ui_frame_t *fr = ui_frame();
	fr->focus = (uint16_t)((fr->focus + n + dir) % n);
	ui_dirty();
}

static bool passes_key(const input_event_t *ev)
{
	uint8_t n = pass_rows();
	int dir = go(ev, true);
	if (dir != 0) {
		focus_by(dir, n + SAT_SETS);
		return true;
	}
	if (ev->action != ACT_SELECT)
		return ev->action != ACT_BACK;		// nothing else from Home works from here
	if (ev->gesture != GESTURE_PRESS)
		return true;
	uint16_t f = ui_frame()->focus;
	radio_satellite_pass_t p;
	if (f >= n)
		ui_push(f == n + SAT_POS ? SCR_SAT_POS : SCR_SAT_UTC, 0);
	else if (ui_svc_satellite_pass((uint8_t)f, &p) && ui_svc_satellite_track(true, p.record_index))
		ui_push(SCR_SATELLITE, p.record_index);
	return true;
}

const ui_scr_def_t ui_satellite_passes_screen = {
	.name = "satellite-passes", .prefix = TR_NONE, .hint = TR_NONE, .key = passes_key, .draw = passes_draw, .enter = passes_enter,
};

// --- one satellite ---

static void sb_mhz(sbuf_t *b, uint32_t hz)
{
	sb_u32(b, hz / 1000000u, 1);
	sb_chr(b, '.');
	sb_u32(b, hz % 1000000u / 10u, 5);
}

static void line2(int x0, int y0, int x1, int y1, color_t c)
{
	bool steep = (y1 > y0 ? y1 - y0 : y0 - y1) > (x1 > x0 ? x1 - x0 : x0 - x1);
	path_line(x0, y0, x1, y1, c);
	path_line(x0 + (steep ? 1 : 0), y0 + (steep ? 0 : 1), x1 + (steep ? 1 : 0), y1 + (steep ? 0 : 1), c);
}

// A filled arrow head: its point, and where it points (times 256)
static void head(int x, int y, int ux, int uy, int len, color_t c)
{
	for (int dy = -len; dy <= len; dy++)
		for (int dx = -len; dx <= len; dx++) {
			int back = -(dx * ux + dy * uy), side = dy * ux - dx * uy;
			if (back >= 0 && back <= 256 * len && 3 * (side < 0 ? -side : side) <= 2 * back)
				gfx_pixel(x + dx, y + dy, c);
		}
}

// The antenna, held at x, y
static void yagi(int x, int y, int ux, int uy, int len, color_t c)
{
	static const uint8_t at[4] = { 14, 34, 52, 68 }, half[4] = { 8, 7, 6, 5 };	// percent of the boom, pixels
	int ex = x + ux * len / 256, ey = y + uy * len / 256;
	line2(x, y, ex, ey, c);
	for (uint8_t i = 0; i < 4; i++) {
		int px = x + ux * len * at[i] / 25600, py = y + uy * len * at[i] / 25600, dx = uy * half[i] / 256, dy = ux * half[i] / 256;
		line2(px - dx, py + dy, px + dx, py - dy, c);
	}
	head(ex + ux * 4 / 256, ey + uy * 4 / 256, ux, uy, 8, c);
}

static const char *point_name(uint16_t az)
{
	static const char *const n[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
	return n[(az * 2u + 45u) / 90u % 8u];
}

static void sb_heading(sbuf_t *b, uint16_t az)
{
	sb_str(b, point_name(az));
	sb_chr(b, ' ');
	sb_u32(b, az, 1);
	sb_str(b, GLYPH_DEGREE);
}

typedef struct {
	radio_satellite_view_t p;
	satellite_path_view_t path;
	uint16_t az;		// where the antenna points: at the satellite, or at where it will rise
	uint8_t el, top;	// top: the path's highest point
	int8_t turn;		// 1 to the right, -1 to the left
	uint8_t passed;		// eighths of the path's sections it has behind it
} sky_t;

static void sky_at(uint16_t az, uint8_t el, int r, int *x, int *y)	// from the middle, times 4
{
	int d = 4 * r * (90 - el) / 90;
	*x = d * satellite_isin(az) / 256;
	*y = -d * satellite_isin(az + 90) / 256;
}

// Step k (eighths) of the path as a curve through its points
static void curve(const satellite_path_view_t *path, int k, int r, int *x, int *y)
{
	int xs[4], ys[4], i = k / 8, last = path->count - 1;
	if (i >= last) {
		i = last > 0 ? last - 1 : 0;
		k = 8 * i + 8;
	}
	for (int j = 0; j < 4; j++) {
		int n = i + j - 1;
		n = n < 0 ? 0 : n > last ? last : n;
		sky_at(satellite_path_azimuth(path->points[n]), satellite_path_elevation(path->points[n]), r, &xs[j], &ys[j]);
	}
	*x = path_spline_coordinate(xs[0], xs[1], xs[2], xs[3], k - 8 * i);
	*y = path_spline_coordinate(ys[0], ys[1], ys[2], ys[3], k - 8 * i);
}

static void __attribute__((noinline)) sky_read(sky_t *s)
{
	const satellite_path_view_t *path = &s->path;
	for (uint8_t i = 1; i < path->count; i++)
		if (satellite_path_elevation(path->points[i]) > satellite_path_elevation(path->points[s->top]))
			s->top = i;
	if (!s->p.visible_now) {
		s->az = path->count != 0 ? satellite_path_azimuth(path->points[0]) : 0;
		return;
	}
	s->az = path->azimuth_deg;
	s->el = (uint8_t)(s->p.elevation_tenths > 0 ? (s->p.elevation_tenths + 5) / 10 : 0);
	if (path->count < 2)
		return;
	int x, y, cx, cy, best = INT32_MAX;
	sky_at(s->az, s->el, 60, &x, &y);
	for (int k = 0; k <= 8 * (path->count - 1); k++) {
		curve(path, k, 60, &cx, &cy);
		int d = (cx - x) * (cx - x) + (cy - y) * (cy - y);
		if (d < best) {
			best = d;
			s->passed = (uint8_t)k;
		}
	}
	// Where the next of its points lies, half a section ahead or more
	int n = (s->passed + 12) / 8;
	n = n < path->count ? n : path->count - 1;
	int turn = ((int)satellite_path_azimuth(path->points[n]) - s->az + 540) % 360 - 180;
	s->turn = turn > 1 ? 1 : turn < -1 ? -1 : 0;
}

// What to do with the antenna: left which way to turn, right how far to tilt it
static int __attribute__((noinline)) aim_draw(int y, const sky_t *s)
{
	const font_t *t = ui_layout.tiny, *f = ui_layout.small;
	int w = gfx_width(), bw = (w - 2) / 2, h = 2 * t->h + f->h + 5;
	bool up = s->p.visible_now;
	for (int i = 0; i < 2; i++) {
		char txt[16];
		sbuf_t b;
		int x = i * (bw + 2), mx = x + bw / 2, arrow = 0;
		const char *what;
		gfx_fill(x, y, bw, h, C_PN);
		gfx_text(t, mx - gfx_text_width(t, i ? "TILT" : "DIRECTION") / 2, y + 1, i ? "TILT" : "DIRECTION", C_GR);
		sb_init(&b, txt, sizeof txt);
		if (i == 0) {
			sb_heading(&b, s->az);
			what = !up ? "START HERE" : s->turn > 0 ? "TURN RIGHT" : s->turn < 0 ? "TURN LEFT" : "HOLD";
			arrow = up ? s->turn : 0;
		} else {
			sb_u32(&b, s->el, 1);
			sb_str(&b, GLYPH_DEGREE);
			sb_str(&b, s->el != 0 ? " UP" : " LEVEL");
			what = !up ? "HORIZON" : s->p.maximum_in_s != 0 ? "RAISE" : "LOWER";
			arrow = !up ? 0 : s->p.maximum_in_s != 0 ? 1 : -1;
		}
		gfx_text(f, mx - gfx_text_width(f, txt) / 2, y + t->h + 2, txt, C_OR);
		int tw = gfx_text_width(t, what), tx = mx - (tw + (arrow != 0 ? 12 : 0)) / 2, ty = y + t->h + f->h + 3, ay = ty + t->h / 2;
		gfx_text(t, tx + (i == 0 && arrow < 0 ? 12 : 0), ty, what, C_WH);
		if (arrow != 0 && i == 0)
			head(arrow > 0 ? tx + tw + 11 : tx, ay, 256 * arrow, 0, 8, C_WH);
		else if (arrow != 0)
			head(tx + tw + 8, ay - 4 * arrow, 0, -256 * arrow, 8, C_WH);
	}
	return y + h;
}

// The sky from above, north up, and who holds the antenna in its middle
static void __attribute__((noinline)) above_draw(int cx, int cy, int r, const sky_t *s)
{
	const font_t *t = ui_layout.tiny;
	int x, y, px = 0, py = 0, n = s->path.count > 1 ? 8 * (s->path.count - 1) : 0;
	path_circle(cx, cy, r, ui_col.line);
	path_circle(cx, cy, 2 * r / 3, ui_col.line);
	path_circle(cx, cy, r / 3, ui_col.line);
	gfx_hline(cx - r, cy, 2 * r + 1, ui_col.line);
	gfx_vline(cx, cy - r, 2 * r + 1, ui_col.line);
	gfx_text(t, cx - t->w / 2, cy - r - t->h, "N", C_WH);
	gfx_text(t, cx - t->w / 2, cy + r + 1, "S", C_GR);
	gfx_text(t, cx + r + 3, cy - t->h / 2, "E", C_GR);
	gfx_text(t, cx - r - t->w - 2, cy - t->h / 2, "W", C_GR);
	for (int k = 0; k <= n && n != 0; k++) {
		curve(&s->path, k, r, &x, &y);
		x = cx + (x + (x < 0 ? -2 : 2)) / 4;
		y = cy + (y + (y < 0 ? -2 : 2)) / 4;
		if (k > 0)
			line2(px, py, x, y, k <= s->passed ? ui_col.line : C_GRN);
		px = x;
		py = y;
	}
	if (n != 0) {		// which way it goes, at its end
		int bx, by;
		curve(&s->path, n, r, &x, &y);
		curve(&s->path, n - 5, r, &bx, &by);
		int dx = x - bx, dy = y - by, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
		int len = ax > ay ? ax + 3 * ay / 8 : ay + 3 * ax / 8;	// the length to 7 percent
		if (len != 0)
			head(px, py, dx * 256 / len, dy * 256 / len, 9, C_GRN);
	}
	yagi(cx, cy, satellite_isin(s->az), -satellite_isin(s->az + 90), r - 9, C_OR);
	sky_at(s->az, s->el, r, &x, &y);
	gfx_fill(cx + x / 4 - 3, cy + y / 4 - 3, 7, 7, C_WH);
}

// The same antenna from the side, over the horizon
static void __attribute__((noinline)) side_draw(int x0, int y0, int r, const sky_t *s)
{
	const font_t *t = ui_layout.tiny;
	int px = x0 + r, py = y0, top = s->p.maximum_elevation_tenths / 10;
	for (int d = 3; d <= 90; d += 3) {
		int x = x0 + r * satellite_isin(d + 90) / 256, y = y0 - r * satellite_isin(d) / 256;
		path_line(px, py, x, y, ui_col.line);
		px = x;
		py = y;
	}
	for (int d = 30; d <= 90; d += 30) {
		int c = satellite_isin(d + 90), n = satellite_isin(d);
		char txt[6];
		sbuf_t b;
		path_line(x0 + (r - 4) * c / 256, y0 - (r - 4) * n / 256, x0 + (r + 2) * c / 256, y0 - (r + 2) * n / 256, C_GR);
		sb_init(&b, txt, sizeof txt);
		sb_u32(&b, (uint32_t)d, 1);
		if (d == 90)
			gfx_text(t, x0 - t->w, y0 - r - t->h - 3, txt, C_GR);
		else
			gfx_text(t, x0 + (r + 4) * c / 256, y0 - (r + 4) * n / 256 - t->h + 3, txt, C_GR);
	}
	gfx_hline(x0 - 8, y0, gfx_width() - x0 + 8, C_GR);
	int x = x0 + r * satellite_isin(top + 90) / 256, y = y0 - r * satellite_isin(top) / 256;
	gfx_fill(x - 2, y - 3, 5, 7, C_GRN);
	gfx_fill(x - 3, y - 2, 7, 5, C_GRN);
	int c = satellite_isin(s->el + 90), n = satellite_isin(s->el);
	yagi(x0, y0 - 2, c, -n, r - 12, C_OR);
	gfx_fill(x0 + r * c / 256 - 3, y0 - r * n / 256 - 3, 7, 7, C_WH);
}

// Where it rises, where it is highest and where it sets
static void __attribute__((noinline)) pass_draw(int y, const sky_t *s)
{
	const font_t *t = ui_layout.tiny;
	char txt[16];
	sbuf_t b;
	int w = gfx_width(), x0, x1;
	if (s->path.count < 2)
		return;
	sb_init(&b, txt, sizeof txt);
	sb_heading(&b, satellite_path_azimuth(s->path.points[0]));
	gfx_text(t, 4, y, txt, s->p.visible_now ? C_GR : C_WH);
	x0 = 4 + gfx_text_width(t, txt);
	sb_init(&b, txt, sizeof txt);
	sb_heading(&b, satellite_path_azimuth(s->path.points[s->path.count - 1]));
	right(t, w - 4, y, txt, C_GR);
	x1 = w - 4 - gfx_text_width(t, txt);
	sb_init(&b, txt, sizeof txt);
	sb_str(&b, point_name(satellite_path_azimuth(s->path.points[s->top])));
	sb_chr(&b, ' ');
	sb_u32(&b, s->p.maximum_elevation_tenths / 10u, 1);
	sb_str(&b, GLYPH_DEGREE " UP");
	int tw = gfx_text_width(t, txt), x = (x0 + x1 - tw) / 2;
	gfx_text(t, x, y, txt, C_GRN);
	head((x0 + x) / 2 + 3, y + t->h / 2, 256, 0, 6, C_GRN);
	head((x + tw + x1) / 2 + 3, y + t->h / 2, 256, 0, 6, C_GRN);
}

static void track_draw(void)
{
	const font_t *t = ui_layout.tiny, *s = ui_layout.small, *l = ui_layout.large;
	const radio_view_t *v = ui_view();
	static sky_t sky;	// the UI task's stack is small
	const radio_satellite_view_t *p = &sky.p;
	satellite_record_brief_t rec;
	char txt[28];
	sbuf_t b;
	int w = gfx_width();
	memset(&sky, 0, sizeof sky);
	bool on = ui_svc_satellite_view(&sky.p) && p->tracking.tracking;
	bool known = on && p->tracking.status != SATELLITE_TRACKING_UNAVAILABLE && p->tracking.status != SATELLITE_TRACKING_OFF;
	ui_svc_satellite_path(&sky.path);
	str_copy(txt, sizeof txt, "FM");
	if (v->ch.tx_tone.type == TONE_CTCSS) {
		sb_init(&b, txt, sizeof txt);
		sb_str(&b, "TONE ");
		sb_tone(&b, &v->ch.tx_tone);
	}
	char name[20] = "";
	bool arm = false;
	if (ui_svc_satellite_pass_summary((uint8_t)ui_frame()->arg, &rec)) {
		str_copy(name, sizeof name, rec.name);
		arm = (rec.flags & SATELLITE_RECORD_NEEDS_ARM) != 0;
	}
	ui_side_upper(name);
	int y = top(name, txt, C_GR) - 2;
	bool tx = v->state == RS_TX;
	sb_init(&b, txt, sizeof txt);
	sb_mhz(&b, tx ? v->ch.tx_hz : v->ch.rx_hz);
	gfx_text(l, 4, y, txt, tx ? C_RED : C_WH);
	uint32_t other = ((tx ? v->ch.rx_hz : v->ch.tx_hz) + 500u) / 1000u;
	right(t, w - 4, y + l->h / 2 - t->h, tx ? "RX" : "TX", C_GR);
	sb_init(&b, txt, sizeof txt);
	sb_u32(&b, other / 1000u, 1);
	sb_chr(&b, '.');
	sb_u32(&b, other % 1000u, 3);
	right(t, w - 4, y + l->h / 2, txt, C_GR);
	y += l->h;
	gfx_fill(0, y, w, s->h + 2, C_PN);
	if (!known) {
		gfx_text(s, 4, y + 1, on ? "NO POSITION OR TIME" : "NOT TRACKING", C_RED);
	} else {
		sb_init(&b, txt, sizeof txt);
		if (!p->valid) {
			sb_str(&b, "PREDICTING");
		} else {
			sb_str(&b, p->visible_now ? "SETS " : "RISES ");
			if (p->visible_now && !p->los_known)
				sb_str(&b, "--");
			else
				sb_span(&b, p->visible_now ? p->los_in_s : p->aos_in_s);
		}
		gfx_text(s, 4, y + 1, txt, p->visible_now ? C_GRN : C_WH);
		if (p->valid) {
			sb_init(&b, txt, sizeof txt);
			sb_str(&b, "TOP ");
			sb_u32(&b, p->maximum_elevation_tenths / 10u, 1);
			sb_str(&b, GLYPH_DEGREE);
			if (p->visible_now && p->maximum_in_s != 0) {
				sb_chr(&b, ' ');
				sb_span(&b, p->maximum_in_s);
			}
			right(t, w - 4, mid(y, s->h + 2, t), txt, C_GR);
		}
	}
	y += s->h + 4;
	if (known && p->valid) {
		sky_read(&sky);
		y = aim_draw(y, &sky) + 3;
		int foot = ui_layout.hint_y - t->h - 2, r = (foot - y - 2 * t->h - 1) / 2;
		r = r > 48 ? 48 : r;
		int cx = r + t->w + 4, cy = foot - t->h - r - 1, sx = cx + r + t->w + 14, sr = w - sx - t->w - 6;
		// Below DIRECTION the sky from above, below TILT the antenna from the side
		sr = cy + r - y - t->h - 3 < sr ? cy + r - y - t->h - 3 : sr;
		above_draw(cx, cy, r, &sky);
		side_draw(sx, cy + r, sr, &sky);
		pass_draw(foot, &sky);
	}
	sb_init(&b, txt, sizeof txt);
	sb_str(&b, arm ? "SQUELCH " : "P1/P2 SQUELCH ");
	sb_u32(&b, v->squelch, 1);
	sb_str(&b, arm ? "  HOLD OK: ARM" : "  BACK");
	bottom(txt);
}

static bool track_key(const input_event_t *ev)
{
	if (ev->action == ACT_BACK)
		return false;
	if (ev->action == ACT_SELECT && ev->gesture == GESTURE_LONG) {
		satellite_record_brief_t r;
		if (ui_svc_satellite_summary((uint8_t)ui_frame()->arg, &r) && (r.flags & SATELLITE_RECORD_NEEDS_ARM)) {
			ui_svc_satellite_arm();
			ui_toast("SENDING THE 74.4 TONE");
		}
		return true;
	}
	if (ev->action == ACT_ENC_STEP || ((ev->action == ACT_NAV_LEFT || ev->action == ACT_NAV_RIGHT) &&
					   (ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT)))
		radio_req_squelch(go(ev, true));
	ui_dirty();
	return true;
}

static void track_leave(void)
{
	(void)ui_svc_satellite_track(false, (uint8_t)ui_svc_satellite_selected());
}

const ui_scr_def_t ui_satellite_screen = {
	.name = "satellite", .prefix = TR_NONE, .hint = TR_NONE, .key = track_key, .draw = track_draw, .leave = track_leave,
};

// --- typing, on the two pages that set something ---

#define TEXT_MAX	8
static struct {
	bool on;
	uint8_t len, tap;		// tap: the key typed last + 1
	uint8_t tap_i;
	uint32_t tap_ms;
	char text[TEXT_MAX + 1];
} in;

static void in_stop(void) { memset(&in, 0, sizeof in); }

static void in_add(char c, uint8_t max)
{
	if (in.len < max) {
		in.text[in.len++] = c;
		in.text[in.len] = 0;
	}
}

static void in_letter(int d, uint8_t max)
{
	static const char *const keys[10] = { "", "", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ" };
	const char *set = keys[d];
	uint32_t now = hal_millis();
	if (set[0] == 0)
		return;
	if (in.tap == d + 1 && now - in.tap_ms < TAP_MS) {
		in.tap_i = (uint8_t)((in.tap_i + 1u) % strlen(set));
		in.text[in.len - 1u] = set[in.tap_i];
	} else {
		if (in.len >= max)
			return;
		in.tap_i = 0;
		in_add(set[0], max);
	}
	in.tap = (uint8_t)(d + 1);
	in.tap_ms = now;
}

// What was typed in a mask: every 0 is a digit, missing ones show as -
static void in_mask(sbuf_t *b, const char *mask)
{
	for (uint8_t i = 0; *mask != 0; mask++)
		sb_chr(b, *mask != '0' ? *mask : i < in.len ? in.text[i++] : '-');
}

// n digits from at, those not typed as 0
static uint32_t in_num(uint8_t at, uint8_t n)
{
	uint32_t v = 0;
	for (; n > 0; n--, at++)
		v = v * 10u + (at < in.len ? (uint32_t)(in.text[at] - '0') : 0u);
	return v;
}

// --- where I am ---

enum { P_LOC, P_LAT, P_LON, P_LAT_S, P_LON_S, P_ALT, P_GPS, P_COUNT };
static const char *const pos_label[P_COUNT] = { "LOCATOR", "LATITUDE", "LONGITUDE", "LAT " GLYPH_DEGREE " ' \"", "LON " GLYPH_DEGREE " ' \"",
						"ALTITUDE", "TAKE FROM GPS" };
static const uint8_t pos_max[P_COUNT] = { 6, 6, 7, 6, 7, 4, 0 };
static bool pos_flip;		// the other half of the world, while its degrees are typed

static bool lat_row(uint16_t f) { return f == P_LAT || f == P_LAT_S; }

static void pos_text(uint16_t f, bool typed, const ui_sat_observer_t *o, char *out, size_t len)
{
	sbuf_t b;
	sb_init(&b, out, len);
	int32_t v = lat_row(f) ? o->set_lat : o->set_lon;
	uint32_t a = size_of(v), s = (a + DEG / 7200) / (DEG / 3600);
	bool neg = (o->stored && v < 0) != (typed && pos_flip);
	if (typed && f != P_LOC && f != P_ALT) {
		in_mask(&b, f == P_LAT ? "00.0000" : f == P_LON ? "000.0000" : f == P_LAT_S ? "00 00 00" : "000 00 00");
	} else if (typed) {
		sb_str(&b, in.text);
		sb_chr(&b, '_');
		return;
	} else if (f == P_GPS) {
		sb_str(&b, o->src == POSITION_SRC_GPS ? "OK" : "NO FIX");
		return;
	} else if (!o->stored) {
		sb_str(&b, "--");
		return;
	} else if (f == P_LOC) {
		char loc[7];
		locator(loc, o->set_lat, o->set_lon);
		sb_str(&b, loc);
		return;
	} else if (f == P_ALT) {
		if (o->set_alt_m == INT16_MIN) {
			sb_str(&b, "--");
		} else {
			sb_i32(&b, o->set_alt_m);
			sb_str(&b, " M");
		}
		return;
	} else if (f == P_LAT || f == P_LON) {
		a = (a + 500u) / 1000u;
		sb_u32(&b, a / 10000u, 1);
		sb_chr(&b, '.');
		sb_u32(&b, a % 10000u, 4);
	} else {
		s = (uint32_t)(((uint64_t)a * 3600u + DEG / 2) / DEG);
		sb_u32(&b, s / 3600u, 1);
		sb_chr(&b, ' ');
		sb_2(&b, s / 60u % 60u, ' ');
		sb_2(&b, s % 60u, 0);
	}
	sb_chr(&b, ' ');
	sb_chr(&b, lat_row(f) ? (neg ? 'S' : 'N') : neg ? 'W' : 'E');
}

static void pos_draw(void)
{
	ui_sat_observer_t o;
	char t[24];
	ui_svc_sat_observer(&o);
	uint16_t f = ui_frame()->focus;
	int y = top("MY POSITION", o.src == POSITION_SRC_GPS ? "IN USE: GPS" : o.src != POSITION_SRC_NONE ? "IN USE: STORED" : "NOT SET",
		    o.src != POSITION_SRC_NONE ? C_GR : C_RED);
	int h = ui_layout.small->h + 12;
	for (uint16_t i = 0; i < P_COUNT; i++, y += h) {
		pos_text(i, in.on && i == f, &o, t, sizeof t);
		row(y, h, pos_label[i], t, i == f, C_WH);
	}
	gfx_text(ui_layout.tiny, 4, y + 3, "USED WITHOUT GPS RECEPTION", C_GR);
	bottom(in.on ? (f >= P_LAT && f <= P_LON_S ? (lat_row(f) ? "OK DONE  # N/S" : "OK DONE  # E/W") : "OK DONE  BACK DELETES") :
	       f == P_GPS ? "OK TAKES IT  BACK" : "TYPE IT  BACK");
}

static void pos_commit(void)
{
	ui_sat_observer_t o;
	uint16_t f = ui_frame()->focus;
	ui_svc_sat_observer(&o);
	int32_t lat = o.set_lat, lon = o.set_lon;
	int16_t alt = o.set_alt_m;
	bool ok = true;
	if (f == P_LOC) {
		ok = from_locator(in.text, in.len, &lat, &lon);
	} else if (f == P_ALT) {
		alt = in.len == 0 ? INT16_MIN : (int16_t)in_num((uint8_t)0, in.len);
	} else if (in.len != 0 || pos_flip) {
		bool la = lat_row(f), neg = (o.stored && (la ? lat : lon) < 0) != pos_flip;
		uint8_t d = la ? 2 : 3;
		uint32_t a = size_of(la ? lat : lon);
		if (in.len != 0 && (f == P_LAT || f == P_LON)) {
			a = in_num(0, d) * (uint32_t)DEG + in_num(d, 4) * 1000u;
		} else if (in.len != 0) {
			uint32_t m = in_num(d, 2), s = in_num((uint8_t)(d + 2u), 2);
			ok = m < 60u && s < 60u;
			a = in_num(0, d) * (uint32_t)DEG + (uint32_t)(((uint64_t)(m * 60u + s) * DEG + 1800u) / 3600u);
		}
		ok = ok && in_num(0, d) <= (la ? 90u : 180u) && a <= (la ? 900000000u : 1800000000u);
		if (ok)
			*(la ? &lat : &lon) = neg ? -(int32_t)a : (int32_t)a;
	}
	in_stop();
	pos_flip = false;
	if (!ok) {
		ui_toast(f == P_LOC ? "LOCATOR LIKE JN67 OR JN67AB" : "NOT A VALID VALUE");
		return;
	}
	if (lat != o.set_lat || lon != o.set_lon || alt != o.set_alt_m)
		ui_svc_sat_position_set(lat, lon, alt);
}

static bool pos_key(const input_event_t *ev)
{
	ui_frame_t *fr = ui_frame();
	int dir = go(ev, true);
	ui_dirty();
	if (dir != 0) {
		if (in.on)
			pos_commit();
		focus_by(dir, P_COUNT);
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return ev->action != ACT_BACK;
	uint8_t max = pos_max[fr->focus];
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9 && max != 0) {
		int d = ev->action - ACT_DIGIT_0;
		if (!in.on) {
			in_stop();
			in.on = true;
		}
		// In a locator letters and digits take turns; a letter's key again within a second is its next letter
		bool again = in.tap == d + 1 && hal_millis() - in.tap_ms < TAP_MS;
		if (fr->focus == P_LOC && (again || in.len / 2u != 1u)) {
			in_letter(d, max);
		} else {
			in.tap = 0;
			in_add((char)('0' + d), max);
		}
		return true;
	}
	switch (ev->action) {
	case ACT_SELECT:
		if (in.on) {
			pos_commit();
		} else if (fr->focus == P_GPS) {
			ui_sat_observer_t o;
			ui_svc_sat_observer(&o);
			if (o.src != POSITION_SRC_GPS) {
				ui_toast("GPS HAS NO FIX");
			} else {
				ui_svc_sat_position_set(o.lat, o.lon, o.set_alt_m);
				ui_toast("POSITION STORED");
			}
		}
		return true;
	case ACT_CONTEXT:
		if (fr->focus >= P_LAT && fr->focus <= P_LON_S) {
			if (!in.on) {
				in_stop();
				pos_flip = true;
				pos_commit();		// the stored value's sign
			} else {
				pos_flip = !pos_flip;
			}
		}
		return true;
	case ACT_BACK:
		if (!in.on)
			return false;
		in.tap = 0;
		if (in.len > 0)
			in.text[--in.len] = 0;
		if (in.len == 0) {
			in_stop();
			pos_flip = false;
		}
		return true;
	default:
		return true;
	}
}

static void set_enter(void)
{
	in_stop();
	pos_flip = false;
}

const ui_scr_def_t ui_side_sat_pos_screen = {
	.name = "satellite-position", .prefix = TR_NONE, .hint = TR_NONE, .key = pos_key, .draw = pos_draw, .enter = set_enter,
};

// --- what time it is ---

static uint32_t day_set;	// the date typed before there is a time: days since 1970

static uint32_t days_from(uint32_t d, uint32_t m, uint32_t y)	// 0: no such day
{
	static const uint8_t len[12] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	if (y < 2026u || y > 2037u || m < 1u || m > 12u || d < 1u || d > len[m - 1u] || (m == 2u && d == 29u && y % 4u != 0u))
		return 0;
	uint32_t yy = m <= 2u ? y - 1u : y, mm = m <= 2u ? m + 9u : m - 3u;
	return 365u * yy + yy / 4u - yy / 100u + yy / 400u + (153u * mm + 2u) / 5u + d - 1u - 719468u;
}

static void sb_date(sbuf_t *b, uint32_t days)
{
	uint32_t z = days + 719468u, era = z / 146097u, doe = z - era * 146097u;
	uint32_t yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u, doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
	uint32_t mp = (5u * doy + 2u) / 153u, m = mp < 10u ? mp + 3u : mp - 9u;
	sb_2(b, doy - (153u * mp + 2u) / 5u + 1u, '.');
	sb_2(b, m, '.');
	sb_u32(b, yoe + era * 400u + (m <= 2u ? 1u : 0u), 4);
}

static void utc_draw(void)
{
	static const char *const from[] = { "NOT SET", "CLOCK KEPT", "SET", "FROM GPS" };
	const font_t *t = ui_layout.tiny;
	ui_sat_observer_t o;
	char val[24];
	sbuf_t b;
	uint16_t f = ui_frame()->focus;
	ui_svc_sat_observer(&o);
	bool have = o.clock != POSITION_CLOCK_NONE;
	int y = top("DATE AND TIME", from[o.clock & 3u], have ? C_GR : C_RED), h = ui_layout.small->h + 12;
	sb_init(&b, val, sizeof val);
	if (in.on && f == 0)
		in_mask(&b, "00.00.0000");
	else if (have || day_set != 0)
		sb_date(&b, have ? o.utc_s / 86400u : day_set);
	else
		sb_str(&b, "DD.MM.YYYY");
	row(y, h, "DATE", val, f == 0, C_WH);
	sb_init(&b, val, sizeof val);
	if (in.on && f == 1)
		in_mask(&b, "00:00:00");
	else if (have)
		sb_clock(&b, o.utc_s, true);
	else
		sb_str(&b, "HH:MM:SS");
	row(y + h, h, "UTC", val, f == 1, C_WH);
	y += 2 * h + 6;
	gfx_text(t, 4, y, "UTC, NOT YOUR LOCAL TIME.", C_WH);
	gfx_text(t, 4, y + t->h + 4, "OK SETS IT, TO THE SECOND.", C_GR);
	gfx_text(t, 4, y + 2 * (t->h + 4), "GPS AND USB SET IT TOO.", C_GR);
	bottom(in.on ? "OK SETS  BACK DELETES" : f == 1 && have ? "TYPE IT  P1/P2 1 SECOND" : "TYPE IT  BACK");
}

static void utc_commit(void)
{
	ui_sat_observer_t o;
	ui_svc_sat_observer(&o);
	bool have = o.clock != POSITION_CLOCK_NONE, date = ui_frame()->focus == 0, ok = in.len != 0;
	if (ok && date) {
		uint32_t y = in.len == 6u ? 2000u + in_num(4, 2) : in_num(4, 4);	// 20.12.26 too
		uint32_t d = in.len == 6u || in.len == 8u ? days_from(in_num(0, 2), in_num(2, 2), y) : 0;
		ok = d != 0;
		if (ok && have)
			ui_svc_sat_clock_set(d * 86400u + o.utc_s % 86400u);
		else if (ok)
			day_set = d;
		if (ok)
			ui_frame()->focus = 1;
	} else if (ok) {
		uint32_t h = in_num(0, 2), m = in_num(2, 2), s = in_num(4, 2);
		ok = in.len >= 4u && h < 24u && m < 60u && s < 60u;
		if (ok && !have && day_set == 0)
			ui_toast("THE DATE FIRST");
		else if (ok)
			ui_svc_sat_clock_set((have ? o.utc_s / 86400u : day_set) * 86400u + h * 3600u + m * 60u + s);
	}
	if (!ok && in.len != 0)
		ui_toast(date ? "NO SUCH DATE" : "NO SUCH TIME");
	in_stop();
}

static bool utc_key(const input_event_t *ev)
{
	ui_frame_t *fr = ui_frame();
	ui_dirty();
	int dir = go(ev, false);
	if (ev->action == ACT_ENC_STEP || dir != 0) {
		if (in.on)
			in_stop();
		focus_by(dir, 2);
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return ev->action != ACT_BACK;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (!in.on) {
			in_stop();
			in.on = true;
		}
		in_add((char)('0' + (ev->action - ACT_DIGIT_0)), fr->focus == 0 ? 8 : 6);
		return true;
	}
	if (ev->action == ACT_SELECT && in.on) {
		utc_commit();
	} else if (ev->action == ACT_BACK) {
		if (!in.on)
			return false;
		if (in.len > 0)
			in.text[--in.len] = 0;
		in.on = in.len != 0;
	} else if ((ev->action == ACT_NAV_LEFT || ev->action == ACT_NAV_RIGHT) && !in.on && fr->focus == 1) {
		ui_sat_observer_t o;
		ui_svc_sat_observer(&o);
		if (o.clock != POSITION_CLOCK_NONE)
			ui_svc_sat_clock_set(ev->action == ACT_NAV_LEFT ? o.utc_s - 1u : o.utc_s + 1u);
	}
	return true;
}

const ui_scr_def_t ui_side_sat_utc_screen = {
	.name = "satellite-utc", .prefix = TR_NONE, .hint = TR_NONE, .key = utc_key, .draw = utc_draw, .enter = set_enter,
};
#endif
