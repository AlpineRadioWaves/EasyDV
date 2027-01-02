// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2027 OE4JHW (EasyDV)
// EasyDV: SSTV (TOOLS). Receiving: the picture comes in row by row (core/aprs/sstv.c) and goes straight onto the
// display in full colour (hal_display_t.write_span), the frame buffer kept off its rows (gfx_keep_rows): the 16
// colours of the frame buffer would not do, and a whole picture does not fit in the RAM. * the mode (AUTO: the VIS
// code decides), OK stops / waits for the next, # sending. Sending: a test card with the call sign, locator and date
// over colour bars, drawn in the frame buffer and read back from it line by line for the generator; OK keys the
// radio (as PTT) and sends, * the mode.
#include "config.h"
#include "ui_nav.h"
#if UI_SSTV
#include <string.h>
#include "ui_side.h"
#include "ui_svc.h"
#include "ui_app.h"
#include "ui_screens.h"
#include "fmt.h"
#include "gfx.h"
#include "hal_time.h"
#include "board.h"
#include "radio/radio.h"
#include "aprs/sstv.h"

#define C_OR	(side_colors->accent)
#define C_AM	(side_colors->soft)
#define C_PN	(side_colors->panel)
#define C_WH	(side_colors->text)
#define C_GR	(side_colors->gray)
#define C_BK	(side_colors->bg)
#define C_GRN	(side_colors->green)
#define C_CARD	RGB565(0x14, 0x1E, 0x3C)

enum { TX_IDLE, TX_KEYING, TX_SENDING };

static uint8_t rx_mode = SSTV_AUTO, tx_mode = SSTV_ROBOT36;
static int pic_y = -1;			// the picture's first display row, -1 not drawn yet
static bool on_lcd;			// a picture (or part of one) is on the display
static uint32_t seen;			// sstv_status_t.pictures we have shown
static uint8_t last_mode;
static uint32_t last_ms;		// when the last picture ended, 0 none
static uint32_t last_pic;		// and which one
static uint8_t tx_state;
static uint32_t tx_ms;
static uint32_t drawn_ms;

static void right(const font_t *f, int x1, int y, const char *s, color_t c) { gfx_text(f, x1 - gfx_text_width(f, s), y, s, c); }

static void centered(const font_t *f, int y, const char *s, color_t c)
{
	gfx_text(f, (gfx_width() - gfx_text_width(f, s)) / 2, y, s, c);
}

static int top(const char *title, const char *info)
{
	const font_t *f = ui_layout.tiny;
	const radio_view_t *v = ui_view();
	gfx_clear(C_BK);
	gfx_reserve(C_CARD);
	ui_side_strip(v, v->state, "SSTV", ui_layout.strip_h);
	int y = ui_layout.strip_h + 3;
	gfx_text(f, 4, y, title, C_OR);
	right(f, gfx_width() - 4, y, info, C_GR);
	return y + f->h + 3;
}

static void bottom(const char *hint)
{
	ui_draw_bottom(&ui_st, hint);
	ui_draw_banner(&ui_st);
}


static void row(int y, const char *l, const char *val)
{
	const font_t *f = ui_layout.tiny;
	gfx_text(f, 6, y, l, C_GR);
	right(f, gfx_width() - 6, y, val, C_WH);
}

static void level_bar(int y, uint8_t pct)
{
	const font_t *f = ui_layout.tiny;
	int x0 = 6 + gfx_text_width(f, "AUDIO") + 10, w = gfx_width() - 6 - x0, h = f->h - 4;
	gfx_text(f, 6, y, "AUDIO", C_GR);
	gfx_rect(x0, y + 2, w, h, C_GR);
	gfx_fill(x0 + 2, y + 4, (w - 4) * pct / 100, h - 4, C_GRN);
}

static void span_black(void)
{
	const hal_display_t *d = board.display;
	static const uint16_t zero[SSTV_W];
	if (d == NULL || d->write_span == NULL || pic_y < 0)
		return;
	for (uint16_t y = 0; y < SSTV_H; y++)
		d->write_span(zero, d->inset_left, (uint16_t)(d->inset_top + pic_y + y), SSTV_W);
}

// --- receiving ---

static void rx_draw(void)
{
	sstv_status_t st;
	sstv_status(&st);
	char title[20], info[20], txt[32];
	sbuf_t b;
	sb_init(&b, info, sizeof info);
	if (st.state == SSTV_RX) {
		sb_str(&b, "LINE ");
		sb_u32(&b, st.line, 1);
		sb_chr(&b, '/');
		sb_u32(&b, st.lines, 1);
	} else if (on_lcd) {
		sb_str(&b, st.state == SSTV_DONE ? "DONE" : "STOPPED");
	} else {
		sb_str(&b, "WAITING");
	}
	sb_init(&b, title, sizeof title);
	sb_str(&b, st.state == SSTV_RX || on_lcd ? sstv_mode_name(st.mode) : sstv_mode_name(rx_mode));
	int y = top(title, info);
	pic_y = y;
	const font_t *t = ui_layout.tiny, *s = ui_layout.small;
	if (!on_lcd) {
		gfx_fill(0, y, gfx_width(), SSTV_H, C_PN);
		centered(s, y + SSTV_H / 2 - s->h - 10, "WAITING FOR A", C_WH);
		centered(s, y + SSTV_H / 2 - 6, "PICTURE", C_WH);
		centered(t, y + SSTV_H / 2 + s->h + 2, rx_mode == SSTV_AUTO ? "ROBOT 36 . MARTIN M1" : sstv_mode_name(rx_mode), C_GR);
		if (rx_mode == SSTV_AUTO)
			centered(t, y + SSTV_H / 2 + s->h + t->h + 4, "SCOTTIE S1 . PD120", C_GR);
	}
	y += SSTV_H + 4;
	level_bar(y, st.level);
	y += t->h + 4;
	if (st.state == SSTV_RX || on_lcd) {
		sb_init(&b, txt, sizeof txt);
		if (st.vis) {
			sb_str(&b, "VIS ");
			sb_u32(&b, sstv_mode_vis(st.mode), 1);
		} else {
			sb_str(&b, "NO VIS: BY THE SYNC");
		}
		row(y, "SIGNAL", txt);
		y += t->h + 3;
		sb_init(&b, txt, sizeof txt);
		sb_mmss(&b, (st.state == SSTV_RX ? st.ms : sstv_mode_ms(st.mode)) / 1000u);
		sb_str(&b, " OF ");
		sb_mmss(&b, (sstv_mode_ms(st.mode)) / 1000u);
		row(y, "TIME", txt);
	} else {
		sb_init(&b, txt, sizeof txt);
		if (last_ms) {
			sb_str(&b, sstv_mode_name(last_mode));
			sb_str(&b, "  ");
			char age[16];
			ui_sb_age(age, sizeof age, ui_st.now_ms - last_ms);
			for (char *c = age; *c; c++)
				if (*c >= 'a' && *c <= 'z')
					*c = (char)(*c - 'a' + 'A');
			sb_str(&b, age);
		} else {
			sb_str(&b, "NONE YET");
		}
		row(y, "LAST", txt);
		y += t->h + 3;
		row(y, "ON", "THE VFO / CHANNEL");
	}
	bottom(st.state == SSTV_RX ? "OK STOP  * MODE  BACK" : on_lcd ? "OK CLEAR  # SEND  BACK" : "* MODE  # SEND  BACK");
}

static void drop_picture(void)
{
	on_lcd = false;
	gfx_keep_rows(0, 0);
	ui_dirty();
}

static bool rx_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT;
	sstv_status_t st;
	sstv_status(&st);
	switch (ev->action) {
	case ACT_QUICK:
		rx_mode = (uint8_t)((rx_mode + 1u) % SSTV_MODE_COUNT);
		sstv_rx_on(true, rx_mode);
		ui_dirty();
		return true;
	case ACT_CONTEXT:
		ui_push(SCR_SSTV_TX, 0);
		return true;
	case ACT_SELECT:
		if (st.state == SSTV_RX) {
			sstv_rx_again();		// stopped: what came in stays
		} else if (on_lcd) {
			drop_picture();
		}
		ui_dirty();
		return true;
	default:
		return false;
	}
}

static void rx_enter(void)
{
	sstv_status_t st;
	sstv_status(&st);
	sstv_rx_on(true, rx_mode);
	sstv_status(&st);
	seen = st.pictures;
	on_lcd = false;
	pic_y = -1;
}

static void rx_leave(void)
{
	sstv_rx_on(false, rx_mode);
	on_lcd = false;
	gfx_keep_rows(0, 0);
}

const ui_scr_def_t ui_sstv_screen = {
	.name = "sstv", .prefix = TR_NONE, .hint = TR_NONE, .key = rx_key, .draw = rx_draw, .enter = rx_enter,
	.leave = rx_leave,
};

// --- sending ---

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

// "2027-01-01 19:25" of Unix seconds
static void sb_date(sbuf_t *b, uint32_t t)
{
	uint32_t days = t / 86400u, s = t % 86400u;
	int32_t z = (int32_t)days + 719468, era = z / 146097;
	uint32_t doe = (uint32_t)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
	uint32_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, y = yoe + (uint32_t)era * 400u + (m <= 2);
	sb_u32(b, y, 4);
	sb_chr(b, '-');
	sb_u32(b, m, 2);
	sb_chr(b, '-');
	sb_u32(b, d, 2);
	sb_chr(b, ' ');
	sb_u32(b, s / 3600u, 2);
	sb_chr(b, ':');
	sb_u32(b, s / 60u % 60u, 2);
	sb_str(b, " UTC");
}

// The card's colour bars: more colours than the frame buffer's 16, so they go onto the panel straight (bars_on) and are
// sent as computed, not read back
#define BAR_H	(SSTV_H / 4u)
static const color_t bars[8] = { 0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000 };
static bool bars_on;

static void bars_show(void)
{
	const hal_display_t *d = board.display;
	if (bars_on || pic_y < 0 || d == NULL || d->write_span == NULL)
		return;
	uint16_t px[SSTV_W];
	for (uint16_t x = 0; x < SSTV_W; x++)
		px[x] = bars[x * 8u / SSTV_W];
	for (uint16_t y = SSTV_H - BAR_H; y < SSTV_H; y++)
		d->write_span(px, d->inset_left, (uint16_t)(d->inset_top + pic_y + y), SSTV_W);
	gfx_keep_rows(pic_y + (int)(SSTV_H - BAR_H), pic_y + (int)SSTV_H);
	bars_on = true;
}

static void card(int y)
{
	int w = gfx_width();
	gfx_fill(0, y, w, SSTV_H - BAR_H, C_CARD);
	gfx_fill(0, y + SSTV_H - BAR_H, w, BAR_H, C_BK);	// (the bars go there straight)
	char call[17], txt[24];
	ui_svc_name_get(UI_NAME_RADIO, call);
	for (char *c = call; *c; c++)
		if (*c == ' ')
			*c = 0;		// the first word: the call sign, as APRS takes it
	const font_t *big = ui_layout.large ? ui_layout.large : ui_layout.small, *s = ui_layout.small, *t = ui_layout.tiny;
	int ty = y + 10;
	centered(big, ty, call[0] ? call : "NO CALL SIGN", C_WH);
	ty += big->h + 6;
	ui_sat_observer_t o;
	ui_svc_sat_observer(&o);
	if (o.src) {
		char loc[7];
		locator(loc, o.lat, o.lon);
		centered(s, ty, loc, C_OR);
		ty += s->h + 4;
	}
	if (o.clock && o.utc_s) {
		sbuf_t b;
		sb_init(&b, txt, sizeof txt);
		sb_date(&b, o.utc_s);
		centered(t, ty, txt, C_GR);
	}
}

static void tx_draw(void)
{
	char title[24], info[16], txt[32];
	sbuf_t b;
	uint32_t total = sstv_mode_ms(tx_mode);
	sb_init(&b, title, sizeof title);
	sb_str(&b, "SEND: ");
	sb_str(&b, sstv_mode_name(tx_mode));
	sb_init(&b, info, sizeof info);
	sb_mmss(&b, (tx_state == TX_SENDING ? sstv_tx_ms() : total) / 1000u);
	int y = top(title, info);
	pic_y = y;
	card(y);
	y += SSTV_H + 6;
	const font_t *t = ui_layout.tiny;
	row(y, "PICTURE", "TEST CARD");
	y += t->h + 3;
	sb_init(&b, txt, sizeof txt);
	if (tx_state == TX_SENDING) {
		sb_mmss(&b, (sstv_tx_ms()) / 1000u);
		sb_str(&b, " OF ");
	}
	sb_mmss(&b, (total) / 1000u);
	row(y, tx_state == TX_SENDING ? "SENT" : "LENGTH", txt);
	y += t->h + 3;
	row(y, "ON", "THE VFO / CHANNEL");
	bottom(tx_state == TX_IDLE ? "OK SEND  * MODE  BACK" : "OK STOP  BACK");
}

static uint16_t tx_rgb(uint16_t x, uint16_t y)
{
	uint16_t lines = sstv_mode_lines(tx_mode);
	uint32_t py = (uint32_t)y * SSTV_H / lines;
	if (py >= SSTV_H - BAR_H)
		return bars[x * 8u / SSTV_TX_W];
	return gfx_get_pixel((int)(x * SSTV_W / SSTV_TX_W), pic_y + (int)py);
}

static void tx_stop(bool say)
{
	if (tx_state == TX_SENDING && board.afsk != NULL && board.afsk->tx_stop != NULL)
		board.afsk->tx_stop();
	sstv_tx_end();
	if (tx_state != TX_IDLE)
		radio_req_ptt(false);
	tx_state = TX_IDLE;
	if (say)
		ui_toast("STOPPED");
	ui_dirty();
}

static bool tx_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT;
	switch (ev->action) {
	case ACT_QUICK:
		if (tx_state == TX_IDLE) {
			tx_mode = (uint8_t)(tx_mode % (SSTV_MODE_COUNT - 1u) + 1u);
			ui_dirty();
		}
		return true;
	case ACT_CONTEXT:
		return true;
	case ACT_SELECT:
		if (tx_state != TX_IDLE) {
			tx_stop(true);
			return true;
		}
		if (board.afsk == NULL || board.afsk->tx_pcm == NULL || pic_y < 0 || !sstv_tx_begin(tx_mode)) {
			ui_toast("NOT POSSIBLE HERE");
			return true;
		}
		for (int u; (u = sstv_tx_need()) >= 0;)
			sstv_tx_fill((uint16_t)u, tx_rgb);
		radio_req_ptt(true);
		tx_state = TX_KEYING;
		tx_ms = hal_millis();
		ui_dirty();
		return true;
	default:
		return false;
	}
}

static void tx_enter(void)
{
	sstv_rx_on(false, rx_mode);
	on_lcd = false;
	gfx_keep_rows(0, 0);
	tx_state = TX_IDLE;
	pic_y = -1;
	bars_on = false;
}

static void tx_leave(void)
{
	if (tx_state != TX_IDLE)
		tx_stop(false);
	bars_on = false;
	gfx_keep_rows(0, 0);
}

const ui_scr_def_t ui_sstv_tx_screen = {
	.name = "sstv send", .prefix = TR_NONE, .hint = TR_NONE, .key = tx_key, .draw = tx_draw, .enter = tx_enter,
	.leave = tx_leave,
};

static void tx_tick(uint32_t now)
{
	const radio_view_t *v = ui_view();
	if (tx_state == TX_KEYING) {
		if (v->state == RS_TX && now - tx_ms >= 400u) {
			if (board.afsk->tx_pcm(sstv_tx_pull, 50)) {
				tx_state = TX_SENDING;
			} else {
				tx_stop(false);
				ui_toast("NOT SENT");
			}
		} else if (now - tx_ms >= 3000u) {
			tx_stop(false);
			ui_toast("NO TX: CHECK THE CHANNEL");
		}
		return;
	}
	if (tx_state != TX_SENDING)
		return;
	for (int u; (u = sstv_tx_need()) >= 0;)
		sstv_tx_fill((uint16_t)u, tx_rgb);
	if (v->state != RS_TX) {
		tx_stop(true);			// PTT, the time-out timer
		return;
	}
	if (!sstv_tx_running() && !board.afsk->tx_busy()) {
		tx_stop(false);
		ui_toast("SENT");
	}
}

// Every UI tick: rows of the picture onto the display, and the transmission fed
void ui_sstv_tick(void)
{
	uint8_t scr = ui_frame()->scr;
	uint32_t now = hal_millis();
	if (scr == SCR_SSTV_TX) {
		bars_show();
		tx_tick(now);
	} else if (scr == SCR_SSTV) {
		if (!sstv_rx_wanted()) {
			sstv_rx_on(true, rx_mode);	// back from sending
			bars_on = false;
			gfx_keep_rows(0, 0);
		}
		sstv_status_t st;
		sstv_status(&st);
		if (st.pictures != seen && pic_y >= 0) {	// a new picture begins: its place black, ours
			seen = st.pictures;
			on_lcd = true;
			span_black();
			gfx_keep_rows(pic_y, pic_y + (int)SSTV_H);
			ui_dirty();
		}
		if (st.state == SSTV_DONE && on_lcd && last_pic != st.pictures) {
			last_pic = st.pictures;
			last_mode = st.mode;
			last_ms = now ? now : 1;
		}
		const hal_display_t *d = board.display;
		uint16_t y, px[SSTV_W];
		while (sstv_row_take(&y, px))
			if (on_lcd && d != NULL && d->write_span != NULL)
				d->write_span(px, d->inset_left, (uint16_t)(d->inset_top + pic_y + y), SSTV_W);
	} else {
		return;
	}
	if (now - drawn_ms >= 500u) {
		drawn_ms = now;
		ui_dirty();
	}
}
#endif
