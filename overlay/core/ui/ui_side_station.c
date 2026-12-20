// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// ui_side_station.h
#include "ui_side_station.h"

#if CONFIG_SIDE_MENU
#include <string.h>
#include "ui_side.h"
#include "codeplug/codeplug_kv.h"
#include "radio/mode_level.h"

#define STAY_MS		2000u	// its volume can still be set this long after its call
#define TAIL_MS		500u	// the decoded voice still playing after the call
#define STORE_MS	3000u	// quiet this long before the list is written

static struct {
	station_t list[STATION_MAX];	// the one heard last first
	uint8_t n;
	station_t now;		// the one heard; mode RADIO_MODE_AUTO: none
	bool rx;
	uint32_t rx_ms, change_ms;
	bool changed;
} st;

static bool same(const station_t *a, const station_t *b)
{
	return a->mode == b->mode && a->id == b->id && (a->id != 0 || strcmp(a->call, b->call) == 0);
}

// The call sign at the start of a text: "OE1ABC B", "OE1ABC-JOE" and "OE1ABC Joe" are one station
static void call_of(char out[STATION_TEXT + 1], const char *s)
{
	int n = 0;
	while (*s == ' ')
		s++;
	for (; n < STATION_TEXT; s++) {
		char c = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
		if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
			break;
		out[n++] = c;
	}
	memset(out + n, 0, (size_t)(STATION_TEXT + 1 - n));
}

// Who is heard. false: nobody, or it can't be told yet
static bool heard(const radio_view_t *v, station_t *s)
{
	const char *call = "";
	bool rx = false;
	memset(s, 0, sizeof *s);
	s->mode = v->ch.mode;
	if (v->bcast || v->am)
		return false;
	switch (v->ch.mode) {
#if CONFIG_DMR
	case RADIO_MODE_DMR:
		rx = v->state == RS_RX && v->dmr.state != RDMR_IDLE;
		s->id = v->dmr.call.src;
		call = v->dmr.call.src_name[0] != 0 ? v->dmr.call.src_name : v->dmr.alias;
		break;
#endif
#if CONFIG_P25
	case RADIO_MODE_P25:
		rx = (v->p25.flags & RADIO_P25_RX) != 0;
		s->id = v->p25.src;
		call = v->air_src_name;
		break;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
		rx = (v->nxdn.flags & RADIO_NXDN_RX) != 0;
		s->id = v->nxdn.src;
		call = v->air_src_name;
		break;
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF: rx = (v->ysf.flags & RADIO_YSF_RX) != 0; call = v->ysf.src; break;
#endif
#if CONFIG_M17
	case RADIO_MODE_M17: rx = (v->m17.flags & RADIO_M17_RX) != 0; call = v->m17.src; break;
#endif
#if CONFIG_DSTAR
	case RADIO_MODE_DSTAR: rx = v->dstar.rx; call = v->dstar.source; break;
#endif
	default: break;
	}
	if (!rx)
		return false;
	call_of(s->call, call);
	if (s->id != 0 && strpbrk(s->call, "0123456789") == NULL)
		memset(s->call, 0, sizeof s->call);	// a first name: the ID says more
	return s->id != 0 || strlen(s->call) >= 3;
}

static int find(const station_t *s)
{
	for (uint8_t i = 0; i < st.n; i++)
		if (same(&st.list[i], s))
			return i;
	return -1;
}

static uint32_t tick_ms;

static void touch(void)
{
	st.changed = true;
	st.change_ms = tick_ms;
}

static void to_front(uint8_t i)
{
	station_t s = st.list[i];
	memmove(&st.list[1], &st.list[0], i * sizeof s);
	st.list[0] = s;
}

static void apply(void)
{
	int i = st.now.mode != RADIO_MODE_AUTO ? find(&st.now) : -1;
	station_level_set(i < 0 ? 0 : st.list[i].db);
}

void station_tick(const radio_view_t *v, uint32_t now_ms)
{
	station_t s;
	tick_ms = now_ms;
	if (heard(v, &s)) {
		bool again = !st.rx;
		st.rx = true;
		st.rx_ms = now_ms;
		if (st.now.mode == RADIO_MODE_AUTO || !same(&s, &st.now)) {
			st.now = s;
			int i = find(&s);
			if (i > 0)
				to_front((uint8_t)i);	// written with the next change
			apply();
		} else {
			if (s.call[0] != 0)
				memcpy(st.now.call, s.call, sizeof s.call);	// the name came later
			if (again)
				apply();
		}
	} else if (st.now.mode != RADIO_MODE_AUTO) {
		st.rx = false;
		// Another call, not known yet, must not get this one's volume
		if (now_ms - st.rx_ms >= TAIL_MS || v->ch.mode != st.now.mode)
			station_level_set(0);
		if (now_ms - st.rx_ms >= STAY_MS || v->ch.mode != st.now.mode)
			st.now.mode = RADIO_MODE_AUTO;
	}
	if (st.changed && now_ms - st.change_ms >= STORE_MS && v->state != RS_TX) {
		static uint8_t rec[SIDE_STATION_LEN];
		memset(rec, 0, sizeof rec);
		rec[0] = 1;
		rec[1] = st.n;
		for (uint8_t i = 0; i < st.n; i++) {
			uint8_t *p = &rec[2u + i * SIDE_STATION_ROW];
			p[0] = st.list[i].mode;
			p[1] = (uint8_t)st.list[i].db;
			for (int k = 0; k < 4; k++)
				p[2 + k] = (uint8_t)(st.list[i].id >> (8 * k));
			memcpy(p + 6, st.list[i].call, STATION_TEXT);
		}
		st.changed = !ui_svc_side_station_store(rec);	// a write is going on: again later
		st.change_ms = now_ms;
	}
}

void station_load(void)
{
	static uint8_t rec[SIDE_STATION_LEN];
	memset(&st, 0, sizeof st);
	st.now.mode = RADIO_MODE_AUTO;
	if (codeplug_kv_get(SIDE_STATION_KEY, rec, SIDE_STATION_LEN) != (int)SIDE_STATION_LEN || rec[0] != 1)
		return;
	for (uint8_t i = 0; i < rec[1] && i < STATION_MAX; i++) {
		const uint8_t *p = &rec[2u + i * SIDE_STATION_ROW];
		station_t s = { .mode = p[0], .db = (int8_t)p[1] };
		s.id = p[2] | (uint32_t)p[3] << 8 | (uint32_t)p[4] << 16 | (uint32_t)p[5] << 24;
		char t[STATION_TEXT + 1] = { 0 };
		memcpy(t, p + 6, STATION_TEXT);
		call_of(s.call, t);
		if (s.mode < RADIO_MODE_AUTO && s.db != 0 && s.db % STATION_DB_STEP == 0 && s.db >= -STATION_DB_MAX &&
		    s.db <= STATION_DB_MAX && (s.id != 0 || s.call[0] != 0))
			st.list[st.n++] = s;
	}
}

bool station_heard(void) { return st.now.mode != RADIO_MODE_AUTO; }

int station_heard_db(void)
{
	int i = station_heard() ? find(&st.now) : -1;
	return i < 0 ? 0 : st.list[i].db;
}

static int clamp(int db) { return db > STATION_DB_MAX ? STATION_DB_MAX : db < -STATION_DB_MAX ? -STATION_DB_MAX : db; }

const station_t *station_step(int dir)
{
	if (!station_heard())
		return NULL;
	int i = find(&st.now), db = clamp((i < 0 ? 0 : st.list[i].db) + dir * STATION_DB_STEP);
	if (i < 0) {		// the one not heard for longest makes room
		if (st.n < STATION_MAX)
			st.n++;
		memmove(&st.list[1], &st.list[0], (st.n - 1u) * sizeof st.list[0]);
	} else {
		to_front((uint8_t)i);
	}
	st.now.db = (int8_t)db;
	st.list[0] = st.now;
	if (db == 0)		// normal: nothing to keep
		station_remove(0);
	touch();
	if (st.rx)
		station_level_set((int8_t)db);
	return &st.now;
}

uint8_t station_count(void) { return st.n; }
const station_t *station_at(uint8_t i) { return &st.list[i]; }

void station_change(uint8_t i, int dir)
{
	int db = st.list[i].db + dir * STATION_DB_STEP;
	st.list[i].db = (int8_t)clamp(db != 0 ? db : dir * STATION_DB_STEP);	// 0 would be no entry: OK takes it out
	touch();
	apply();
}

void station_remove(uint8_t i)
{
	st.n--;
	memmove(&st.list[i], &st.list[i + 1u], (st.n - i) * sizeof st.list[0]);
	touch();
	apply();
}
#endif
