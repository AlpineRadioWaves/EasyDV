// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// EasyDV: the messenger (ui_chat.h). The chats are one log in RAM, oldest first: each record a header, then its text.
// A new one past the room drops the oldest. A chat is every record with the same station: the call sign without its
// SSID (so DMR and APRS from one person are one chat), else the DMR ID, or the talk group. Its color says how a
// message went: blue DMR, green APRS (as iMessage and SMS); received ones are gray.
//   MESSENGER   the chats, the newest first: OK opens, * a new one, # twice deletes one
//   a chat      Up / Down / the knob scroll, the keys type (held: the digit), OK sends, Back deletes a character
//               (an empty line: out), # the quick texts, * DMR / APRS
//   NEW         the call sign or DMR ID, * DMR / APRS, OK starts the chat
// A message arriving sounds NM in Morse (Settings > Sound > Message tone) and, on Home, says who wrote it: OK reads it.
#include "config.h"
#include "ui_nav.h"
#if UI_CHAT
#include <string.h>
#include "ui_chat.h"
#include "fmt.h"
#include "gfx.h"
#include "hal_time.h"
#include "ui_side.h"
#include "codeplug/codeplug_kv.h"
#if CONFIG_APRS
#include "ui_svc_aprs.h"
#include "aprs/aprs_fmt.h"
#endif

#define POOL		2304u	// bytes of the log
#define RECS		64u	// records at most
#define CALL_LEN	10u	// "Q0ABC-15" and its 0
#define CHATS		12u	// chats the list shows
#define TEXT_MAX	UI_MSG_TEXT_MAX
#ifdef APRS_MSG_TEXT_MAX
#define APRS_TEXT	APRS_MSG_TEXT_MAX
#else
#define APRS_TEXT	67u
#endif

enum { F_APRS = 1, F_OUT = 2, F_GROUP = 4, F_UNREAD = 8 };
enum { ST_WAIT, ST_SENT, ST_DONE, ST_FAIL };	// ours: on its way, sent (nothing confirms it), delivered, not
enum { VIA_DMR, VIA_APRS };

typedef struct {
	uint8_t len;		// the record's bytes, header and text with its 0
	uint8_t flags;
	uint8_t state;
	uint8_t seq;		// ours: which one an answer is about
	uint32_t id;		// DMR: the station's ID (0 unknown), or the talk group
	uint32_t ms;
	char call[CALL_LEN];	// the call sign as heard or sent to (APRS with its SSID), "" unknown
} rec_t;

static uint8_t pool[POOL];
static uint16_t used;
static uint16_t at[RECS];	// each record's offset, oldest first
static uint8_t n_rec;
static uint8_t seq_next = 1;
static uint16_t serial;		// moves with every change (the screens redraw)

static rec_t *rec(uint8_t i) { return (rec_t *)(void *)&pool[at[i]]; }
static const char *rec_text(uint8_t i) { return (const char *)&pool[at[i] + sizeof(rec_t)]; }

static void drop_oldest(void)
{
	uint8_t len = rec(0)->len;
	memmove(pool, pool + len, used - len);
	used = (uint16_t)(used - len);
	for (uint8_t i = 1; i < n_rec; i++)
		at[i - 1u] = (uint16_t)(at[i] - len);
	n_rec--;
}

static rec_t *add(uint8_t flags, uint32_t id, const char *call, const char *text)
{
	size_t tl = strlen(text);
	if (tl > TEXT_MAX)
		tl = TEXT_MAX;
	uint16_t len = (uint16_t)(sizeof(rec_t) + tl + 1u);
	len = (uint16_t)((len + 3u) & ~3u);	// the next header aligned
	while (n_rec > 0 && (n_rec >= RECS || used + len > POOL))
		drop_oldest();
	rec_t *r = (rec_t *)(void *)&pool[used];
	memset(r, 0, len);
	r->len = (uint8_t)len;
	r->flags = flags;
	r->state = ST_WAIT;
	r->seq = seq_next++;
	r->id = id;
	r->ms = hal_millis();
	if (call)
		str_copy(r->call, sizeof r->call, call);
	memcpy((char *)r + sizeof(rec_t), text, tl);
	at[n_rec++] = used;
	used = (uint16_t)(used + len);
	serial++;
	return r;
}

static rec_t *find_seq(uint8_t seq)
{
	for (uint8_t i = 0; i < n_rec; i++)
		if (rec(i)->seq == seq)
			return rec(i);
	return NULL;
}

static uint8_t dmr_wait, aprs_wait;	// the record of ours an answer is about (0 none)
#if CONFIG_APRS
static bool aprs_primed;
#endif

void ui_chat_reset(void)
{
	used = 0;
	n_rec = 0;
	dmr_wait = aprs_wait = 0;
#if CONFIG_APRS
	aprs_primed = false;
#endif
	serial++;
}

// ---- who: the call sign and name of a DMR ID, the ID of a call sign ----

static void upper(char *s)
{
	for (; *s; s++)
		if (*s >= 'a' && *s <= 'z')
			*s = (char)(*s - 'a' + 'A');
}

// The ID database's "CALL Name ..." split: the call sign, the first name
static bool id_text(uint32_t id, char *call, size_t clen, char *name, size_t nlen)
{
	if (call)
		call[0] = 0;
	if (name)
		name[0] = 0;
	char t[52];
	if (id == 0 || !ui_svc_id_text(id, t, sizeof t))
		return false;
	char *sp = strchr(t, ' ');
	if (sp)
		*sp++ = 0;
	if (call)
		str_copy(call, clen, t);
	if (name && sp) {
		char *e = strchr(sp, ' ');
		if (e)
			*e = 0;
		str_copy(name, nlen, sp);
	}
	return true;
}

static void base_call(const char *call, char *out, size_t len)
{
	str_copy(out, len, call);
	char *d = strchr(out, '-');
	if (d)
		*d = 0;
	upper(out);
}

static uint32_t call_id(const char *call)
{
	char b[CALL_LEN];
	base_call(call, b, sizeof b);
	return b[0] ? ui_svc_call_id(b) : 0;
}

static bool all_digits(const char *s)
{
	if (!*s)
		return false;
	for (; *s; s++)
		if (*s < '0' || *s > '9')
			return false;
	return true;
}

// The chat a record belongs to: "TG232", the call sign without SSID, or "#2320001"
static void key_of(const rec_t *r, char *out, size_t len)
{
	sbuf_t b;
	sb_init(&b, out, len);
	if (r->flags & F_GROUP) {
		sb_str(&b, "TG");
		sb_u32(&b, r->id, 1);
	} else if (r->call[0]) {
		base_call(r->call, out, len);
	} else {
		sb_chr(&b, '#');
		sb_u32(&b, r->id, 1);
	}
}

// ---- the chat open now ----

static struct {
	char key[CALL_LEN + 2];
	char call[CALL_LEN];	// APRS sends here (with the SSID heard), DMR shows it
	char name[12];
	uint32_t id;		// DMR sends here
	bool group;
	uint8_t via;
	uint8_t scroll;		// messages scrolled back from the newest
} cur;

static char line[TEXT_MAX + 1];	// what is typed in the chat
static uint8_t line_len;

static void cur_from_key(const char *key)
{
	memset(&cur, 0, sizeof cur);
	str_copy(cur.key, sizeof cur.key, key);
	bool via_set = false;
	for (int i = (int)n_rec - 1; i >= 0; i--) {
		const rec_t *r = rec((uint8_t)i);
		char k[sizeof cur.key];
		key_of(r, k, sizeof k);
		if (strcmp(k, key) != 0)
			continue;
		if (!via_set) {
			cur.via = (r->flags & F_APRS) ? VIA_APRS : VIA_DMR;
			cur.group = (r->flags & F_GROUP) != 0;
			via_set = true;
		}
		if (!cur.id && !(r->flags & F_APRS) && r->id)
			cur.id = r->id;
		if (!cur.call[0] && r->call[0] && (r->flags & F_APRS))
			str_copy(cur.call, sizeof cur.call, r->call);
	}
	if (!cur.call[0] && key[0] != '#' && !cur.group)
		str_copy(cur.call, sizeof cur.call, key);
	if (!cur.group) {
		if (!id_text(cur.id ? cur.id : call_id(cur.call), NULL, 0, cur.name, sizeof cur.name) && cur.id == 0)
			cur.name[0] = 0;
		if (!cur.call[0] && cur.id)
			id_text(cur.id, cur.call, sizeof cur.call, NULL, 0);
	}
	upper(cur.name);
}

static void mark_read(const char *key)
{
	for (uint8_t i = 0; i < n_rec; i++) {
		rec_t *r = rec(i);
		char k[sizeof cur.key];
		if (!(r->flags & F_UNREAD))
			continue;
		key_of(r, k, sizeof k);
		if (strcmp(k, key) == 0) {
			r->flags &= (uint8_t)~F_UNREAD;
			serial++;
		}
	}
}

uint16_t ui_chat_unread(void)
{
	uint16_t n = 0;
	for (uint8_t i = 0; i < n_rec; i++)
		n += (rec(i)->flags & F_UNREAD) ? 1u : 0u;
	return n;
}

// ---- colors and small pieces ----

#define C_DMR	RGB565(0x0A, 0x84, 0xFF)	// iMessage blue
#define C_APRS	RGB565(0x30, 0xC0, 0x50)	// SMS green
#define C_THEM	RGB565(0x3A, 0x3A, 0x3E)
#define C_WHITE	RGB565(0xFF, 0xFF, 0xFF)
#define C_FAIL	RGB565(0xFF, 0x50, 0x40)

static color_t via_color(uint8_t via) { return via == VIA_APRS ? C_APRS : C_DMR; }
static const char *via_name(uint8_t via) { return via == VIA_APRS ? "APRS" : "DMR"; }

static void chat_age(sbuf_t *b, uint32_t ms)
{
	uint32_t m = (hal_millis() - ms) / 60000u;
	if (m == 0)
		sb_str(b, "NOW");
	else if (m < 60) {
		sb_u32(b, m, 1);
		sb_str(b, "M");
	} else if (m < 24u * 60u) {
		sb_u32(b, m / 60u, 1);
		sb_str(b, "H");
	} else {
		sb_u32(b, m / (24u * 60u), 1);
		sb_str(b, "D");
	}
}

static void line_seg(int x0, int y0, int x1, int y1, color_t c)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
	int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
	for (;;) {
		gfx_pixel(x0, y0, c);
		gfx_pixel(x0, y0 + 1, c);
		if (x0 == x1 && y0 == y1)
			break;
		int e2 = 2 * e;
		if (e2 > -dy) { e -= dy; x0 += sx; }
		if (e2 < dx) { e += dx; y0 += sy; }
	}
}

// A check mark h high with its top left at x, y; its width back
static int tick(int x, int y, int h, bool first_stroke, color_t c)
{
	int w = h * 3 / 4;
	if (first_stroke)
		line_seg(x, y + h / 2, x + w / 3, y + h - 3, c);
	line_seg(x + w / 3, y + h - 3, x + w, y + 1, c);
	return w;
}

// How ours went, right aligned at x: one check sent, two delivered (the second without its short stroke, overlapping
// as on a phone), ... on its way, ! not delivered. Its width back
static int state_mark(const rec_t *r, int x, int y, int h, color_t c)
{
	int w = h * 3 / 4;
	switch (r->state) {
	case ST_DONE:
		tick(x - w - w / 2, y, h, true, c);
		tick(x - w, y, h, false, c);
		return w + w / 2;
	case ST_SENT:
		return tick(x - w, y, h, true, c);
	case ST_FAIL:
		gfx_text(ui_layout.tiny, x - gfx_text_width(ui_layout.tiny, "!"), y, "!", C_FAIL);
		return gfx_text_width(ui_layout.tiny, "!");
	default:
		gfx_text(ui_layout.tiny, x - gfx_text_width(ui_layout.tiny, "..."), y, "...", c);
		return gfx_text_width(ui_layout.tiny, "...");
	}
}

// Lines of text that fit max_w: their starts and lengths; words move to the next line, a longer word is cut
#define WRAP_MAX	12
static uint8_t wrap(const font_t *f, const char *s, int max_w, uint16_t st[WRAP_MAX], uint8_t ln[WRAP_MAX])
{
	uint8_t n = 0;
	size_t len = strlen(s), p = 0;
	char buf[TEXT_MAX + 1];
	while (p < len && n < WRAP_MAX) {
		while (p < len && s[p] == ' ')
			p++;
		size_t best = 0, q = p;
		while (q < len) {
			size_t e = q;
			while (e < len && s[e] != ' ')
				e++;
			memcpy(buf, s + p, e - p);
			buf[e - p] = 0;
			if (gfx_text_width(f, buf) > max_w)
				break;
			best = e - p;
			q = e + 1u;
		}
		if (best == 0) {	// one word too long: as many characters as fit
			size_t k = 1;
			while (p + k < len) {
				memcpy(buf, s + p, k + 1u);
				buf[k + 1u] = 0;
				if (gfx_text_width(f, buf) > max_w)
					break;
				k++;
			}
			best = k;
		}
		st[n] = (uint16_t)p;
		ln[n] = (uint8_t)best;
		n++;
		p += best;
	}
	return n;
}

// ---- quick texts ----

static char quick[SIDE_QUICK_MAX][SIDE_QUICK_TEXT + 1];
static uint8_t n_quick;

static void quick_load(void)
{
	static const char *const own[] = { "QRV?", "73", "QRX 5 min", "On my way", "Call me", "Where are you?", "OK",
		"Thanks" };
	uint8_t v[SIDE_QUICK_LEN];
	n_quick = 0;
	if (codeplug_kv_get(SIDE_QUICK_KEY, v, sizeof v) == (int)SIDE_QUICK_LEN && v[0] == 1u && v[1] <= SIDE_QUICK_MAX) {
		for (uint8_t i = 0; i < v[1]; i++) {
			memcpy(quick[n_quick], &v[4u + i * SIDE_QUICK_TEXT], SIDE_QUICK_TEXT);
			quick[n_quick][SIDE_QUICK_TEXT] = 0;
			if (quick[n_quick][0])
				n_quick++;
		}
		return;
	}
	for (uint8_t i = 0; i < sizeof own / sizeof own[0]; i++)
		str_copy(quick[n_quick++], sizeof quick[0], own[i]);
}

// ---- typing: the keys as on a phone ----

static int8_t tap_key = -1;
static uint8_t tap_idx;
static uint32_t tap_ms;
#define TAP_MS	1000u

// A key's characters: letters (the case of the text so far), the digit, the letters in the other case
static char tap_char(uint8_t k, uint8_t idx, bool lower, bool calls)
{
	static const char *const keys[10] = { " 0", ".,?!-'/:()@&1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7",
		"TUV8", "WXYZ9" };
	const char *set = keys[k];
	if (calls) {	// a call sign: no space, no lower case
		if (k == 0)
			return '0';
		if (k == 1)
			return idx % 2u ? '1' : '-';
	}
	uint8_t n = (uint8_t)strlen(set);
	if (!(set[0] >= 'A' && set[0] <= 'Z'))
		return set[idx % n];
	uint8_t cyc = calls ? n : (uint8_t)(2u * n - 1u);
	idx %= cyc;
	char c = idx < n ? set[idx] : set[idx - n];
	if (c >= 'A' && c <= 'Z' && lower != (idx >= n))
		c = (char)(c - 'A' + 'a');
	return c;
}

static uint8_t tap_cycle(uint8_t k, bool calls)
{
	if (calls)
		return k == 0 ? 1 : k == 1 ? 2 : (uint8_t)(k == 7 || k == 9 ? 5 : 4);
	return k == 0 ? 2 : k == 1 ? 13 : (uint8_t)(k == 7 || k == 9 ? 9 : 7);
}

// A digit key on buf (len characters, max): true when it typed
static bool tap(char *buf, uint8_t *len, uint8_t max, const input_event_t *ev, bool calls)
{
	if (ev->action < ACT_DIGIT_0 || ev->action > ACT_DIGIT_9)
		return false;
	if (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_LONG)
		return false;
	uint8_t k = (uint8_t)(ev->action - ACT_DIGIT_0);
	uint32_t now = hal_millis();
	if (ev->gesture == GESTURE_LONG) {
		if (*len > 0 && tap_key == (int8_t)k && now - tap_ms < TAP_MS)
			(*len)--;	// the press before it typed its first character: the digit instead
		if (*len < max)
			buf[(*len)++] = (char)('0' + k);
		tap_key = -1;
	} else if (tap_key == (int8_t)k && *len > 0 && now - tap_ms < TAP_MS) {
		tap_idx = (uint8_t)((tap_idx + 1u) % tap_cycle(k, calls));
		buf[*len - 1u] = tap_char(k, tap_idx, !calls, calls);
		if (!calls) {	// the first letter of a sentence in capitals
			bool start = *len == 1u || (*len >= 3u && strchr(".?!", buf[*len - 3u]) && buf[*len - 2u] == ' ');
			char c = tap_char(k, tap_idx, !start, false);
			buf[*len - 1u] = c;
		}
	} else {
		if (*len >= max) {
			ui_toast("FULL");
			return true;
		}
		tap_idx = 0;
		bool start = calls || *len == 0 || (*len >= 2u && strchr(".?!", buf[*len - 2u]) && buf[*len - 1u] == ' ');
		buf[(*len)++] = tap_char(k, 0, !start, calls);
		tap_key = (int8_t)k;
	}
	buf[*len] = 0;
	tap_ms = now;
	ui_dirty();
	return true;
}

// ---- sending ----

static uint8_t line_max(void)
{
	return cur.via == VIA_APRS ? (uint8_t)APRS_TEXT : (uint8_t)TEXT_MAX;
}

static void send_line(void)
{
	if (line_len == 0)
		return;
	if (cur.via == VIA_DMR) {
		uint32_t id = cur.id ? cur.id : call_id(cur.call);
		if (id == 0) {
			ui_toast("NO DMR ID FOR THIS CALL");
			return;
		}
		if (dmr_wait) {
			ui_toast("WAIT: ONE IS ON ITS WAY");
			return;
		}
		if (!(ui_svc_features() & UI_FEAT_SMS) || !ui_svc_msg_send(id, cur.group, line)) {
			ui_toast("DMR MESSAGES: NOT NOW");
			return;
		}
		cur.id = id;
		rec_t *r = add(F_OUT | (cur.group ? F_GROUP : 0), id, cur.group ? NULL : cur.call, line);
		dmr_wait = r->seq;
	} else {
#if CONFIG_APRS
		if (cur.group || !cur.call[0] || all_digits(cur.call)) {
			ui_toast("APRS NEEDS A CALL SIGN");
			return;
		}
		if (aprs_wait) {
			ui_toast("WAIT: ONE IS ON ITS WAY");
			return;
		}
		if (!ui_svc_aprs_send_message(cur.call, line, APRS_MSG_ACK)) {
			ui_toast("APRS: NOT NOW");
			return;
		}
		rec_t *r = add(F_OUT | F_APRS, 0, cur.call, line);
		aprs_wait = r->seq;
#else
		ui_toast("APRS: NOT IN THIS BUILD");
		return;
#endif
	}
	line_len = 0;
	line[0] = 0;
	cur.scroll = 0;
	ui_dirty();
}

void ui_chat_dmr_sent(bool ok, bool confirmed)
{
	rec_t *r = dmr_wait ? find_seq(dmr_wait) : NULL;
	dmr_wait = 0;
	if (r) {
		r->state = !ok ? ST_FAIL : confirmed ? ST_DONE : ST_SENT;
		serial++;
		ui_dirty();
	}
	if (r && !ok)
		ui_toast("NOT DELIVERED: SEND AGAIN");
}

// ---- arriving ----

static bool on_chat_of(const char *key)
{
	return ui_frame()->scr == SCR_CHAT && strcmp(cur.key, key) == 0;
}

static void arrived(rec_t *r)
{
	char key[sizeof cur.key];
	key_of(r, key, sizeof key);
	if (ui_st.message_tone)
		ui_svc_beep(UI_BEEP_MESSAGE);	// NM in Morse (beep.c)
	if (ui_st.vibrate)
		ui_svc_vibrate(UI_VIBE_MESSAGE);
	if (on_chat_of(key)) {
		r->flags &= (uint8_t)~F_UNREAD;
		cur.scroll = 0;
	} else if (ui_depth() == 0u) {	// on Home
		cur_from_key(key);
		ui_push(SCR_CHAT_NEW, 0);
	} else {
		static char t[32];	// the toast keeps the pointer
		sbuf_t b;
		sb_init(&b, t, sizeof t);
		sb_str(&b, "MESSAGE: ");
		sb_str(&b, r->call[0] ? r->call : key);
		ui_toast(t);
	}
	ui_dirty();
}

void ui_chat_dmr_rx(void)
{
	ui_msg_t m;
	if (!ui_svc_msg_get(0, &m))
		return;
	ui_svc_msg_read(0);
	char call[CALL_LEN] = "";
	if (m.group)
		call[0] = 0;
	else
		id_text(m.src, call, sizeof call, NULL, 0);
	rec_t *r = add(F_UNREAD | (m.group ? F_GROUP : 0), m.group ? m.dst : m.src, call, m.text);
	r->state = ST_DONE;
	arrived(r);
}

#if CONFIG_APRS
static uint32_t aprs_seen_ms;
static char aprs_seen_from[CALL_LEN];
#endif

void ui_chat_poll(void)
{
#if CONFIG_APRS
	aprs_msg_t m;
	bool have = ui_svc_aprs_msg_count() > 0 && ui_svc_aprs_msg(0, &m, false);
	if (!aprs_primed) {	// what the engine had before: not new
		aprs_primed = true;
		if (have) {
			aprs_seen_ms = m.ms;
			str_copy(aprs_seen_from, sizeof aprs_seen_from, m.from);
		}
	} else if (have && (m.ms != aprs_seen_ms || strcmp(m.from, aprs_seen_from) != 0)) {
		aprs_seen_ms = m.ms;
		str_copy(aprs_seen_from, sizeof aprs_seen_from, m.from);
		ui_svc_aprs_msg(0, &m, true);
		rec_t *r = add(F_APRS | F_UNREAD, 0, m.from, m.text);
		r->state = ST_DONE;
		arrived(r);
	}
	if (aprs_wait) {
		aprs_view_t v;
		if (ui_svc_aprs_view(&v) && !v.msg_pending) {
			rec_t *r = find_seq(aprs_wait);
			aprs_wait = 0;
			if (r) {
				r->state = v.msg_acked ? ST_DONE : ST_FAIL;
				serial++;
				ui_dirty();
			}
		}
	}
#endif
	static uint16_t drawn;
	if (drawn != serial) {
		drawn = serial;
		uint8_t s = ui_frame()->scr;
		if (s == SCR_CHATS || s == SCR_CHAT)
			ui_dirty();
	}
}

// ======================= MESSENGER: the chats =======================

typedef struct {
	char key[CALL_LEN + 2];
	uint8_t last;		// the newest record
	uint8_t unread;
} chat_t;
static chat_t chats[CHATS];
static uint8_t n_chats;
static uint8_t sel, list_top;
static uint32_t del_ms;

static void chats_build(void)
{
	n_chats = 0;
	for (int i = (int)n_rec - 1; i >= 0; i--) {
		char k[CALL_LEN + 2];
		key_of(rec((uint8_t)i), k, sizeof k);
		uint8_t j;
		for (j = 0; j < n_chats && strcmp(chats[j].key, k) != 0; j++)
			;
		if (j == n_chats) {
			if (n_chats >= CHATS)
				continue;
			str_copy(chats[j].key, sizeof chats[j].key, k);
			chats[j].last = (uint8_t)i;
			chats[j].unread = 0;
			n_chats++;
		}
		if (rec((uint8_t)i)->flags & F_UNREAD)
			chats[j].unread++;
	}
	if (sel >= n_chats)
		sel = n_chats ? (uint8_t)(n_chats - 1u) : 0;
}

static void chats_enter(void)
{
	sel = 0;
	list_top = 0;
	chats_build();
}

static void chats_draw(void)
{
	const font_t *f = ui_layout.small, *t = ui_layout.tiny;
	const side_colors_t *c = side_colors;
	char buf[40], title[12];
	sbuf_t b;
	chats_build();
	gfx_clear(ui_col.bg);
	uint16_t un = ui_chat_unread();
	sb_init(&b, title, sizeof title);
	if (un) {
		sb_u32(&b, un, 1);
		sb_str(&b, " NEW");
	}
	int y = ui_draw_top(ui_view(), &ui_st, "Messenger", title) + 1;
	int w = gfx_width(), bottom = ui_layout.hint_y - 1;
	if (n_chats == 0) {
		const char *e = "NO MESSAGES YET";
		gfx_text(f, (w - gfx_text_width(f, e)) / 2, (y + bottom) / 2 - f->h, e, ui_col.dim);
		e = "* WRITES ONE";
		gfx_text(t, (w - gfx_text_width(t, e)) / 2, (y + bottom) / 2 + 2, e, ui_col.dim);
		ui_draw_bottom(&ui_st, "* New  Back");
		ui_draw_banner(&ui_st);
		return;
	}
	int row_h = f->h + t->h + 5;
	uint8_t rows = (uint8_t)((bottom - y) / row_h);
	if (rows == 0)
		rows = 1;
	if (sel < list_top)
		list_top = sel;
	if (sel >= list_top + rows)
		list_top = (uint8_t)(sel - rows + 1u);
	for (uint8_t i = list_top; i < n_chats && i < list_top + rows; i++, y += row_h) {
		const chat_t *ch = &chats[i];
		const rec_t *r = rec(ch->last);
		uint8_t via = (r->flags & F_APRS) ? VIA_APRS : VIA_DMR;
		if (i == sel) {
			gfx_fill(0, y, w, row_h - 1, c->soft);
			gfx_fill(0, y, 3, row_h - 1, c->accent);
		}
		// the name: the call sign (or the ID or talk group), the first name beside it
		const char *who = ch->key;
		char call[CALL_LEN], name[12];
		name[0] = 0;
		if (who[0] == '#') {
			uint32_t id = r->id;
			if (id_text(id, call, sizeof call, name, sizeof name))
				who = call;
		} else if (!(r->flags & F_GROUP)) {
			id_text(r->id && !(r->flags & F_APRS) ? r->id : call_id(who), NULL, 0, name, sizeof name);
		}
		upper(name);
		sb_init(&b, buf, sizeof buf);
		if (who[0] == 'T' && who[1] == 'G' && (r->flags & F_GROUP)) {
			sb_str(&b, "TG ");
			sb_str(&b, who + 2);
		} else {
			sb_str(&b, who);
		}
		int x = 6;
		x = gfx_text(f, x, y + 1, buf, ch->unread ? c->accent : c->text) + 4;
		if (name[0])
			gfx_text(t, x, y + 1 + f->h - t->h, name, c->text);
		// right: the age, how it went, the unread count
		sb_init(&b, buf, sizeof buf);
		chat_age(&b, r->ms);
		int rx = w - 3 - gfx_text_width(t, buf);
		gfx_text(t, rx, y + 2, buf, ui_col.dim);
		rx -= gfx_text_width(t, via_name(via)) + 10;
		gfx_pill(t, rx, y + 1, t->h + 2, via_name(via), C_WHITE, via_color(via));
		// under it the newest message, "You:" for ours
		sb_init(&b, buf, sizeof buf);
		if (r->flags & F_OUT)
			sb_str(&b, "YOU: ");
		sb_str(&b, rec_text(ch->last));
		int px = 6, pw = w - px - 4;
		if (ch->unread) {
			char n[6];
			sbuf_t nb;
			sb_init(&nb, n, sizeof n);
			sb_u32(&nb, ch->unread, 1);
			int pwid = gfx_text_width(t, n) + 8;
			gfx_pill(t, w - 3 - pwid, y + f->h + 2, t->h + 2, n, c->bg, c->accent);
			pw -= pwid + 4;
		}
		char fit[40];
		gfx_text_fit(t, buf, pw, fit, sizeof fit);
		gfx_text(t, px, y + f->h + 3, fit, ch->unread ? c->text : c->gray);
		gfx_hline(0, y + row_h - 1, w, c->panel);
	}
	ui_draw_bottom(&ui_st, del_ms && hal_millis() - del_ms < 2000u ? "# again deletes" : "OK Open  * New  # Del");
	ui_draw_banner(&ui_st);
}

static void delete_chat(const char *key)
{
	for (int i = (int)n_rec - 1; i >= 0; i--) {
		char k[CALL_LEN + 2];
		key_of(rec((uint8_t)i), k, sizeof k);
		if (strcmp(k, key) != 0)
			continue;
		uint8_t len = rec((uint8_t)i)->len;
		uint16_t off = at[i];
		memmove(pool + off, pool + off + len, used - off - len);
		used = (uint16_t)(used - len);
		for (uint8_t j = (uint8_t)i; j + 1u < n_rec; j++)
			at[j] = (uint16_t)(at[j + 1u] - len);
		n_rec--;
	}
	serial++;
}

static void open_chat(const char *key)
{
	cur_from_key(key);
	line_len = 0;
	line[0] = 0;
	ui_push(SCR_CHAT, 0);
}

// APRS RADAR's #: a chat with a station by APRS, to the call sign with its SSID
void ui_chat_open_aprs(const char *call)
{
	char key[sizeof cur.key];
	base_call(call, key, sizeof key);
	cur_from_key(key);
	cur.via = VIA_APRS;
	str_copy(cur.call, sizeof cur.call, call);
	upper(cur.call);
	line_len = 0;
	line[0] = 0;
	ui_push(SCR_CHAT, 0);
}

static bool chats_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	int d = 0;
	if (ev->action == ACT_ENC_STEP && ev->gesture == GESTURE_DOWN)
		d = ev->value > 0 ? 1 : -1;
	else if (press && (ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN))
		d = ev->action == ACT_NAV_DOWN ? 1 : -1;
	if (d) {
		if (n_chats && ((d > 0 && sel + 1u < n_chats) || (d < 0 && sel > 0)))
			sel = (uint8_t)(sel + d);
		ui_dirty();
		return true;
	}
	bool held_sym = ev->gesture == GESTURE_LONG && (ev->action == ACT_QUICK || ev->action == ACT_CONTEXT);
	if (ev->gesture != GESTURE_PRESS && !held_sym)
		return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT;
	switch (ev->action) {
	case ACT_SELECT:
		if (n_chats)
			open_chat(chats[sel].key);
		return true;
	case ACT_QUICK:
		ui_push(SCR_CHAT_TO, 0);
		return true;
	case ACT_CONTEXT:
		if (!n_chats)
			return true;
		if (del_ms && hal_millis() - del_ms < 2000u) {
			delete_chat(chats[sel].key);
			del_ms = 0;
			chats_build();
		} else {
			del_ms = hal_millis();
		}
		ui_dirty();
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ui_chats_screen = {
	.name = "messenger", .flags = SF_FIELD, .prefix = TRN(EASY_CHAT, "Messenger"),
	.draw = chats_draw, .key = chats_key, .enter = chats_enter,
};

// ======================= a chat =======================

static void chat_enter(void)
{
	cur.scroll = 0;
	tap_key = -1;
	mark_read(cur.key);
}

static int input_h(void) { return ui_layout.small->h + 6; }

// The bubbles on the screen now, the newest first: laid out once, filled, then written (the screen has 16 colors a
// frame: the bubbles' blue and green go in before the text's shades take the rest)
#define SHOWN_MAX	12
typedef struct {
	uint8_t rec, lines;
	int16_t x, y, w, h;
} bubble_t;

static uint8_t layout(bubble_t *bb, int top, int bottom, int w)
{
	const font_t *f = ui_layout.small, *t = ui_layout.tiny;
	int maxw = w * 3 / 4 - 12, y = bottom;
	uint8_t skip = cur.scroll, n_b = 0;
	for (int i = (int)n_rec - 1; i >= 0 && y > top && n_b < SHOWN_MAX; i--) {
		const rec_t *r = rec((uint8_t)i);
		char k[sizeof cur.key];
		key_of(r, k, sizeof k);
		if (strcmp(k, cur.key) != 0)
			continue;
		if (skip) {
			skip--;
			continue;
		}
		const char *s = rec_text((uint8_t)i);
		uint16_t st[WRAP_MAX];
		uint8_t ln[WRAP_MAX];
		uint8_t n = wrap(f, s, maxw, st, ln);
		int tw = 0;
		char l[TEXT_MAX + 1];
		for (uint8_t j = 0; j < n; j++) {
			memcpy(l, s + st[j], ln[j]);
			l[ln[j]] = 0;
			int lw = gfx_text_width(f, l);
			if (lw > tw)
				tw = lw;
		}
		char meta[12];
		sbuf_t b;
		sb_init(&b, meta, sizeof meta);
		chat_age(&b, r->ms);
		int mw = gfx_text_width(t, meta) + ((r->flags & F_OUT) ? t->h * 9 / 8 + 4 : 0);
		if (mw > tw)
			tw = mw;
		bubble_t *u = &bb[n_b++];
		u->rec = (uint8_t)i;
		u->lines = n;
		u->w = (int16_t)(tw + 10);
		u->h = (int16_t)(n * f->h + t->h + 6);
		u->x = (int16_t)((r->flags & F_OUT) ? w - 4 - u->w : 4);
		y -= u->h;
		u->y = (int16_t)y;
		y -= 4;
	}
	return n_b;
}

static void chat_draw(void)
{
	const font_t *f = ui_layout.small, *t = ui_layout.tiny;
	const side_colors_t *c = side_colors;
	char who[28];
	sbuf_t b;
	mark_read(cur.key);
	gfx_clear(ui_col.bg);
	int w = gfx_width();
	int in_y = ui_layout.hint_y - input_h() - 2;
	int bottom = in_y - 2;
	sb_init(&b, who, sizeof who);
	if (cur.group) {
		sb_str(&b, "TG ");
		sb_str(&b, cur.key + 2);
	} else {
		sb_str(&b, cur.call[0] ? cur.call : cur.key);
		if (cur.name[0]) {
			sb_chr(&b, ' ');
			sb_str(&b, cur.name);
		}
	}
	int top = ui_draw_top(ui_view(), &ui_st, who, via_name(cur.via)) + 1;
	bubble_t bb[SHOWN_MAX];
	uint8_t n_b = layout(bb, top, bottom, w);

	// first the colors: the bubbles and the box for typing
	color_t vc = via_color(cur.via);
	gfx_clip(0, top, w, bottom - top);
	for (uint8_t i = 0; i < n_b; i++) {
		const rec_t *r = rec(bb[i].rec);
		bool out = (r->flags & F_OUT) != 0;
		gfx_round_fill(bb[i].x, bb[i].y, bb[i].w, bb[i].h,
			       out ? via_color((r->flags & F_APRS) ? VIA_APRS : VIA_DMR) : C_THEM);
		if (!out)	// how it came: a blue or green edge
			gfx_fill(bb[i].x, bb[i].y + 2, 2, bb[i].h - 4, (r->flags & F_APRS) ? C_APRS : C_DMR);
	}
	gfx_clip_off();
	gfx_rect(2, in_y, w - 4, input_h(), vc);
	gfx_rect(3, in_y + 1, w - 6, input_h() - 2, vc);


	// then the words
	gfx_clip(0, top, w, bottom - top);
	for (uint8_t i = 0; i < n_b; i++) {
		const bubble_t *u = &bb[i];
		const rec_t *r = rec(u->rec);
		const char *s = rec_text(u->rec);
		uint16_t st[WRAP_MAX];
		uint8_t ln[WRAP_MAX];
		uint8_t n = wrap(f, s, w * 3 / 4 - 12, st, ln);
		char l[TEXT_MAX + 1];
		for (uint8_t j = 0; j < n; j++) {
			memcpy(l, s + st[j], ln[j]);
			l[ln[j]] = 0;
			gfx_text(f, u->x + 5, u->y + 3 + j * f->h, l, C_WHITE);
		}
		char meta[12];
		sb_init(&b, meta, sizeof meta);
		chat_age(&b, r->ms);
		int my = u->y + 3 + n * f->h, rx = u->x + u->w - 5;
		if (r->flags & F_OUT) {
			int sw = state_mark(r, rx, my, t->h, C_WHITE);
			gfx_text(t, rx - sw - 3 - gfx_text_width(t, meta), my, meta, C_WHITE);
		} else {
			gfx_text(t, rx - gfx_text_width(t, meta), my, meta, c->gray);
		}
	}
	gfx_clip_off();
	if (n_b == 0 && cur.scroll == 0) {
		const char *e = "TYPE, THEN OK SENDS";
		gfx_text(t, (w - gfx_text_width(t, e)) / 2, (top + bottom) / 2, e, ui_col.dim);
	}

	// what is typed, the count right
	char cnt[10];
	sb_init(&b, cnt, sizeof cnt);
	sb_u32(&b, line_len, 1);
	sb_chr(&b, '/');
	sb_u32(&b, line_max(), 1);
	int cw = gfx_text_width(t, cnt);
	gfx_text(t, w - 7 - cw, in_y + (input_h() - t->h) / 2, cnt, ui_col.dim);
	const char *fit = line;	// the end of the line when it is longer than the box
	while (*fit && gfx_text_width(f, fit) > w - 20 - cw)
		fit++;
	int tx = gfx_text(f, 7, in_y + 3, fit, c->text);
	gfx_fill(tx + 1, in_y + 3, 2, f->h, c->accent);
	ui_draw_bottom(&ui_st, "OK Send  # Quick  * Via");
	ui_draw_banner(&ui_st);
}

static uint8_t chat_count(void)
{
	uint8_t n = 0;
	for (uint8_t i = 0; i < n_rec; i++) {
		char k[sizeof cur.key];
		key_of(rec(i), k, sizeof k);
		n += strcmp(k, cur.key) == 0 ? 1u : 0u;
	}
	return n;
}

static bool chat_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	if (tap(line, &line_len, line_max(), ev, false))
		return true;
	int d = 0;
	if (ev->action == ACT_ENC_STEP && ev->gesture == GESTURE_DOWN)
		d = ev->value > 0 ? -1 : 1;
	else if (press && (ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN))
		d = ev->action == ACT_NAV_UP ? 1 : -1;
	if (d) {	// back in time (up) and forward
		uint8_t n = chat_count();
		if (d > 0 && cur.scroll + 1u < n)
			cur.scroll++;
		else if (d < 0 && cur.scroll > 0)
			cur.scroll--;
		ui_dirty();
		return true;
	}
	if (ev->action == ACT_BACK && press && line_len > 0) {
		line[--line_len] = 0;
		tap_key = -1;
		ui_dirty();
		return true;
	}
	bool held_sym = ev->gesture == GESTURE_LONG && (ev->action == ACT_QUICK || ev->action == ACT_CONTEXT);
	if (ev->gesture != GESTURE_PRESS && !held_sym)
		return ev->action == ACT_QUICK || ev->action == ACT_CONTEXT || ev->action == ACT_SELECT;
	switch (ev->action) {
	case ACT_SELECT:
		tap_key = -1;
		send_line();
		return true;
	case ACT_CONTEXT:
		ui_push(SCR_CHAT_QUICK, 0);
		return true;
	case ACT_QUICK:
		if (cur.group) {
			ui_toast("A TALK GROUP: DMR ONLY");
			return true;
		}
		cur.via = cur.via == VIA_DMR ? VIA_APRS : VIA_DMR;
		if (line_len > line_max()) {
			line_len = line_max();
			line[line_len] = 0;
		}
		ui_toast(cur.via == VIA_APRS ? "SENDS BY APRS" : "SENDS BY DMR");
		ui_dirty();
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ui_chat_screen = {
	.name = "chat", .flags = SF_FIELD, .prefix = TRN(EASY_CHAT, "Messenger"),
	.draw = chat_draw, .key = chat_key, .enter = chat_enter,
};

// ======================= NEW: to whom, how =======================

static char to[CALL_LEN];
static uint8_t to_len;
static uint8_t to_via;

static void to_enter(void)
{
	to[0] = 0;
	to_len = 0;
	to_via = VIA_DMR;
	tap_key = -1;
}

static void to_draw(void)
{
	const font_t *f = ui_layout.small, *m = ui_layout.medium, *t = ui_layout.tiny;
	const side_colors_t *c = side_colors;
	gfx_clear(ui_col.bg);
	int y = ui_draw_top(ui_view(), &ui_st, "New message", "") + 4;
	int w = gfx_width();
	gfx_text(t, 6, y, "TO: CALL SIGN OR DMR ID", ui_col.dim);
	y += t->h + 2;
	int bh = m->h + 8;
	gfx_rect(2, y, w - 4, bh, c->accent);
	gfx_rect(3, y + 1, w - 6, bh - 2, c->accent);
	int x = gfx_text(m, 8, y + 4, to, c->text);
	gfx_fill(x + 1, y + 4, 2, m->h, c->accent);
	y += bh + 6;
	gfx_text(t, 6, y, "SEND BY  (*)", ui_col.dim);
	y += t->h + 3;
	int px = 6;
	for (uint8_t v = 0; v < 2; v++) {
		int pw = gfx_text_width(f, via_name(v)) + 16;
		if (v == to_via)
			gfx_round_fill(px, y, pw, f->h + 6, via_color(v));
		else
			gfx_rect(px, y, pw, f->h + 6, c->gray);
		gfx_text(f, px + 8, y + 3, via_name(v), v == to_via ? C_WHITE : c->gray);
		px += pw + 8;
	}
	y += f->h + 12;
	const char *why = to_via == VIA_APRS ? "A CALL SIGN, WITH ITS SSID: Q0ABC-7" :
		"A DMR ID, OR A CALL SIGN IN THE ID DATABASE";
	uint16_t st[WRAP_MAX];
	uint8_t ln[WRAP_MAX];
	uint8_t n = wrap(t, why, w - 12, st, ln);
	for (uint8_t j = 0; j < n; j++) {
		char l[48];
		memcpy(l, why + st[j], ln[j] < sizeof l ? ln[j] : sizeof l - 1u);
		l[ln[j] < sizeof l ? ln[j] : sizeof l - 1u] = 0;
		gfx_text(t, 6, y + j * t->h, l, ui_col.dim);
	}
	ui_draw_bottom(&ui_st, "OK Start  * Via  Back");
	ui_draw_banner(&ui_st);
}

static bool to_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	if (tap(to, &to_len, CALL_LEN - 1u, ev, true))
		return true;
	if (ev->action == ACT_BACK && press && to_len > 0) {
		to[--to_len] = 0;
		tap_key = -1;
		ui_dirty();
		return true;
	}
	if (ev->action == ACT_QUICK && (ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_LONG)) {
		to_via = to_via == VIA_DMR ? VIA_APRS : VIA_DMR;
		ui_dirty();
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return ev->action == ACT_QUICK || ev->action == ACT_SELECT;
	if (ev->action != ACT_SELECT)
		return false;
	if (to_len == 0)
		return true;
	char key[CALL_LEN + 2];
	uint32_t id = 0;
	if (all_digits(to)) {
		if (to_via == VIA_APRS) {
			ui_toast("APRS NEEDS A CALL SIGN");
			return true;
		}
		id = 0;
		for (const char *p = to; *p; p++)
			id = id * 10u + (uint32_t)(*p - '0');
		char call[CALL_LEN];
		if (id_text(id, call, sizeof call, NULL, 0))
			base_call(call, key, sizeof key);
		else {
			sbuf_t b;
			sb_init(&b, key, sizeof key);
			sb_chr(&b, '#');
			sb_u32(&b, id, 1);
		}
	} else {
		if (to_via == VIA_DMR && call_id(to) == 0) {
			ui_toast("NOT IN THE ID DATABASE");
			return true;
		}
		base_call(to, key, sizeof key);
	}
	ui_pop();
	cur_from_key(key);
	cur.via = to_via;
	if (id)
		cur.id = id;
	if (!all_digits(to)) {
		str_copy(cur.call, sizeof cur.call, to);
		upper(cur.call);
	}
	line_len = 0;
	line[0] = 0;
	ui_push(SCR_CHAT, 0);
	return true;
}

const ui_scr_def_t ui_chat_to_screen = {
	.name = "chat to", .flags = SF_FIELD, .prefix = TRN(EASY_CHAT_NEW, "New message"),
	.draw = to_draw, .key = to_key, .enter = to_enter,
};

// ======================= the quick texts =======================

static uint8_t q_sel;

static void quick_enter(void)
{
	quick_load();
	q_sel = 0;
}

static void quick_draw(void)
{
	const font_t *f = ui_layout.small;
	const side_colors_t *c = side_colors;
	gfx_clear(ui_col.bg);
	int y = ui_draw_top(ui_view(), &ui_st, "Quick texts", "") + 2;
	int w = gfx_width(), rh = f->h + 6, bottom = ui_layout.hint_y - 1;
	uint8_t rows = (uint8_t)((bottom - y) / rh), top = q_sel >= rows ? (uint8_t)(q_sel - rows + 1u) : 0;
	for (uint8_t i = top; i < n_quick && i < top + rows; i++, y += rh) {
		if (i == q_sel) {
			gfx_fill(0, y, w, rh - 1, c->soft);
			gfx_fill(0, y, 3, rh - 1, c->accent);
		}
		char n[4];
		sbuf_t b;
		sb_init(&b, n, sizeof n);
		sb_u32(&b, (i + 1u) % 10u, 1);
		gfx_text(f, 8, y + 3, n, ui_col.dim);
		gfx_text(f, 8 + gfx_text_width(f, "0 "), y + 3, quick[i], c->text);
	}
	ui_draw_bottom(&ui_st, "OK Insert  Back");
	ui_draw_banner(&ui_st);
}

static void quick_take(uint8_t i)
{
	if (i >= n_quick)
		return;
	if (line_len && line[line_len - 1u] != ' ' && line_len < line_max())
		line[line_len++] = ' ';
	for (const char *p = quick[i]; *p && line_len < line_max(); p++)
		line[line_len++] = *p;
	line[line_len] = 0;
	tap_key = -1;
	ui_pop();
	ui_dirty();
}

static bool quick_key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	int d = 0;
	if (ev->action == ACT_ENC_STEP && ev->gesture == GESTURE_DOWN)
		d = ev->value > 0 ? 1 : -1;
	else if (press && (ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN))
		d = ev->action == ACT_NAV_DOWN ? 1 : -1;
	if (d) {
		if ((d > 0 && q_sel + 1u < n_quick) || (d < 0 && q_sel > 0))
			q_sel = (uint8_t)(q_sel + d);
		ui_dirty();
		return true;
	}
	if (ev->gesture != GESTURE_PRESS)
		return false;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		uint8_t k = (uint8_t)(ev->action - ACT_DIGIT_0);
		quick_take(k == 0 ? 9u : (uint8_t)(k - 1u));
		return true;
	}
	if (ev->action == ACT_SELECT) {
		quick_take(q_sel);
		return true;
	}
	return ev->action == ACT_CONTEXT;
}

const ui_scr_def_t ui_chat_quick_screen = {
	.name = "quick texts", .flags = SF_FIELD, .prefix = TRN(EASY_CHAT_QUICK, "Quick texts"),
	.draw = quick_draw, .key = quick_key, .enter = quick_enter,
};

// ======================= a new message, on Home =======================

static void new_draw(void)
{
	const font_t *f = ui_layout.small, *m = ui_layout.medium, *t = ui_layout.tiny;
	const side_colors_t *c = side_colors;
	if (ui_scr[SCR_HOME]->draw)
		ui_scr[SCR_HOME]->draw();
	int w = gfx_width(), h = gfx_height();
	// the newest of this chat
	int last = -1;
	for (int i = (int)n_rec - 1; i >= 0 && last < 0; i--) {
		char k[sizeof cur.key];
		key_of(rec((uint8_t)i), k, sizeof k);
		if (strcmp(k, cur.key) == 0 && !(rec((uint8_t)i)->flags & F_OUT))
			last = i;
	}
	if (last < 0) {
		ui_pop();
		return;
	}
	const rec_t *r = rec((uint8_t)last);
	uint8_t via = (r->flags & F_APRS) ? VIA_APRS : VIA_DMR;
	int bw = w - 16, bh = m->h + f->h * 2 + t->h * 2 + 22;
	if (bh > h - 20)
		bh = h - 20;
	int x = 8, y = (h - bh) / 2 + h / 8;
	if (y + bh > h - 4)
		y = h - 4 - bh;
	gfx_fill(x, y, bw, bh, c->panel);
	gfx_rect(x, y, bw, bh, c->accent);
	gfx_rect(x + 1, y + 1, bw - 2, bh - 2, c->accent);
	int iy = y + 5;
	gfx_text(t, x + 6, iy, "NEW MESSAGE", c->accent);
	gfx_pill(t, x + bw - 6 - gfx_text_width(t, via_name(via)) - 8, iy - 1, t->h + 2, via_name(via), C_WHITE,
		 via_color(via));
	iy += t->h + 3;
	char who[16];
	sbuf_t b;
	sb_init(&b, who, sizeof who);
	if (cur.group) {
		sb_str(&b, "TG ");
		sb_str(&b, cur.key + 2);
	} else {
		sb_str(&b, r->call[0] ? r->call : cur.key);
	}
	int nx = gfx_text(m, x + 6, iy, who, c->text) + 6;
	if (cur.name[0])
		gfx_text(t, nx, iy + m->h - t->h, cur.name, c->text);
	iy += m->h + 3;
	uint16_t st[WRAP_MAX];
	uint8_t ln[WRAP_MAX];
	const char *s = rec_text((uint8_t)last);
	uint8_t n = wrap(f, s, bw - 12, st, ln);
	for (uint8_t j = 0; j < n && j < 2; j++) {
		char l[TEXT_MAX + 1];
		memcpy(l, s + st[j], ln[j]);
		l[ln[j]] = 0;
		if (j == 1 && n > 2) {
			char fit[TEXT_MAX + 4];
			str_copy(l + ln[j], sizeof l - ln[j], "...");
			gfx_text_fit(f, l, bw - 12, fit, sizeof fit);
			str_copy(l, sizeof l, fit);
		}
		gfx_text(f, x + 6, iy + j * f->h, l, c->text);
	}
	iy = y + bh - t->h - 5;
	gfx_text(t, x + 6, iy, "OK READ", c->accent);
	gfx_text(t, x + bw - 6 - gfx_text_width(t, "BACK LATER"), iy, "BACK LATER", ui_col.dim);
}

static bool new_key(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return ev->action == ACT_SELECT;
	if (ev->action == ACT_SELECT) {
		char key[sizeof cur.key];
		str_copy(key, sizeof key, cur.key);
		ui_pop();
		ui_push(SCR_CHATS, 0);
		open_chat(key);
		return true;
	}
	if (ev->action == ACT_BACK) {
		ui_pop();
		return true;
	}
	return false;
}

const ui_scr_def_t ui_chat_new_screen = {
	.name = "new message", .flags = SF_FIELD, .prefix = TRN(EASY_CHAT_NEW, "New message"),
	.draw = new_draw, .key = new_key,
};
#endif
