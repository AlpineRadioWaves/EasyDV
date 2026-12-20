// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
#include "radio/audio_fall.h"
#if AUDIO_FALL
#include <string.h>
#include "mbe/mbe_dsp.h"

#define SAMPLES		(2u * MBE_FFT_N)	// 512: 64 ms, a line every 15.625 Hz, three of them to a column
#define STEP_Q11	2381			// 3.5 dB, in log2 of the power, Q11
#define GAIN		4763			// 7 dB: what is this far below the strongest is as bright as that
#define TOP_MIN		(31 * 2048)		// the strongest part of a quiet signal isn't shown brighter than this
#define TOP_FALL	70			// 0.1 dB a row: the picture gets brighter slowly, darker at once
#define BAND_SHIFT	5			// the average over 32 rows

static int32_t buf[SAMPLES];			// the samples under a Hann window, then the spectrum
static uint16_t fill;
static uint8_t rows[AUDIO_FALL_ROWS][AUDIO_FALL_COLS / 2u + 1u];	// 4 bits a column
static uint32_t avg[AUDIO_FALL_COLS];
static int32_t top;
static volatile uint32_t serial;		// rows written; the newest is at (serial - 1) % AUDIO_FALL_ROWS
static volatile bool want, running;

void audio_fall_want(bool on) { want = on; }
bool audio_fall_wanted(void) { return want; }
bool audio_fall_running(void) { return running; }
uint32_t audio_fall_serial(void) { return serial; }

void audio_fall_run(bool on)
{
	if (on && !running) {
		memset(rows, 0, sizeof rows);
		memset(avg, 0, sizeof avg);
		top = TOP_MIN;
		fill = 0;
		serial++;
	}
	running = on;
}

uint8_t audio_fall_at(uint8_t row, uint8_t col)
{
	if (row >= AUDIO_FALL_ROWS || col >= AUDIO_FALL_COLS)
		return 0;
	uint8_t b = rows[(serial - 1u - row) % AUDIO_FALL_ROWS][col / 2u];
	return (col & 1u) ? b & 15u : b >> 4;
}

static void row_out(void)
{
	int32_t lg[AUDIO_FALL_COLS], most = 0;
	mbe_rfft(buf);
	buf[0] = buf[1] = 0;	// DC, and 4 kHz packed beside it
	buf[2] = buf[3] = 0;	// what the window spreads of DC
	for (unsigned c = 0; c < AUDIO_FALL_COLS; c++) {
		uint64_t p = 0;
		for (unsigned k = 3u * c; k < 3u * c + 3u; k++) {
			uint64_t q = (uint64_t)((int64_t)buf[2u * k] * buf[2u * k]) + (uint64_t)((int64_t)buf[2u * k + 1u] * buf[2u * k + 1u]);
			if (q > p)
				p = q;
		}
		lg[c] = p != 0 ? mbe_log2_q11_64(p) : 0;
		if (lg[c] > most)
			most = lg[c];
		p >>= 16;
		uint32_t q = p > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)p;
		avg[c] = avg[c] - (avg[c] >> BAND_SHIFT) + (q >> BAND_SHIFT);
	}
	top = most > top ? most : top - TOP_FALL > TOP_MIN ? top - TOP_FALL : TOP_MIN;
	uint8_t *r = rows[serial % AUDIO_FALL_ROWS];
	memset(r, 0, sizeof rows[0]);
	for (unsigned c = 0; c < AUDIO_FALL_COLS; c++) {
		// FM sends the treble weaker, and speech has less of it: 3 dB more each octave above 600 Hz
		int32_t up = c > 12u ? mbe_log2_q11_64((uint64_t)(c + 1u)) - mbe_log2_q11_64(13u) : 0;
		int32_t down = top - lg[c] - up - GAIN;
		down = down > 0 ? down / STEP_Q11 : 0;
		uint8_t l = down >= (int32_t)AUDIO_FALL_LEVELS - 1 ? 0 : (uint8_t)(AUDIO_FALL_LEVELS - 1u - (uint32_t)down);
		r[c / 2u] |= (uint8_t)((c & 1u) ? l : l << 4);
	}
	serial++;
}

void audio_fall_feed(const int16_t *s, uint16_t n, bool heard)
{
	if (!running || !heard) {
		fill = 0;
		return;
	}
	for (uint16_t i = 0; i < n; i++) {
		int32_t w = (32768 - mbe_cos((uint32_t)fill << 23)) >> 1;	// Hann: a turn over the 512 samples
		buf[fill++] = (s[i] * w) >> 15;
		if (fill == SAMPLES) {
			row_out();
			fill = 0;
		}
	}
}

bool audio_fall_band(uint16_t *lo_hz, uint16_t *hi_hz)
{
	uint32_t most = 0;
	unsigned lo = 0, hi = 0;
	for (unsigned c = 0; c < AUDIO_FALL_COLS; c++)
		if (avg[c] > most)
			most = avg[c];
	if (most < 1024u)
		return false;
	for (unsigned c = AUDIO_FALL_COLS; c-- > 0;)
		if (avg[c] >= most / 400u)
			lo = c;
	for (unsigned c = 0; c < AUDIO_FALL_COLS; c++)
		if (avg[c] >= most / 400u)
			hi = c;
	*lo_hz = (uint16_t)(lo * 375u / 8u);
	*hi_hz = (uint16_t)((hi + 1u) * 375u / 8u);
	return true;
}
#endif
