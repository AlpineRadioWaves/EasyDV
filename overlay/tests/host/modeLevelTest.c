// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// Every mode's own microphone gain (core/radio/mode_level.c): which vocoder gets which step, and FM's to the board;
// and a received block at the station's volume
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "hal_audio.h"
#include "radio/mode_level.h"
#include "radio/mic_gain.h"
#include "radio/mic_gain_pcm.h"
#include "dmr/ambe/ambeVoice.h"
#include "p25/p25Voice.h"
#include "m17/m17_voice.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static int8_t fm_mic;
static uint8_t ambe, imbe, m17;
static void fm_gain(int8_t db) { fm_mic = db; }
static const hal_radio_t radio = { .fm_mic_gain = fm_gain };
const board_t board = { .radio = &radio };
void ambeVoiceSetMicGain(uint8_t step) { ambe = step; }
void p25VoiceSetMicGain(uint8_t step) { imbe = step; }
void m17VoiceSetMicGain(uint8_t step) { m17 = step; }

static int block(int16_t peak)	// the loudest sample after it
{
	int16_t b[AUDIO_BLOCK_SAMPLES];
	for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
		b[i] = (int16_t)(i & 1 ? peak : -peak);
	station_level_rx(b);
	station_level_rx(memset(b, 0, sizeof b));	// a louder one comes up over a block
	for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; i++)
		b[i] = (int16_t)(i & 1 ? peak : -peak);
	station_level_rx(b);
	int top = 0;
	for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; i++) {
		CHECK((b[i] > 0) == ((i & 1) != 0));
		top = b[i] > top ? b[i] : top;
	}
	return top;
}

int main(void)
{
	// Out of the box every mode is at 5, which changes nothing
	for (uint8_t m = 0; m < RADIO_MODE_AUTO; m++) {
		CHECK(mode_level(m) == 5);
		mode_level_select(m);
		CHECK(block(12345) == 12345);
	}
	CHECK(mode_level_db(5) == 0);

	// Each mode has its own, whichever is on
	for (uint8_t m = 0; m < RADIO_MODE_AUTO; m++)
		mode_level_set(m, (uint8_t)(m + 1));
	static const uint8_t shared[] = { RADIO_MODE_DMR, RADIO_MODE_NXDN, RADIO_MODE_YSF };
	for (unsigned i = 0; i < sizeof shared; i++) {
		mode_level_select(shared[i]);
		CHECK(ambe == shared[i] + 1 && m17 == RADIO_MODE_M17 + 1);
		CHECK(imbe == (shared[i] == RADIO_MODE_YSF ? RADIO_MODE_YSF : RADIO_MODE_P25) + 1);
		CHECK(radio_mic_gain() == shared[i] + 1);
	}
	CHECK(radio_dstar_mic_gain() == RADIO_MODE_DSTAR + 1);
	CHECK(fm_mic == -12);		// step 1

	// The vocoder's AGC has DMR, NXDN and YSF
	mode_level_select(RADIO_MODE_DMR);
	radio_set_mic_gain_with_agc(9, true);
	CHECK(ambe == 5 && m17 == RADIO_MODE_M17 + 1 && mode_level(RADIO_MODE_DMR) == RADIO_MODE_DMR + 1);
	radio_set_mic_gain_with_agc(9, false);
	CHECK(ambe == RADIO_MODE_DMR + 1);

	for (uint8_t i = 1; i <= 9; i++)
		CHECK(fabs(mic_gain_step_q8(i) - 256 * pow(10, mode_level_db(i) / 20.0)) < 12);
	mode_level_set(RADIO_MODE_M17, 10);
	CHECK(mode_level(RADIO_MODE_M17) == 5);
	mode_level_set(200, 3);
	mode_level_select(200);
	CHECK(mode_level_mode() == RADIO_MODE_DMR);

	// A station's dB are what its samples get; louder never clips
	for (int db = -12; db <= 12; db += 3) {
		station_level_set((int8_t)db);
		double want = 4000 * pow(10, db / 20.0);
		CHECK(fabs(block(4000) - want) < want * 0.02);
		CHECK(block(32767) >= (db < 0 ? 8000 : 32600));
	}
	station_level_set(99);
	CHECK(station_level() == 12);
	station_level_set(0);
	(void)block(1000);
	CHECK(block(12345) == 12345);

	if (failures) {
		printf("modeLevelTest: %d failures\n", failures);
		return 1;
	}
	printf("modeLevelTest: all passed\n");
	return 0;
}
