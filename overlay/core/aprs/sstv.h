// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2027 OE4JHW (EasyDV)
// EasyDV: SSTV, the modes Robot 36, Martin M1, Scottie S1 and PD120 on FM.
//
// Receive: the FM receive audio (8 kHz, the APRS path, aprs_ax25.c) into sstv_rx_feed in the radio task. A quadrature
// discriminator around 1900 Hz gives the frequency of every sample; the VIS code picks the mode (AUTO), each line's
// sync pulse keeps the timing. The picture comes out as rows of SSTV_W RGB565 pixels, SSTV_H of them (4:3), for the
// UI to put on the display (sstv_row_take): there is no room for a whole picture.
// Send: sstv_tx_pull makes the audio (8 kHz) for the board's PCM path to the modulator (hal_afsk_t.tx_pcm), from
// lines of pixels the UI puts in with sstv_tx_fill ahead of them.
#ifndef EASYDV_SSTV_H
#define EASYDV_SSTV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "config.h"

#define SSTV_ON		(CONFIG_SIDE_MENU && CONFIG_APRS_RX && CONFIG_APRS_AFSK)
#define SSTV_W		240u	// a picture's rows on the display, pixels
#define SSTV_H		180u	// and how many
#define SSTV_TX_W	160u	// a sent line's pixels per colour (the receivers' 320 are 2 each)
#define SSTV_RATE	8000u

enum { SSTV_AUTO = 0, SSTV_ROBOT36, SSTV_MARTIN1, SSTV_SCOTTIE1, SSTV_PD120, SSTV_MODE_COUNT };
enum { SSTV_WAIT = 0, SSTV_RX, SSTV_DONE };

const char *sstv_mode_name(uint8_t mode);	// "ROBOT 36" .. ; "AUTO"
uint8_t sstv_mode_vis(uint8_t mode);
uint32_t sstv_mode_ms(uint8_t mode);		// a whole picture with its VIS header
uint16_t sstv_mode_lines(uint8_t mode);		// the picture's lines (PD120: 496)
uint16_t sstv_mode_units(uint8_t mode);		// what is sent as one: a line, PD120 a pair of lines

// --- receive ---
typedef struct {
	uint8_t state;		// SSTV_WAIT / RX / DONE
	uint8_t mode;		// the picture's (RX / DONE)
	uint8_t level;		// audio, 0..100
	bool vis;		// the picture began with its VIS code (else: a sync pulse, the mode chosen)
	uint16_t line, lines;	// the picture's line now, of lines
	uint32_t ms;		// in the picture, ms
	uint32_t pictures;	// counted since sstv_rx_on: a new one each time
} sstv_status_t;

void sstv_rx_on(bool on, uint8_t mode);		// the UI: SSTV receiving or not; mode SSTV_AUTO (the VIS decides)
bool sstv_rx_wanted(void);			// the radio task: whether the receive audio is ours
void sstv_rx_again(void);			// the UI: the picture dropped, waiting for the next
void sstv_rx_feed(const int16_t *s, size_t n);	// the radio task: receive audio, 8 kHz
void sstv_status(sstv_status_t *st);
// The next row of the picture for the display: y 0..SSTV_H-1, px SSTV_W RGB565. False: none waiting
bool sstv_row_take(uint16_t *y, uint16_t *px);

// --- send ---
// A transmission of mode; false while one is running. The lines' pixels come from sstv_tx_fill
bool sstv_tx_begin(uint8_t mode);
void sstv_tx_end(void);
// The unit the generator needs next (sstv_mode_units), -1 none: the UI fills it with sstv_tx_fill. rgb(x, y) gives
// the picture's pixel (RGB565) at x 0..SSTV_TX_W-1 of line y 0..lines-1
int sstv_tx_need(void);
void sstv_tx_fill(uint16_t unit, uint16_t (*rgb)(uint16_t x, uint16_t y));
uint32_t sstv_tx_ms(void);			// sent so far
bool sstv_tx_running(void);			// begun and not all sent yet
// The audio: n samples into pcm at amp peak; 0 once everything is sent (interrupt context)
size_t sstv_tx_pull(int16_t *pcm, size_t n, int16_t amp);

#endif
