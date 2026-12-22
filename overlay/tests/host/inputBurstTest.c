// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The 1750 Hz key (core/input/input_engine.c): SK1 (the side menu's up) pressed under the PTT sends ACT_TONE_BURST
// DOWN / UP for its hold and no menu step; without the PTT it is the menu key as before
#include <stdio.h>
#include "input/input_engine.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { K_PTT, K_SK1, K_SK2 };
static const keymap_entry_t keymap[] = {
	{ K_PTT, ACT_PTT, ACT_PTT, true, false, 0 },
	{ K_SK1, ACT_MENU_UP, ACT_MONITOR_TOGGLE, false, false, 0 },
	{ K_SK2, ACT_MENU_DOWN, ACT_SCAN, false, false, 0 },
};
static input_event_t evs[64];
static int nev;
static input_engine_t e;
static uint32_t now = 5000, keys;

static void emit(const input_event_t *ev, void *ctx) { (void)ctx; if (nev < 64) evs[nev++] = *ev; }
static void run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += INPUT_SCAN_MS) input_engine_step(&e, keys, 0, now += INPUT_SCAN_MS, emit, NULL); }
static int count(uint8_t a, uint8_t g) { int n = 0; for (int i = 0; i < nev; i++) n += evs[i].action == a && evs[i].gesture == g; return n; }

int main(void)
{
	input_engine_init(&e, keymap, 3, now);
	run(50);
	// SK1 alone: the menu step
	keys = 1u << K_SK1; run(100); keys = 0; run(100);
	CHECK(count(ACT_MENU_UP, GESTURE_PRESS) == 1 && count(ACT_TONE_BURST, GESTURE_DOWN) == 0);
	// under the PTT, held past the long press: the tone for the hold, no menu step, no monitor
	nev = 0;
	keys = 1u << K_PTT; run(100);
	keys |= 1u << K_SK1; run(100);
	CHECK(count(ACT_TONE_BURST, GESTURE_DOWN) == 1 && count(ACT_TONE_BURST, GESTURE_UP) == 0);
	run(2000);
	CHECK(count(ACT_MONITOR_TOGGLE, GESTURE_LONG) == 0);
	keys &= ~(1u << K_SK1); run(100);
	CHECK(count(ACT_TONE_BURST, GESTURE_UP) == 1 && count(ACT_MENU_UP, GESTURE_PRESS) == 0);
	// the PTT let go first: the tone ends with SK1, still no menu step
	nev = 0;
	keys |= 1u << K_SK1; run(100);
	keys &= ~(1u << K_PTT); run(100);
	keys = 0; run(100);
	CHECK(count(ACT_TONE_BURST, GESTURE_DOWN) == 1 && count(ACT_TONE_BURST, GESTURE_UP) == 1 && count(ACT_MENU_UP, GESTURE_PRESS) == 0);
	// SK2 under the PTT is still SK2
	nev = 0;
	keys = 1u << K_PTT; run(100); keys |= 1u << K_SK2; run(100); keys = 1u << K_PTT; run(100); keys = 0; run(100);
	CHECK(count(ACT_MENU_DOWN, GESTURE_PRESS) == 1 && count(ACT_TONE_BURST, GESTURE_DOWN) == 0);
	printf("# inputBurstTest: %d checks, %s\n", checks, failures ? "FAILED" : "PASSED");
	return failures != 0;
}
