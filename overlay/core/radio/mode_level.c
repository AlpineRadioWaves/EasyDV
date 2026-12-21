// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// mode_level.h
#include "radio/mode_level.h"

#if CONFIG_SIDE_MENU
#include <stddef.h>
#include "board.h"
#include "hal_audio.h"
#include "radio/mic_gain_pcm.h"
#if CONFIG_DMR
#include "dmr/ambe/ambeVoice.h"
#endif
#if CONFIG_P25 && CONFIG_IMBE
#include "p25/p25Voice.h"
#endif
#if CONFIG_M17
#include "m17/m17_voice.h"
#endif

#define MODES	((unsigned)RADIO_MODE_AUTO)

// mic_gain_step_q8's, with two strong steps for a mode that is faint
static const int8_t db[MODE_LEVEL_MAX + 1] = { 0, -12, -9, -6, -3, 0, 3, 6, 12, 18 };
static const uint16_t station_q8[2 * STATION_DB_MAX / STATION_DB_STEP + 1] = { 64, 91, 128, 181, 256, 362, 511, 721, 1019 };

static volatile uint8_t steps[RADIO_MODE_AUTO];	// 0: not set, normal
static volatile int8_t station;
static volatile uint8_t now_mode = RADIO_MODE_FM;
static volatile bool agc;

uint8_t mode_level(uint8_t mode)
{
	uint8_t s = mode < MODES ? steps[mode] : 0;
	return s != 0 ? s : MODE_LEVEL_NORMAL;
}

int8_t mode_level_db(uint8_t step)
{
	return step <= MODE_LEVEL_MAX ? db[step] : 0;
}

uint8_t mode_level_mode(void) { return now_mode; }

static volatile bool mdc_on;
void mdc_listen_set(bool on) { mdc_on = on; }
bool mdc_listen(void) { return mdc_on; }

static void apply(void)
{
#if CONFIG_DMR
	// One vocoder path for DMR, NXDN and YSF: the mode that is on has it
	ambeVoiceSetMicGain(agc ? MODE_LEVEL_NORMAL : mode_level(now_mode));
#endif
#if CONFIG_P25 && CONFIG_IMBE
	// YSF's full rate voice goes through P25's vocoder
	p25VoiceSetMicGain(mode_level(now_mode == RADIO_MODE_YSF ? RADIO_MODE_YSF : RADIO_MODE_P25));
#endif
#if CONFIG_M17
	m17VoiceSetMicGain(mode_level(RADIO_MODE_M17));
#endif
	if (board.radio != NULL && board.radio->fm_mic_gain != NULL)
		board.radio->fm_mic_gain(db[mode_level(RADIO_MODE_FM)]);
}

void mode_level_set(uint8_t mode, uint8_t step)
{
	if (mode >= MODES)
		return;
	steps[mode] = step >= MODE_LEVEL_MIN && step <= MODE_LEVEL_MAX ? step : MODE_LEVEL_NORMAL;
	apply();
}

void mode_level_agc(bool on)
{
	agc = on;
	apply();
}

void mode_level_select(uint8_t mode)
{
	if (mode == now_mode || mode >= MODES)
		return;
	now_mode = mode;
	apply();
}

void station_level_set(int8_t to)
{
	station = (int8_t)(to > STATION_DB_MAX ? STATION_DB_MAX : to < -STATION_DB_MAX ? -STATION_DB_MAX : to);
}

int8_t station_level(void) { return station; }

void station_level_rx(int16_t *speaker)
{
	static uint16_t last = 256u;	// the audio task's
	uint16_t want = station_q8[(station + STATION_DB_MAX) / STATION_DB_STEP];
	if (want == 256u && last == 256u)
		return;
	// Louder only as far as the block's peak has room: it never clips. Up goes over the block, down at once
	uint16_t to = mic_gain_limit_q8(speaker, AUDIO_BLOCK_SAMPLES, want), from = to > last ? last : to;
	last = to;
	for (int32_t i = 0; i < (int32_t)AUDIO_BLOCK_SAMPLES; i++)
		speaker[i] = (int16_t)(speaker[i] * (from + (to - from) * (i + 1) / (int32_t)AUDIO_BLOCK_SAMPLES) / 256);
}
#endif
