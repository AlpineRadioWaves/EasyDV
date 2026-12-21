// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// Every mode's own microphone gain (CONFIG_SIDE_MENU, SET > MIC GAIN): a step 1..9, 5 = as the radio is without it. The
// digital modes scale their samples, FM goes to the board (hal_radio_t.fm_mic_gain). Any task may set one; the radio
// core says which mode is on (mode_level_select). And the volume of the station that is heard (ui_side_station.c). RAM
// only: the side menu stores them.
#ifndef RADIO_MODE_LEVEL_H
#define RADIO_MODE_LEVEL_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "hal_radio.h"

#define MODE_LEVEL_MIN		1u
#define MODE_LEVEL_NORMAL	5u
#define MODE_LEVEL_MAX		9u
#define STATION_DB_MAX		12	// the station's volume: -12..+12 dB in steps of 3
#define STATION_DB_STEP		3

// Whether this radio can hear MDC-1200 IDs (radio_sm.h RADIO_MDC_RX)
#define MDC_LISTEN	(CONFIG_SIDE_MENU && CONFIG_MDC1200 && CONFIG_APRS_RX)

#if CONFIG_SIDE_MENU
void mdc_listen_set(bool on);		// SET > MDC ID: hear the IDs on every FM channel and in the VFO
bool mdc_listen(void);
void mode_level_set(uint8_t mode, uint8_t step);	// out of range: normal
uint8_t mode_level(uint8_t mode);
int8_t mode_level_db(uint8_t step);
void mode_level_agc(bool on);		// the vocoder's mic AGC: its modes' mic gain is normal meanwhile
void mode_level_select(uint8_t mode);	// the mode the radio is on now
uint8_t mode_level_mode(void);
void station_level_set(int8_t db);	// from the next decoded block on
int8_t station_level(void);
void station_level_rx(int16_t *speaker);	// one decoded block of AUDIO_BLOCK_SAMPLES, before any beep is mixed into it
#else
static inline void station_level_rx(int16_t *speaker) { (void)speaker; }
#endif
#endif
