// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The observer of a radio without GPS reception: the time set by hand, its way through the clock kept while the radio
// is off, a place without an altitude, and the GPS going first.
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "hal_rtc.h"
#include "position/position.h"
#include "satellite/tracking.h"

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

static settings_t store;
settings_t *settings_begin(void) { return &store; }
void settings_end(uint32_t now_ms) { (void)now_ms; }

static const hal_gps_t gps_dev;
const board_t board = { .caps = CAP_GPS, .gps = &gps_dev };

bool satellite_store_get(uint8_t i, satellite_record_t *r) { (void)i; (void)r; return false; }
static uint32_t rtc;
static int writes;
bool hal_rtc_get(uint32_t *s) { *s = rtc; return rtc != 0; }
bool hal_rtc_set(uint32_t s) { rtc = s; writes++; return true; }

static void nmea(const char *body, uint32_t ms)
{
	char s[100];
	uint8_t c = 0;
	for (const char *p = body; *p; p++)
		c ^= (uint8_t)*p;
	int n = snprintf(s, sizeof s, "$%s*%02X", body, c);
	position_nmea(s, (size_t)n, true, ms);
}

int main(void)
{
	uint32_t date, hms, utc;
	position_fix_t f;

	position_init();
	CHECK(!position_utc_fields(&date, &hms, 1000) && position_clock(&utc, 1000) == POSITION_CLOCK_NONE);
	position_clock_open(1000);
	CHECK(position_clock(&utc, 1000) == POSITION_CLOCK_NONE);	// nothing was kept
	// every day of 12 years, both ways
	for (uint32_t d = 20454; d < 20454 + 4383; d++) {
		int64_t back;
		position_clock_set(d * 86400u + 45296u, 5000);
		CHECK(position_utc_fields(&date, &hms, 5999) && hms == 123456 && satellite_utc_from_fields(date, hms, &back) &&
		      back == (int64_t)d * 86400 + 45296);
	}
	position_clock_set(1797757200u, 0xFFFFF000u);			// hal_millis starts over meanwhile
	CHECK(position_utc_fields(&date, &hms, 6000) && date == 201226 && hms == 90010);
	CHECK(position_clock(&utc, 3606000) == POSITION_CLOCK_SET && utc == 1797757200u + 3610u);
	writes = 0;
	position_clock_tick(3606000);
	position_clock_tick(3607000);
	CHECK(writes == 1 && rtc == 1797757200u + 3610u);
	rtc += 86400;							// off for a day
	position_init();
	position_clock_open(700);
	CHECK(position_clock(&utc, 1700) == POSITION_CLOCK_KEPT && utc == rtc + 1u);
	// a place without its altitude is at sea level
	CHECK(position_fix_for_satellite(&f, 2000) == POSITION_SRC_NONE);
	position_cfg_t c;
	position_get_cfg(&c);
	c.fix_lat = 471234000;
	c.fix_lon = 135678000;
	position_set_cfg(&c, 2000);
	CHECK(position_fix_for_satellite(&f, 2000) == POSITION_SRC_FIXED && f.lat == 471234000 && f.alt_m == 0);
	// the GPS goes first, and sets the clock; without it the clock goes on
	nmea("GPRMC,101500.00,A,4730.0000,N,01330.0000,E,0.0,,221226,,,A", 10000);
	CHECK(position_fix_for_satellite(&f, 10100) == POSITION_SRC_GPS && f.lat == 475000000);
	CHECK(position_clock(&utc, 10100) == POSITION_CLOCK_GPS && utc == 1797757200u + 2u * 86400u + 4500u);
	CHECK(position_utc_fields(&date, &hms, 110000) && date == 221226 && hms == 101640);
	printf("# satelliteSideTest: %d checks, %s\n", checks, failures ? "FAILED" : "PASSED");
	return failures != 0;
}
