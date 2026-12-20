// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The waterfall of the FM receive audio (side menu, holding 6): 0 to 4 kHz, a row every 64 ms. The radio task feeds the
// samples it has from the board's receive audio (hal_afsk_t rx, as the MDC-1200 decoder's), the UI task draws the rows.
#ifndef RADIO_AUDIO_FALL_H
#define RADIO_AUDIO_FALL_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

#ifndef AUDIO_FALL
#define AUDIO_FALL	(CONFIG_SIDE_MENU && CONFIG_MBE && CONFIG_MDC1200 && CONFIG_APRS_RX)
#endif

#define AUDIO_FALL_COLS		85u	// each 46.875 Hz wide, from 0
#define AUDIO_FALL_ROWS		60u
#define AUDIO_FALL_RATE		8000u
#define AUDIO_FALL_LEVELS	10u	// 0 nothing .. 9 the strongest, 3.5 dB apart

// The UI's
void audio_fall_want(bool on);		// it is shown: the radio core gets the audio
bool audio_fall_running(void);		// it has the audio: an FM channel, not APRS's frequency
uint32_t audio_fall_serial(void);	// changes with each row
uint8_t audio_fall_at(uint8_t row, uint8_t col);	// the level; row 0 is the newest
// The audio's band: what is within 26 dB of the strongest part over the last two seconds. false: nothing heard yet
bool audio_fall_band(uint16_t *lo_hz, uint16_t *hi_hz);

// The radio core's
bool audio_fall_wanted(void);
void audio_fall_run(bool on);		// the audio was opened or closed
// Received samples. heard: the squelch is open; without it the picture stands still
void audio_fall_feed(const int16_t *s, uint16_t n, bool heard);

#endif
