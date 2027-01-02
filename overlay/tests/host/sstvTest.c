// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2027 OE4JHW (EasyDV)
// SSTV (core/aprs/sstv.c) round trip: each mode's audio from the generator, through a sound card that runs a little
// fast or slow and some noise, into the receiver; the picture that comes out has to be the one sent.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aprs/sstv.h"

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

// Colour bars above, a grey ramp below
static void pattern(uint16_t x, uint16_t y, uint16_t lines, int *r, int *g, int *b)
{
	static const int bars[8][3] = { { 255, 255, 255 }, { 255, 255, 0 }, { 0, 255, 255 }, { 0, 255, 0 },
					{ 255, 0, 255 }, { 255, 0, 0 }, { 0, 0, 255 }, { 0, 0, 0 } };
	if (y < lines / 2u) {
		const int *c = bars[x * 8u / SSTV_TX_W];
		*r = c[0], *g = c[1], *b = c[2];
	} else {
		*r = *g = *b = (int)(x * 255u / (SSTV_TX_W - 1u));
	}
}

static uint16_t cur_lines;
static uint16_t src(uint16_t x, uint16_t y)
{
	int r, g, b;
	pattern(x, y, cur_lines, &r, &g, &b);
	return rgb565(r, g, b);
}

static uint16_t pic[SSTV_H][SSTV_W];
static uint8_t got[SSTV_H];

static void take_rows(void)
{
	uint16_t y, px[SSTV_W];
	while (sstv_row_take(&y, px)) {
		memcpy(pic[y], px, sizeof px);
		got[y] = 1;
	}
}

static uint32_t rnd = 1;
static int noise(int amp) { rnd = rnd * 1103515245u + 12345u; return (int)((rnd >> 16) % (2u * amp + 1u)) - amp; }

// One picture of mode through a clock off by ppm, received with rx_mode
static void round_trip(uint8_t mode, int ppm, uint8_t rx_mode, bool with_vis)
{
	cur_lines = sstv_mode_lines(mode);
	memset(got, 0, sizeof got);
	memset(pic, 0, sizeof pic);
	sstv_rx_on(false, 0);
	sstv_rx_on(true, rx_mode);
	static int16_t quiet[160];
	for (int i = 0; i < 50; i++)
		sstv_rx_feed(quiet, 160);	// a second of nothing first
	CHECK(sstv_tx_begin(mode), "%s: begin", sstv_mode_name(mode));
	double t = 0, step = 1.0 + ppm / 1e6;
	int16_t prev = 0, in[64], out[256];
	size_t have = 0, pos = 0;
	uint32_t skip = with_vis ? 0 : (910000u + 0u) / 125u;	// without its VIS header (mode chosen)
	sstv_status_t st;
	sstv_status(&st);
	uint32_t before = st.pictures;
	for (;;) {
		int u;
		while ((u = sstv_tx_need()) >= 0)
			sstv_tx_fill((uint16_t)u, src);
		if (pos >= have) {
			have = sstv_tx_pull(in, 64, 12000);
			pos = 0;
			if (have == 0)
				break;
		}
		// resample: the receiver's clock
		size_t k = 0;
		while (k < 256 && pos < have) {
			int16_t a = prev, b = in[pos];
			double f = t - (int)t;
			int v = (int)(a + (b - a) * f) + noise(600);
			out[k++] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
			t += step;
			while (t >= 1.0 && pos < have) {
				t -= 1.0;
				prev = in[pos++];
			}
		}
		if (skip >= k) {
			skip -= (uint32_t)k;
			continue;
		}
		sstv_rx_feed(out + skip, k - skip);
		skip = 0;
		take_rows();
	}
	for (int i = 0; i < 20; i++) {
		sstv_rx_feed(quiet, 160);
		take_rows();
	}
	sstv_tx_end();
	sstv_status(&st);
	CHECK(st.pictures == before + 1u, "%s: one picture (%u)", sstv_mode_name(mode), (unsigned)(st.pictures - before));
	CHECK(st.mode == mode, "%s: mode %s", sstv_mode_name(mode), sstv_mode_name(st.mode));
	CHECK(st.state == 2, "%s: done (%u, line %u of %u)", sstv_mode_name(mode), st.state, st.line, st.lines);
	int rows = 0;
	for (int y = 0; y < (int)SSTV_H; y++)
		rows += got[y];
	CHECK(rows == (int)SSTV_H, "%s: rows %d", sstv_mode_name(mode), rows);
	if (getenv("SSTV_DUMP")) {
		char path[64];
		snprintf(path, sizeof path, "/tmp/st/%d_%d_%d.ppm", mode, ppm, with_vis);
		FILE *fp = fopen(path, "wb");
		fprintf(fp, "P6 %u %u 255\n", SSTV_W, SSTV_H);
		for (int y = 0; y < (int)SSTV_H; y++)
			for (int x = 0; x < (int)SSTV_W; x++) {
				uint16_t c = pic[y][x];
				unsigned char px[3] = { (unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31) };
				fwrite(px, 1, 3, fp);
			}
		fclose(fp);
	}
	// the colours: away from the bars' edges, rows a little away from the middle
	int bad = 0, tested = 0;
	for (int y = 8; y < (int)SSTV_H - 4; y += 7) {
		if (y > (int)SSTV_H / 2 - 6 && y < (int)SSTV_H / 2 + 6)
			continue;
		for (int x = 6; x < (int)SSTV_W - 6; x += 5) {
			uint16_t sx = (uint16_t)(x * SSTV_TX_W / SSTV_W), sy = (uint16_t)(y * cur_lines / SSTV_H);
			// the bars' edges: Robot 36 sends colour at half the width
			unsigned edge = mode == 1 ? 40u : 14u;
			if (sy < cur_lines / 2u && (sx * 8u % SSTV_TX_W < edge || sx * 8u % SSTV_TX_W > SSTV_TX_W - edge))
				continue;
			int r, g, b;
			pattern(sx, sy, cur_lines, &r, &g, &b);
			uint16_t c = pic[y][x];
			int R = (c >> 11) * 255 / 31, G = ((c >> 5) & 63) * 255 / 63, B = (c & 31) * 255 / 31;
			int tol = 48;
			tested++;
			if (abs(R - r) > tol || abs(G - g) > tol || abs(B - b) > tol) {
				if (bad < 3)
					printf("  %s %d ppm x %d y %d: %d %d %d, sent %d %d %d\n", sstv_mode_name(mode), ppm, x, y,
					       R, G, B, r, g, b);
				bad++;
			}
		}
	}
	CHECK(bad * 50 <= tested, "%s %d ppm: %d of %d pixels off", sstv_mode_name(mode), ppm, bad, tested);
}

int main(void)
{
	for (uint8_t m = 1; m < SSTV_MODE_COUNT; m++) {
		round_trip(m, 0, 0, true);
		round_trip(m, 2000, 0, true);
		round_trip(m, -2000, 0, true);
		round_trip(m, 800, m, false);	// no VIS: the mode chosen, the first sync pulse starts it
	}
	CHECK(sstv_mode_ms(1) / 1000u == 36u, "ROBOT 36: %u ms", (unsigned)sstv_mode_ms(1));
	CHECK(sstv_mode_ms(2) / 1000u == 115u, "MARTIN M1: %u ms", (unsigned)sstv_mode_ms(2));
	printf("sstvTest %s (%d checks, %d failures)\n", failures ? "FAILED" : "PASSED", checks, failures);
	return failures != 0;
}
