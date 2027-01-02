// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2027 OE4JHW (EasyDV)
// EasyDV: SSTV receive and send (sstv.h). Times are kept in samples at 8 kHz times 256 (Q8): the modes' lines are
// not whole samples long, and a picture would slant without the fraction.
#include "sstv.h"
#if SSTV_ON
#include <string.h>

// One part of a line: a tone or a colour channel
enum { SEG_SYNC, SEG_PORCH, SEG_SEP, SEG_CH0, SEG_CH1, SEG_CH2, SEG_CH3 };
enum { COL_GBR, COL_ROBOT, COL_PD };
#define MAX_SEG 8u

typedef struct {
	uint8_t type;
	uint32_t us;
} seg_t;

typedef struct {
	const char *name;
	uint8_t vis;
	uint8_t col;
	uint16_t lines;
	uint8_t per_unit;	// lines sent as one (PD120: 2)
	uint32_t start_us;	// after the VIS header: Scottie's first sync
	uint8_t nseg;
	seg_t seg[MAX_SEG];
} mode_def_t;

static const mode_def_t modes[SSTV_MODE_COUNT] = {
	[SSTV_AUTO] = { .name = "AUTO" },
	[SSTV_ROBOT36] = { "ROBOT 36", 8, COL_ROBOT, 240, 1, 0, 6,
		{ { SEG_SYNC, 9000 }, { SEG_PORCH, 3000 }, { SEG_CH0, 88000 }, { SEG_SEP, 4500 }, { SEG_PORCH, 1500 },
		  { SEG_CH1, 44000 } } },
	[SSTV_MARTIN1] = { "MARTIN M1", 44, COL_GBR, 256, 1, 0, 8,
		{ { SEG_SYNC, 4862 }, { SEG_PORCH, 572 }, { SEG_CH0, 146432 }, { SEG_PORCH, 572 }, { SEG_CH1, 146432 },
		  { SEG_PORCH, 572 }, { SEG_CH2, 146432 }, { SEG_PORCH, 572 } } },
	[SSTV_SCOTTIE1] = { "SCOTTIE S1", 60, COL_GBR, 256, 1, 9000, 7,
		{ { SEG_PORCH, 1500 }, { SEG_CH0, 138240 }, { SEG_PORCH, 1500 }, { SEG_CH1, 138240 }, { SEG_SYNC, 9000 },
		  { SEG_PORCH, 1500 }, { SEG_CH2, 138240 } } },
	[SSTV_PD120] = { "PD120", 95, COL_PD, 496, 2, 0, 6,
		{ { SEG_SYNC, 20000 }, { SEG_PORCH, 2080 }, { SEG_CH0, 121600 }, { SEG_CH1, 121600 }, { SEG_CH2, 121600 },
		  { SEG_CH3, 121600 } } },
};

#define HDR_US		910000u		// leader, break, leader, start bit, 7 bits, parity, stop
#define US_Q8(us)	((int64_t)(us) * 256 / 125)	// microseconds to samples Q8 (8 kHz: 125 us each)

static uint32_t line_us(const mode_def_t *m)
{
	uint32_t t = 0;
	for (uint8_t i = 0; i < m->nseg; i++)
		t += m->seg[i].us;
	return t;
}

const char *sstv_mode_name(uint8_t mode) { return mode < SSTV_MODE_COUNT ? modes[mode].name : ""; }
uint8_t sstv_mode_vis(uint8_t mode) { return mode < SSTV_MODE_COUNT ? modes[mode].vis : 0; }
uint16_t sstv_mode_lines(uint8_t mode) { return mode < SSTV_MODE_COUNT ? modes[mode].lines : 0; }

uint16_t sstv_mode_units(uint8_t mode)
{
	return mode < SSTV_MODE_COUNT && modes[mode].per_unit ? (uint16_t)(modes[mode].lines / modes[mode].per_unit) : 0;
}

uint32_t sstv_mode_ms(uint8_t mode)
{
	if (mode == SSTV_AUTO || mode >= SSTV_MODE_COUNT)
		return 0;
	const mode_def_t *m = &modes[mode];
	return (uint32_t)(((uint64_t)HDR_US + m->start_us + (uint64_t)line_us(m) * sstv_mode_units(mode)) / 1000u);
}

// sin in Q15, a quarter wave of 64 steps used four ways
static const int16_t sin_q[65] = {
	0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793, 12539, 13279,
	14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594, 23170, 23731,
	24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956, 30273, 30571,
	30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757, 32767
};

static int32_t sin256(uint8_t p)
{
	uint8_t q = p & 63u;
	switch (p >> 6) {
	case 0: return sin_q[q];
	case 1: return sin_q[64 - q];
	case 2: return -sin_q[q];
	default: return -sin_q[64 - q];
	}
}

#define PHASE_STEP(hz)	((uint32_t)((hz) * 536871u))	// 2^32 / 8000 per Hz

// BT.601 as MMSSTV has it: luminance 16..235, colour difference 16..240
static uint8_t clamp8(int32_t v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
	return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

static uint16_t yuv565(uint8_t y, uint8_t ry, uint8_t by)
{
	int32_t yy = 298082 * ((int32_t)y - 16), cr = (int32_t)ry - 128, cb = (int32_t)by - 128;
	return rgb565(clamp8((yy + 408583 * cr) / 256000), clamp8((yy - 100291 * cb - 208120 * cr) / 256000),
		      clamp8((yy + 516411 * cb) / 256000));
}

// ===================================================================================== receive

#define SYNC_HZ_MAX	1350	// below: a sync pulse (1200 Hz)
#define DELAY_Q8	640	// the discriminator's averages: 2.5 samples late
#define BIN		80u	// the VIS search's 10 ms bins
#define HIST		64u

typedef struct {
	// the discriminator
	uint32_t ph;
	int32_t i4[4], q4[4], si4, sq4;
	int32_t i3[3], q3[3], si3, sq3;
	uint8_t k4, k3;
	int32_t pi, pq;
	int32_t env;
	// the VIS search
	int32_t bin_sum;
	uint16_t bin_n;
	uint8_t hist[HIST], hist_head, hist_fill;
	// the picture
	uint8_t state, mode;
	bool vis;
	uint32_t n;			// samples fed
	int64_t line0_q8;		// the current unit's start
	uint16_t unit;
	uint32_t start_n;
	uint32_t run;			// samples below SYNC_HZ_MAX in a row (smoothed: noise doesn't split a pulse)
	int32_t fs[8], fsum;		// the last 8 frequencies, for that
	uint8_t fk;
	int64_t adj_q8;			// the sender's clock: what its units are longer than ours
	int8_t cur_c;
	int16_t cur_px;
	uint16_t acc, cnt;
	uint32_t pictures;
} rx_t;

static rx_t rx;
// Receiving and sending never at once on the radio: their buffers share the RAM there (the host's tests and simulator
// send into their own receiver)
#if defined(__csky__)
#define SHARE	union
#else
#define SHARE	struct
#endif
static SHARE {
	struct {
		uint8_t ch[4][SSTV_W];		// the line's colours as they come in
		uint16_t rows[2][SSTV_W];	// rows for the display
	} r;
	uint8_t slot[2][4][SSTV_TX_W];		// the units being sent and next
} buf;
// The sender
static struct {
	volatile bool running;
	uint8_t mode;
	uint32_t n;
	uint32_t ph;
	int64_t hdr_q8;
	uint16_t units;
	volatile uint16_t unit;		// the one being sent
	volatile uint16_t filled;	// the next one to fill
	uint16_t slot_unit[2];
} tx;
#define RX_CH	buf.r.ch
#define rows	buf.r.rows
static volatile bool rx_want, rx_reset;
static volatile uint8_t rx_mode;
static uint16_t row_y[2];
static volatile uint8_t row_head, row_tail;	// written head (radio task), read tail (UI)

void sstv_rx_on(bool on, uint8_t mode)
{
	rx_mode = mode < SSTV_MODE_COUNT ? mode : SSTV_AUTO;
	if (on && !rx_want)
		rx_reset = true;
	rx_want = on;
}

bool sstv_rx_wanted(void) { return rx_want; }
void sstv_rx_again(void) { rx_reset = true; }

static void to_wait(void)
{
	rx.state = SSTV_WAIT;
	rx.hist_fill = 0;
	rx.bin_n = 0;
	rx.bin_sum = 0;
	rx.run = 0;
}

// Frequency of the sample, Hz (the discriminator: mixed down from 1900 Hz, two short averages, the phase step)
static int32_t demod(int16_t s)
{
	int32_t c = sin256((uint8_t)((rx.ph + 0x40000000u) >> 24)), sn = sin256((uint8_t)(rx.ph >> 24));
	rx.ph += PHASE_STEP(1900u);
	int32_t i = (s * c) >> 15, q = -(s * sn) >> 15;
	rx.si4 += i - rx.i4[rx.k4];
	rx.sq4 += q - rx.q4[rx.k4];
	rx.i4[rx.k4] = i;
	rx.q4[rx.k4] = q;
	rx.k4 = (uint8_t)((rx.k4 + 1u) & 3u);
	rx.si3 += rx.si4 - rx.i3[rx.k3];
	rx.sq3 += rx.sq4 - rx.q3[rx.k3];
	rx.i3[rx.k3] = rx.si4;
	rx.q3[rx.k3] = rx.sq4;
	rx.k3 = (uint8_t)(rx.k3 == 2 ? 0 : rx.k3 + 1);
	int64_t I = rx.si3, Q = rx.sq3;
	int64_t cross = (int64_t)rx.pi * Q - (int64_t)rx.pq * I, dot = (int64_t)rx.pi * I + (int64_t)rx.pq * Q;
	rx.pi = (int32_t)I;
	rx.pq = (int32_t)Q;
	// atan2(cross, dot) in Q12 radians, |error| < 0.005 rad
	int64_t ac = cross < 0 ? -cross : cross, ad = dot < 0 ? -dot : dot;
	int32_t a;
	if (ac == 0 && ad == 0)
		return 1900;
	if (ac <= ad) {
		int32_t r = (int32_t)(ac * 4096 / ad);	// Q12, 0..1
		a = (int32_t)(((int64_t)r * (3217 + (1118 * (4096 - r) >> 12))) >> 12);	// pi/4 r + 0.273 r (1 - r)
	} else {
		int32_t r = (int32_t)(ad * 4096 / ac);
		a = 6434 - (int32_t)(((int64_t)r * (3217 + (1118 * (4096 - r) >> 12))) >> 12);
	}
	if (dot < 0)
		a = 12868 - a;
	if (cross < 0)
		a = -a;
	return 1900 + (a * 1273 >> 12);		// 8000 / 2pi per radian, Q12
}

static uint8_t hist_at(uint8_t k)	// k bins back, 0 the newest
{
	return rx.hist[(uint8_t)(rx.hist_head + HIST - 1u - k) % HIST];
}

#define HCODE(hz)	((hz) < 900 ? 0 : (hz) > 2940 ? 255 : ((hz) - 900) / 8)

static bool near(uint8_t code, int hz, int tol) { return code >= HCODE(hz - tol) && code <= HCODE(hz + tol); }

// The mode of a VIS code that just ended, else SSTV_AUTO
static uint8_t vis_found(void)
{
	if (rx.hist_fill < 60)
		return SSTV_AUTO;
	if (!near(hist_at(1), 1200, 90) || !near(hist_at(28), 1200, 90))
		return SSTV_AUTO;	// stop and start bit
	uint8_t lead = 0;
	for (uint8_t k = 30; k < 60; k++)
		lead += near(hist_at(k), 1900, 100);
	if (lead < 24)
		return SSTV_AUTO;
	uint8_t v = 0, ones = 0;
	for (uint8_t b = 0; b < 8; b++) {
		uint8_t c = hist_at((uint8_t)(25 - 3 * b));
		if (!near(c, 1100, 90) && !near(c, 1300, 90))
			return SSTV_AUTO;
		bool one = c < HCODE(1200);
		ones += one;
		if (one && b < 7)
			v |= (uint8_t)(1u << b);
	}
	if (ones & 1u)
		return SSTV_AUTO;	// even parity
	for (uint8_t m = 1; m < SSTV_MODE_COUNT; m++)
		if (modes[m].vis == v)
			return m;
	return SSTV_AUTO;
}

static const mode_def_t *cur(void) { return &modes[rx.mode]; }
static int64_t unit_q8(void) { return US_Q8(line_us(cur())); }

static void begin(uint8_t mode, bool vis, int64_t line0_q8)
{
	rx.mode = mode;
	rx.vis = vis;
	rx.state = SSTV_RX;
	rx.unit = 0;
	rx.line0_q8 = line0_q8;
	rx.adj_q8 = 0;
	rx.start_n = rx.n;
	rx.cur_c = -1;
	rx.cnt = 0;
	memset(RX_CH, 128, sizeof RX_CH);
	rx.pictures++;
}

// Where the sync pulse ends in a unit, Q8 from its start
static int64_t sync_end_q8(void)
{
	int64_t t = 0;
	const mode_def_t *m = cur();
	for (uint8_t i = 0; i < m->nseg; i++) {
		t += US_Q8(m->seg[i].us);
		if (m->seg[i].type == SEG_SYNC)
			return t;
	}
	return 0;
}

static uint32_t sync_samples(const mode_def_t *m)
{
	for (uint8_t i = 0; i < m->nseg; i++)
		if (m->seg[i].type == SEG_SYNC)
			return m->seg[i].us / 125u;
	return 0;
}

static void store_px(void)
{
	if (rx.cur_c >= 0 && rx.cnt)
		RX_CH[rx.cur_c][rx.cur_px] = (uint8_t)(rx.acc / rx.cnt);
	rx.cnt = 0;
	rx.acc = 0;
}

static void emit(uint16_t line, uint8_t ych)
{
	const mode_def_t *m = cur();
	uint16_t L = m->lines;
	uint16_t r0 = (uint16_t)(((uint32_t)line * SSTV_H + L - 1u) / L), r1 = (uint16_t)(((uint32_t)(line + 1u) * SSTV_H + L - 1u) / L);
	for (uint16_t r = r0; r < r1 && r < SSTV_H; r++) {
		if ((uint8_t)(row_head - row_tail) >= 2u)
			return;		// the UI is behind: this row is lost
		uint16_t *px = rows[row_head & 1u];
		for (uint16_t x = 0; x < SSTV_W; x++) {
			if (m->col == COL_GBR)
				px[x] = rgb565(RX_CH[2][x], RX_CH[0][x], RX_CH[1][x]);
			else if (m->col == COL_ROBOT)
				px[x] = yuv565(RX_CH[0][x], RX_CH[2][x], RX_CH[3][x]);
			else
				px[x] = yuv565(RX_CH[ych][x], RX_CH[1][x], RX_CH[2][x]);
		}
		row_y[row_head & 1u] = r;
		row_head++;
	}
}

static void unit_done(void)
{
	store_px();
	const mode_def_t *m = cur();
	if (m->col == COL_ROBOT) {	// the chroma of this line: R-Y on even lines, B-Y on odd ones, smoothed 1 2 1
		uint8_t *c = RX_CH[(rx.unit & 1u) ? 3 : 2], *h = RX_CH[1];
		for (uint16_t x = 0; x < SSTV_W; x++)
			c[x] = (uint8_t)((h[x ? x - 1u : 0] + 2u * h[x] + h[x + 1u < SSTV_W ? x + 1u : x]) / 4u);
		emit(rx.unit, 0);
	} else if (m->col == COL_PD) {
		emit((uint16_t)(rx.unit * 2u), 0);
		emit((uint16_t)(rx.unit * 2u + 1u), 3);
	} else {
		emit(rx.unit, 0);
	}
	rx.line0_q8 += unit_q8() + rx.adj_q8;
	if (++rx.unit >= sstv_mode_units(rx.mode)) {
		rx.state = SSTV_DONE;
		to_wait();
		rx.state = SSTV_DONE;
	}
}

// A sync pulse ended at sample rx.n: the line's timing follows it, the first line fully, then a quarter of the error,
// and the units' length an eighth of it (a sender's clock a little off would slant the picture)
static void sync_seen(uint32_t len)
{
	const mode_def_t *m = cur();
	uint32_t want = sync_samples(m);
	if (len * 10u < want * 6u)
		return;
	int64_t end = ((int64_t)rx.n << 8) - rx.line0_q8, exp = sync_end_q8(), u = unit_q8();
	int64_t err = end - exp;
	if (err > u / 2)
		err -= u;		// the next unit's pulse, a little early
	// the first line: 25 ms after a VIS code; begun at a sync pulse, any other of the unit (Scottie's first pulse
	// comes before the line, the others in its middle)
	int64_t lim = rx.unit != 0 ? US_Q8(8000) : rx.vis ? US_Q8(25000) : u / 2;
	if (err > lim || err < -lim)
		return;
	if (rx.unit == 0) {
		rx.line0_q8 += err;
		return;
	}
	rx.line0_q8 += err / 4;
	rx.adj_q8 += err / 8;
	int64_t amax = u / 100;			// 1 %: no more than a sound card's
	rx.adj_q8 = rx.adj_q8 > amax ? amax : rx.adj_q8 < -amax ? -amax : rx.adj_q8;
}

static void picture_sample(int32_t f)
{
	const mode_def_t *m = cur();
	int64_t pos = ((int64_t)rx.n << 8) - rx.line0_q8 - DELAY_Q8;
	if (pos >= unit_q8()) {
		unit_done();
		if (rx.state != SSTV_RX)
			return;
		pos = ((int64_t)rx.n << 8) - rx.line0_q8 - DELAY_Q8;
	}
	if (pos < 0)
		return;
	int64_t t = 0;
	for (uint8_t i = 0; i < m->nseg; i++) {
		int64_t len = US_Q8(m->seg[i].us);
		if (pos < t + len) {
			if (m->seg[i].type < SEG_CH0) {
				store_px();
				rx.cur_c = -1;
				return;
			}
			int8_t c = (int8_t)(m->seg[i].type - SEG_CH0);
			int16_t px = (int16_t)((pos - t) * SSTV_W / len);
			if (c != rx.cur_c || px != rx.cur_px) {
				uint8_t last = rx.cnt ? (uint8_t)(rx.acc / rx.cnt) : 128;
				store_px();
				if (c == rx.cur_c)
					for (int16_t x = rx.cur_px + 1; x < px; x++)
						RX_CH[c][x] = last;	// none of its samples fell here
				rx.cur_c = c;
				rx.cur_px = px;
			}
			int32_t v = (f - 1500) * 255 / 800;
			rx.acc = (uint16_t)(rx.acc + clamp8(v));
			rx.cnt++;
			return;
		}
		t += len;
	}
}

void sstv_rx_feed(const int16_t *s, size_t n)
{
	if (rx_reset) {
		rx_reset = false;
		to_wait();
		row_tail = row_head;
	}
#if defined(__csky__)
	if (tx.running)
		return;		// the buffers are the sender's
#endif
	for (size_t k = 0; k < n; k++, rx.n++) {
		int32_t a = s[k] < 0 ? -s[k] : s[k];
		rx.env += (a - rx.env) >> 6;
		int32_t f = demod(s[k]);
		rx.fsum += f - rx.fs[rx.fk];
		rx.fs[rx.fk] = f;
		rx.fk = (uint8_t)((rx.fk + 1u) & 7u);
		if (rx.fsum < SYNC_HZ_MAX * 8) {
			rx.run++;
		} else if (rx.run) {
			if (rx.state == SSTV_RX) {
				sync_seen(rx.run);
			} else if (rx_mode != SSTV_AUTO && rx.env > 300) {
				// a mode chosen: its pictures may start without a VIS code, at a sync pulse of the right length
				const mode_def_t *m = &modes[rx_mode];
				uint32_t want = sync_samples(m);
				if (rx.run * 10u >= want * 7u && rx.run * 10u <= want * 15u) {
					// at a line's own pulse, or as if at Scottie's first (the line's middle one corrects it)
					rx.mode = rx_mode;
					begin(rx_mode, false, ((int64_t)rx.n << 8) - (m->seg[0].type == SEG_SYNC ? sync_end_q8() : 0));
				}
			}
			rx.run = 0;
		}
		if (rx.state == SSTV_RX) {
			picture_sample(f);
			continue;
		}
		rx.bin_sum += f;
		if (++rx.bin_n < BIN)
			continue;
		int32_t hz = rx.bin_sum / (int32_t)BIN;
		rx.bin_sum = 0;
		rx.bin_n = 0;
		rx.hist[rx.hist_head] = (uint8_t)HCODE(hz);
		rx.hist_head = (uint8_t)((rx.hist_head + 1u) % HIST);
		if (rx.hist_fill < HIST)
			rx.hist_fill++;
		uint8_t m = vis_found();
		if (m != SSTV_AUTO) {
			rx.mode = m;
			begin(m, true, ((int64_t)(rx.n + 1u) << 8) + US_Q8(modes[m].start_us));
		}
	}
}

void sstv_status(sstv_status_t *st)
{
	st->state = rx.state;
	st->mode = rx.mode;
	int32_t l = rx.env / 80;
	st->level = (uint8_t)(l > 100 ? 100 : l);
	st->vis = rx.vis;
	uint8_t per = rx.mode < SSTV_MODE_COUNT && modes[rx.mode].per_unit ? modes[rx.mode].per_unit : 1;
	st->lines = sstv_mode_lines(rx.mode);
	st->line = rx.state == SSTV_DONE ? st->lines : (uint16_t)(rx.unit * per);
	st->ms = rx.state == SSTV_WAIT ? 0 : (rx.n - rx.start_n) / 8u;
	st->pictures = rx.pictures;
}

bool sstv_row_take(uint16_t *y, uint16_t *px)
{
	if (row_tail == row_head)
		return false;
	uint8_t i = row_tail & 1u;
	*y = row_y[i];
	memcpy(px, rows[i], sizeof rows[i]);
	row_tail++;
	return true;
}

// ===================================================================================== send


bool sstv_tx_begin(uint8_t mode)
{
	if (tx.running || mode == SSTV_AUTO || mode >= SSTV_MODE_COUNT)
		return false;
	tx.mode = mode;
	tx.n = 0;
	tx.ph = 0;
	tx.hdr_q8 = US_Q8(HDR_US + modes[mode].start_us);
	tx.units = sstv_mode_units(mode);
	tx.unit = 0;
	tx.filled = 0;
	tx.slot_unit[0] = tx.slot_unit[1] = 0xFFFFu;
	tx.running = true;
	return true;
}

void sstv_tx_end(void) { tx.running = false; }
bool sstv_tx_running(void) { return tx.running; }
uint32_t sstv_tx_ms(void) { return tx.n / 8u; }

int sstv_tx_need(void)
{
	if (!tx.running || tx.filled >= tx.units || tx.filled > tx.unit + 1u)
		return -1;
	return tx.filled;
}

static void split(uint16_t c, uint8_t *r, uint8_t *g, uint8_t *b)
{
	*r = (uint8_t)(((c >> 11) & 31u) * 255u / 31u);
	*g = (uint8_t)(((c >> 5) & 63u) * 255u / 63u);
	*b = (uint8_t)((c & 31u) * 255u / 31u);
}

static void yuv(uint16_t c, uint8_t *y, uint8_t *ry, uint8_t *by)
{
	uint8_t r, g, b;
	split(c, &r, &g, &b);
	*y = clamp8(16 + (65738 * r + 129057 * g + 25064 * b) / 256000);
	*ry = clamp8(128 + (112439 * r - 94154 * g - 18285 * b) / 256000);
	*by = clamp8(128 + (-37945 * r - 74494 * g + 112439 * b) / 256000);
}

void sstv_tx_fill(uint16_t unit, uint16_t (*rgb)(uint16_t x, uint16_t y))
{
	uint8_t (*s)[SSTV_TX_W] = buf.slot[unit & 1u];
	const mode_def_t *m = &modes[tx.mode];
	for (uint16_t x = 0; x < SSTV_TX_W; x++) {
		uint8_t r, g, b, y, ry, by;
		if (m->col == COL_GBR) {
			split(rgb(x, unit), &r, &g, &b);
			s[0][x] = g;
			s[1][x] = b;
			s[2][x] = r;
		} else if (m->col == COL_ROBOT) {
			yuv(rgb(x, unit), &y, &ry, &by);
			s[0][x] = y;
			s[1][x] = (unit & 1u) ? by : ry;
		} else {
			uint8_t y1, ry1, by1;
			yuv(rgb(x, (uint16_t)(unit * 2u)), &y, &ry, &by);
			yuv(rgb(x, (uint16_t)(unit * 2u + 1u)), &y1, &ry1, &by1);
			s[0][x] = y;
			s[1][x] = (uint8_t)((ry + ry1) / 2u);
			s[2][x] = (uint8_t)((by + by1) / 2u);
			s[3][x] = y1;
		}
	}
	tx.slot_unit[unit & 1u] = unit;
	tx.filled = (uint16_t)(unit + 1u);
}

// The tone now, Hz; 0 when all is sent
static uint32_t tx_hz(void)
{
	const mode_def_t *m = &modes[tx.mode];
	int64_t t = (int64_t)tx.n << 8;
	if (t < tx.hdr_q8) {
		static const uint32_t hdr_us[] = { 300000, 10000, 300000, 30000 };
		int64_t e = 0;
		for (uint8_t i = 0; i < 4; i++) {
			e += US_Q8(hdr_us[i]);
			if (t < e)
				return i == 0 || i == 2 ? 1900u : 1200u;
		}
		uint8_t ones = 0;
		for (uint8_t b = 0; b < 9; b++) {
			e += US_Q8(30000);
			bool one = b < 7 ? (m->vis >> b) & 1u : false;
			ones += one;
			if (b == 7)
				one = ones & 1u;	// even parity
			if (t < e)
				return b == 8 ? 1200u : one ? 1100u : 1300u;
		}
		return 1200u;		// Scottie's first sync
	}
	int64_t rel = t - tx.hdr_q8, u = US_Q8(line_us(m));
	uint16_t unit = (uint16_t)(rel / u);
	if (unit >= tx.units)
		return 0;
	tx.unit = unit;
	int64_t pos = rel - (int64_t)unit * u, s = 0;
	for (uint8_t i = 0; i < m->nseg; i++) {
		int64_t len = US_Q8(m->seg[i].us);
		if (pos < s + len) {
			switch (m->seg[i].type) {
			case SEG_SYNC: return 1200u;
			case SEG_PORCH: return 1500u;
			case SEG_SEP: return (unit & 1u) ? 2300u : 1500u;
			default: {
				uint16_t x = (uint16_t)((pos - s) * SSTV_TX_W / len);
				uint8_t slot = unit & 1u;
				uint8_t v = tx.slot_unit[slot] == unit ? buf.slot[slot][m->seg[i].type - SEG_CH0][x] : 128u;
				return 1500u + v * 800u / 255u;
			}
			}
		}
		s += len;
	}
	return 1500u;
}

size_t sstv_tx_pull(int16_t *pcm, size_t n, int16_t amp)
{
	if (!tx.running)
		return 0;
	for (size_t k = 0; k < n; k++, tx.n++) {
		uint32_t hz = tx_hz();
		if (hz == 0) {
			tx.running = false;
			return k;
		}
		pcm[k] = (int16_t)(sin256((uint8_t)(tx.ph >> 24)) * amp >> 15);
		tx.ph += PHASE_STEP(hz);
	}
	return n;
}
#endif
