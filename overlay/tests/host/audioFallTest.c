// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The waterfall's rows from made-up audio: where tones land, what stands still, the band that is measured
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "radio/audio_fall.h"

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

static unsigned n;
static void tones(double f1, double a1, double f2, double a2, unsigned count, bool heard)
{
	int16_t s[100];
	while (count > 0) {
		unsigned k = count < 100 ? count : 100;
		for (unsigned i = 0; i < k; i++, n++)
			s[i] = (int16_t)lrint(a1 * sin(6.283185307 * f1 * n / 8000) + a2 * sin(6.283185307 * f2 * n / 8000));
		audio_fall_feed(s, (uint16_t)k, heard);
		count -= k;
	}
}

static unsigned brightest(void)
{
	unsigned at = 0;
	for (unsigned c = 0; c < AUDIO_FALL_COLS; c++)
		if (audio_fall_at(0, (uint8_t)c) > audio_fall_at(0, (uint8_t)at))
			at = c;
	return at;
}

int main(void)
{
	uint16_t lo, hi;
	tones(1000, 8000, 0, 0, 2048, true);
	CHECK(audio_fall_serial() == 0);		// not running
	audio_fall_run(true);
	CHECK(audio_fall_running() && !audio_fall_band(&lo, &hi));
	uint32_t before = audio_fall_serial();
	tones(1000, 8000, 0, 0, 5120, true);
	CHECK(audio_fall_serial() == before + 10);	// a row for each 512 samples
	CHECK(brightest() == 21 && audio_fall_at(0, 21) == AUDIO_FALL_LEVELS - 1);
	CHECK(audio_fall_at(0, 10) == 0 && audio_fall_at(0, 40) == 0);
	for (unsigned f = 100; f < 3950; f += 50) {	// every tone in its column, at every level
		tones(f, f % 100 ? 300 : 32767, 0, 0, 512 * 400, true);
		unsigned c = brightest(), want = (unsigned)(f / 46.875);
		CHECK(c + 1 >= want && c <= want + 1);
	}
	audio_fall_run(false);
	audio_fall_run(true);
	tones(400, 6000, 2600, 2000, 512 * 60, true);
	CHECK(audio_fall_band(&lo, &hi) && lo >= 300 && lo <= 400 && hi >= 2600 && hi <= 2720);
	before = audio_fall_serial();
	tones(1000, 8000, 0, 0, 5120, false);		// the squelch is closed: it stands still
	CHECK(audio_fall_serial() == before);
	int16_t full[512];				// the loudest there is: square, all of it
	for (int i = 0; i < 512; i++)
		full[i] = i & 4 ? 32767 : -32768;
	for (int i = 0; i < 50; i++)
		audio_fall_feed(full, 512, true);
	CHECK(brightest() == 21 && audio_fall_band(&lo, &hi));
	CHECK(audio_fall_at(AUDIO_FALL_ROWS, 0) == 0 && audio_fall_at(0, AUDIO_FALL_COLS) == 0);
	printf("# audioFallTest: %d checks, %s\n", checks, failures ? "FAILED" : "PASSED");
	return failures != 0;
}
