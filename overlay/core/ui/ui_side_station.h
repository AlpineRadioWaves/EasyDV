// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The stations that are heard too loud or too quiet, each with the volume it was given while it was heard: by its ID
// in DMR, P25 and NXDN, by its call sign in D-STAR, M17 and YSF. The ones heard last are kept. UI task only
#ifndef UI_SIDE_STATION_H
#define UI_SIDE_STATION_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "radio/radio.h"

#if CONFIG_SIDE_MENU
#define STATION_MAX	10
#define STATION_TEXT	10
// Stored: the version, how many, then for each the mode, the dB (signed), the ID (4 bytes, 0: by the call sign) and the
// call sign (an ID without one: empty), the one heard last first
#define SIDE_STATION_KEY	0x7E06u
#define SIDE_STATION_ROW	(6u + STATION_TEXT)
#define SIDE_STATION_LEN	(2u + STATION_MAX * SIDE_STATION_ROW)

typedef struct {
	uint8_t mode;
	int8_t db;
	uint32_t id;
	char call[STATION_TEXT + 1];
} station_t;

void station_load(void);
void station_tick(const radio_view_t *v, uint32_t now_ms);	// the one heard now gets its volume; stores what changed
bool station_heard(void);		// one that can be told from others is heard, or was until a moment ago
int station_heard_db(void);
const station_t *station_step(int dir);	// its volume, 3 dB; NULL: nobody is heard
uint8_t station_count(void);
const station_t *station_at(uint8_t i);
void station_change(uint8_t i, int dir);
void station_remove(uint8_t i);
#endif
#endif
