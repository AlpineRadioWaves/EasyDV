// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The side menu Home (ui_side.h). Keys:
//   SK1 / SK2        the side menu, up and down; the radio follows SETTLE_MS after the last step
//   PTT + SK1        FM: the 1750 Hz tone for as long as SK1 is held (core/input/input_engine.c)
//   Up / Down        the field
//   digits           replace the field's value (letters on call signs, as on a phone)
//   P1 / P2, knob    step the value
//   OK / hold OK     open the field's list or take what was typed / save as a channel
//   Back             delete, cancel, leave
//   hold 7 / hold 8  the next power / the other one of A and B
//   hold Back        between the VFO and the channel
//   hold 6           the needle meter, the audio waterfall (FM), off
//   hold 5           the list of what the held keys do
//   hold 2           the broadcast FM radio on and off
//   hold 9           the tools (Satellite: the next passes of the FM satellites, ui_side_sat.c)
//   #                the shift's sign;  *  A-F in a NAC, else quick settings
// A channel that is on stays as it is stored: a change lives in the radio (a temporary change, or the channel's copy
// in the VFO) until it is saved on purpose.
#include "config.h"
#if CONFIG_SIDE_MENU
#include <string.h>
#include "board.h"
#include "ui_side.h"
#include "ui_side_station.h"
#include "easydv_logo.h"
#include "ui_nav.h"
#include "ui_svc.h"
#include "ui_app.h"
#include "fmt.h"
#include "gfx.h"
#include "codeplug/codeplug_kv.h"
#include "codeplug/codeplug_modes.h"
#include "input/keyassign.h"
#include "radio/radio_bcast.h"
#include "radio/radio_am.h"
#include "radio/audio_fall.h"
#include "radio/tones.h"
#include "radio/mode_level.h"

#define SETTLE_MS	400u	// the side menu rests on a mode this long before the radio goes there
#define HOLD_MS		700u	// after a mode change: the view may still show the old frequency
#define TAP_MS		1000u	// the same key again within this time types its next letter
#define STORE_MS	5000u	// quiet this long before the modes' values are written
#define ZONE_MS		500u	// a zone just opened: the view may still show the one before
#define TEST_MS		60000u	// the microphone test ends by itself
#define GOTO_MS		400u	// a channel just saved: the radio core has followed the zone edit by then
#define NONE		0xFFu

// AUT: the radio listens for every mode on one frequency (the radio core's AUTO, monitor scan) and goes to the one it
// hears, or asks first (SET > AUTO MODE). Its row is the menu's first, its index after the modes': the modes' own
// values are stored by their index
#define SIDE_AUT	CONFIG_MONITOR_SCAN
#define NAV_MODES	(SIDE_MODES + SIDE_AUT)	// the rows with a frequency: the modes and AUT
#define NAV_AUTO	(SIDE_AUT ? SIDE_MODES : 0xFEu)
#define AUT_HEAR_MS	1500u	// a mode heard this long is a transmission, not a repeater keyed up for a moment
#define AUT_ASK_MS	30000u	// ASK: the question goes when nobody answers
#define AUT_RESTART_MS	2000u	// AUTO's search stopped this long: started again
#define WANT_RETRY_MS	1200u	// a mode asked of the radio and not there yet: asked again after this long ...
#define WANT_TRIES	3u	// ... this often
enum { NAV_CHAN = NAV_MODES, NAV_ZONES, NAV_SETUP, NAV_COUNT };
static const uint8_t nav_mode[NAV_MODES] = { RADIO_MODE_DMR, RADIO_MODE_DSTAR, RADIO_MODE_FM, RADIO_MODE_M17,
					     RADIO_MODE_NXDN, RADIO_MODE_P25, RADIO_MODE_YSF,
#if SIDE_AUT
					     RADIO_MODE_AUTO,
#endif
};
static const char *const nav_name[NAV_MODES] = { "DMR", "DSTAR", "FM", "M17", "NXDN", "P25", "YSF",
#if SIDE_AUT
						 "AUTO",
#endif
};
// The same in the menu, four letters at most: what it saves in width is the page's
static const char *const menu_name[NAV_COUNT] = { "DMR", "DST", "FM", "M17", "NXDN", "P25", "YSF",
#if SIDE_AUT
						  "AUTO",
#endif
						  "CHAN", "ZONE", "SET" };
// The rows top down: AUT first
static const uint8_t nav_order[NAV_COUNT] = {
#if SIDE_AUT
	NAV_AUTO,
#endif
	0, 1, 2, 3, 4, 5, 6, NAV_CHAN, NAV_ZONES, NAV_SETUP };

typedef enum {
	F_NONE, F_FREQ, F_SHIFT, F_TS, F_TG, F_CC, F_LISTEN, F_POWER, F_TXTONE, F_RXTONE, F_WIDTH, F_STEP, F_SQUELCH,
	F_CAN, F_DEST, F_RATE, F_RAN, F_NAC, F_TYPE, F_DGID, F_UR, F_RPT1, F_RPT2,
	F_CALL, F_IDS, F_DMRID, F_NXDNID, F_P25ID, F_KEYS, F_LIGHT, F_MIC, F_VOL, F_HINTS, F_MDC, F_MENU, F_MORE, F_STATION, F_VSTEP,
	F_VOX, F_VOXM, F_VOXGAIN, F_VOXDELAY, F_COUNT
} field_t;
static const char *const label[F_COUNT] = {
	"", "", "SHIFT", "TIMESLOT", "TALKGROUP", "COLOR CODE", "LISTEN", "POWER", "TX TONE", "RX TONE", "WIDTH", "STEP",
	"SQUELCH", "CAN", "DEST", "RATE", "RAN", "NAC", "TYPE", "DG-ID", "URCALL", "RPT1", "RPT2",
	"CALLSIGN", "RADIO IDS", "DMR ID", "NXDN ID", "P25 ID", "KEYS", "LIGHT", "MIC GAIN", "STATION VOL", "START HINTS", "MDC ID", "MAIN MENU", "ALL SETTINGS",
	"STATION", "STEP", "VOX", "VOX", "VOX GAIN", "VOX DELAY",
};
#define FIELDS_MAX	12
static const uint8_t fields[NAV_COUNT][FIELDS_MAX] = {
	{ F_FREQ, F_SHIFT, F_TS, F_TG, F_CC, F_LISTEN },
	{ F_FREQ, F_SHIFT, F_UR, F_RPT1, F_RPT2 },
	{ F_FREQ, F_SHIFT, F_TXTONE, F_RXTONE, F_WIDTH, F_SQUELCH,
#if CONFIG_VOX
	  F_VOXM,	// VOX >: on or off, gain and delay on a page of their own (vox_fields)
#endif
	},
	{ F_FREQ, F_SHIFT, F_CAN, F_DEST },
	{ F_FREQ, F_SHIFT, F_RATE, F_RAN, F_TG, F_LISTEN },
	{ F_FREQ, F_SHIFT, F_NAC, F_TG, F_LISTEN },
	{ F_FREQ, F_SHIFT, F_TYPE, F_DGID, F_DEST },
#if SIDE_AUT
	{ F_FREQ, F_SHIFT },
#endif
	{ F_NONE }, { F_NONE },
	// the keys and the start hints are in ALL SETTINGS (Keys, Display > Start hints)
	// VOX >: on or off for every FM channel, its delay and gain (vox_set_fields), as FM's own VOX >
	{ F_CALL, F_IDS, F_LIGHT, F_MIC,
#if CONFIG_VOX
	  F_VOXM,
#endif
	  F_VOL,
#if MDC_LISTEN
	  F_MDC,
#endif
	  F_MENU, F_MORE },
};

// FM's while the radio receives AM: no shift, tones or width, and nothing to send
static const uint8_t am_fields[FIELDS_MAX] = { F_FREQ, F_STEP, F_SQUELCH };
// Setup > Radio IDs
static const uint8_t id_fields[FIELDS_MAX] = { F_DMRID, F_NXDNID, F_P25ID };
#define PAGE_IDS	3	// sd.page: its rows are values as Setup's own are
// FM > VOX: the frequency stays on top, as on the mode's own page (sd.cur 0 is it); SET > VOX the same without it
static const uint8_t vox_fields[FIELDS_MAX] = { F_FREQ, F_VOX, F_VOXDELAY, F_VOXGAIN };
static const uint8_t vox_set_fields[FIELDS_MAX] = { F_VOX, F_VOXDELAY, F_VOXGAIN };
#define PAGE_VOX	4	// sd.page in FM's or SET's side menu row

enum { LIST_NONE, LIST_FIELD, LIST_SAVE, LIST_ZONE, LIST_ASK, LIST_AUT };
#define ROW_H		26	// a field, and the channel name
#define METER_H		92	// the needle meter
#define FLOOR_START	(-115)	// the noise before it has been measured
#define FLOOR_NEW	(-85)	// dBm: the most noise there can be on a frequency just tuned to
#define FLOOR_MAX	(-95)	// and the most that it rises to later: a strong signal stays one
#define FLOOR_BCAST	(-70)	// the broadcast receiver reads up to 37 dBuV on an empty frequency (radio_bcast.h)
#define FLOOR_MS	1000u
#define METER_MIN	(-147)	// dBm: S0, S1 is -141 (above 30 MHz: S9 is -93 dBm, 6 dB for each S)
#define ENTRY_MAX	10
static struct {
	uint8_t nav;		// the side menu's row
	uint16_t cur;		// the field or list row
	uint8_t list;		// LIST_*: what is open over the fields
	uint8_t pick;		// its row
	bool keys;		// Setup > Keys
	uint8_t page;		// Setup > Mic gain (1), cur the mode, or Station vol (2), cur the station, or PAGE_IDS; 0 none
	uint8_t level[SIDE_LEVEL_LEN];	// the steps as they are stored (ui_side.h)
	bool level_changed;
	uint32_t level_ms;
	uint32_t vol_ms;	// when a station's volume was set
	bool dmr_rx;		// a DMR call is heard; what it came with, on which frequency, 0 not received
	uint8_t dmr_cc, dmr_ts;
	uint32_t dmr_hz;
	bool ysf_rx;		// a YSF call is heard; its data type + 1, on which frequency, 0 not received
	uint8_t ysf_dt;
	uint32_t ysf_hz;
	uint16_t p25_nac;	// P25: the NAC heard + 1, on which frequency, 0 none (with NAC ANY it is shown, OK takes it)
	uint32_t p25_hz;
	bool test;		// the microphone test runs
	int16_t test_level;	// its last reading, hal_radio_t.mic_test's
	uint32_t test_ms, test_at, loud_ms;	// when it began, was read, was too loud
	bool pending;		// the radio is not on nav's mode yet
	bool typing;
	bool loaded, changed;
	uint8_t len;
	char text[ENTRY_MAX + 1];
	uint8_t tap;		// the digit key typed last + 1, 0 none
	uint8_t tap_i;
	uint16_t src;		// the channel the VFO is a changed copy of, 0 none
	uint16_t seen_ch;	// the channel last seen on
	uint16_t goto_ch, goto_zone;	// the channel just saved, to go to at goto_ms
	uint32_t goto_ms;
	uint32_t nav_ms, tap_ms, hold_ms, change_ms;
	uint32_t now;
	uint32_t rx[NAV_MODES], tx[NAV_MODES];	// each mode's own frequencies, and AUT's
#if SIDE_AUT
	uint8_t aut_heard;	// AUT: the mode held now (monitor scan's MC_*), MC_UNKNOWN none
	uint32_t aut_since;	// since when
	bool aut_done;		// gone there or asked, for this transmission
	uint8_t aut_ask;	// the mode the question is about
	uint32_t aut_ask_ms;
	uint8_t aut_went;	// SWITCH: the menu row it went to, NONE none: back to AUT when it is quiet there
	uint32_t aut_quiet;	// the last time something was heard or sent there
	uint32_t aut_off_ms;	// since when AUTO's search has not run (1 + the time), 0 it runs
	// The code AUTO heard with the mode (P25 NAC, NXDN RAN, YSF DG-ID and type, M17 CAN): set once the radio is in
	// that mode (aut_codes), the mode change being a request the radio takes after this pass
	uint8_t aut_code_mode;	// RADIO_MODE_* it is for, RADIO_MODE_AUTO none
	uint16_t aut_code;
	uint8_t aut_code_dt;	// YSF: the type heard, 0xFF none
	uint32_t aut_code_ms;
#endif
	uint8_t want, want_tries;	// a mode asked of the radio (enter_vfo), NONE none: asked again until it is there
	uint32_t want_ms;
	struct {		// the channels of A and B
		bool on;	// it is on the channel, not on its VFO
		bool known;
		uint16_t zone, pos, num;
	} mem[2];
	uint16_t open_zone;	// the zone just opened, until open_ms
	uint32_t open_ms;
	uint8_t fm[SIDE_FM_LEN];	// the broadcast stations as they are stored (ui_side.h)
	bool fm_changed;
	uint8_t am[SIDE_AIR_LEN];	// the air band's stations
	bool am_changed;
#if CONFIG_SATELLITE_TLE
	bool sat;		// a satellite is tracked: its frequencies are not the mode's
#endif
	bool air;		// holding 2 twice: the air band, with its stations
	uint16_t air_ch;	// the channel there, in 5 kHz as it is called; kept for the next time
	int16_t needle;		// where the meter's needle is, 1/8 dBm
	uint32_t needle_ms;
	uint32_t fall;		// the waterfall's row drawn last
	int16_t floor, floor_top;	// the noise measured, dBm; the highest reading in this second
	uint32_t floor_hz, floor_ms;	// the frequency it is for, when this second began
	uint8_t floor_n;	// seconds it has been higher
	bool floor_new;		// not measured on this frequency yet
	bool fm_dual, dual_again;	// dual watch ran when the broadcast radio came on; it is to go on now
	uint32_t fm_rx, fm_tx;	// the frequencies before the broadcast radio
	uint8_t ab;		// the VFO that rx, tx and the radio's P25, NXDN, M17 and D-STAR values belong to: 0 A, 1 B
	uint8_t rec[2][SIDE_KV_LEN];	// both VFOs' values as stored; [ab] is as old as the last store
} sd;
#ifdef UI_ZONE_WORK_SECTION
__attribute__((section(UI_ZONE_WORK_SECTION)))
#endif
static zone_t zone_work;	// filled before each use
static char msg[40];		// a toast keeps the pointer

// --- helpers ---

static void toast2(const char *a, const char *b)
{
	sbuf_t s;
	sb_init(&s, msg, sizeof msg);
	sb_str(&s, a);
	sb_str(&s, b);
	ui_toast(msg);
}

void ui_side_upper(char *s)
{
	for (; *s; s++)
		if (*s >= 'a' && *s <= 'z')
			*s = (char)(*s - 'a' + 'A');
}

static uint8_t mode_nav(uint8_t mode)
{
	for (uint8_t i = 0; i < NAV_MODES; i++)
		if (nav_mode[i] == mode)
			return i;
	return 2;	// the rest: FM's fields
}

static int32_t auto_shift(uint32_t hz);

// The radio listens for every mode: on AUTO, or tried one of them there (monitor scan's channel of kind AUTO)
static bool aut_on(const radio_view_t *v)
{
#if SIDE_AUT
	return v->ch.mode == RADIO_MODE_AUTO || (v->monitor_scan.auto_digital && v->ch.kind == CODEPLUG_KIND_AUTO);
#else
	(void)v;
	return false;
#endif
}

// The menu row the radio is on
static uint8_t radio_nav(const radio_view_t *v)
{
	return aut_on(v) ? NAV_AUTO : mode_nav(v->ch.mode);
}

// The name of a channel's mode; AM has no row of its own in the menu, it is FM's
static const char *mode_name(const channel_t *ch)
{
#if CONFIG_AM_RX
	if (radio_am_channel(ch))
		return "AM";
#endif
#if CONFIG_DUAL_WATCH
	return nav_name[mode_nav(ui_shown_mode(ch))];
#else
	return nav_name[ch->kind == CODEPLUG_KIND_AUTO && SIDE_AUT ? NAV_AUTO : mode_nav(ch->mode)];
#endif
}

// The VFO's step, in 10 Hz as the setting keeps it; 0 is AUTO (by the width, D-STAR's 6.25 kHz)
static const int16_t vstep[] = { 0, 250, 500, 625, 833, 1000, 1250, 2000, 2500, 5000, 10000 };
#define VSTEPS	(sizeof vstep / sizeof vstep[0])

// A mode's VFO also has its STEP, after the shift: odd repeater frequencies (5 or 6.25 kHz off the grid) are reached
// with the arrows too. A stored channel's arrows go through the zone, so it has none
static const uint8_t *page_fields(const radio_view_t *v)
{
	static uint8_t with[FIELDS_MAX];
	if (sd.nav == NAV_SETUP && sd.page == PAGE_IDS)
		return id_fields;
	if (v->am && sd.nav == mode_nav(RADIO_MODE_FM))
		return am_fields;
#if CONFIG_VOX
	if (sd.page == PAGE_VOX && sd.nav == mode_nav(RADIO_MODE_FM))
		return vox_fields;
	if (sd.page == PAGE_VOX && sd.nav == NAV_SETUP)
		return vox_set_fields;
#endif
	const uint8_t *f = fields[sd.nav];
	if (!v->vfo || sd.nav >= SIDE_MODES || f[1] != F_SHIFT)
		return f;
	with[0] = f[0];
	with[1] = f[1];
	with[2] = F_VSTEP;
	memcpy(&with[3], &f[2], FIELDS_MAX - 3u);
	return with;
}

// From the radio core's view: it keeps the setting and saves it, the settings store has it only later
static uint8_t vstep_at(const radio_view_t *v)
{
	if (v->vfo_step_auto)
		return 0;
	for (uint8_t i = 1; i < VSTEPS; i++)
		if ((vstep[i] == 833 ? 8333u : (uint32_t)vstep[i] * 10u) == v->vfo_step_hz)
			return i;
	return 0;
}

static void vstep_set(uint8_t i)
{
	ui_svc_setting_set(UI_SET_VFO_STEP, vstep[i]);
	ui_svc_apply(UI_SET_VFO_STEP, vstep[i]);	// the radio core takes it and saves it
}

// "12.5 KHZ", "6.25 KHZ", "8.33 KHZ"
static void sb_step(sbuf_t *b, uint32_t hz)
{
	uint32_t c = hz == 8333u ? 833u : (hz + 5u) / 10u;	// 10 Hz
	sb_u32(b, c / 100u, 1);
	if (c % 100u != 0) {
		sb_chr(b, '.');
		sb_u32(b, c % 10u != 0 ? c % 100u : c % 100u / 10u, c % 10u != 0 ? 2 : 1);
	}
	sb_str(b, " KHZ");
}

// Setup's mic gain or station volumes: a list of its own, no fields
static bool own_page(void) { return sd.page != 0 && sd.page != PAGE_IDS && sd.page != PAGE_VOX; }

// Where a value is in Setup: Back from its page goes there
static uint8_t setup_row(field_t f)
{
	uint8_t i = 0;
	while (i < FIELDS_MAX - 1u && fields[NAV_SETUP][i] != f)
		i++;
	return i;
}

// FM RADIO or AIR BAND: a frequency and the stations, beside the radio's own channel
static bool radio_page(const radio_view_t *v) { return v->bcast || sd.air; }

static field_t field(void)
{
	if (sd.nav < NAV_MODES && radio_page(ui_view()))
		return sd.cur == 0 ? F_FREQ : F_STATION;
	if (sd.keys || own_page() || sd.nav == NAV_CHAN || sd.nav == NAV_ZONES || sd.cur >= FIELDS_MAX)
		return F_NONE;
	return (field_t)page_fields(ui_view())[sd.cur];
}

static uint8_t *fm_table(void) { return sd.air ? sd.am : sd.fm; }

static uint8_t key_rows(void)
{
	return (uint8_t)(2u * (board.side_key_count + board.home_key_count));
}

// The zone the CHAN list shows, into zone_work
static bool list_zone(const radio_view_t *v)
{
	bool open = sd.open_ms != 0 && (int32_t)(sd.open_ms - sd.now) > 0;
	return codeplug_zone(open ? sd.open_zone : v->zone_index, &zone_work);
}

static uint16_t rows_zone(const radio_view_t *v) { return list_zone(v) ? zone_work.count : 0; }

static uint16_t rows(const radio_view_t *v)
{
	if (sd.nav == NAV_CHAN)
		return rows_zone(v);
	if (sd.nav == NAV_ZONES)
		return codeplug_zone_count();
	if (sd.keys)
		return key_rows();
	if (own_page())
		return sd.page == 1 ? SIDE_MODES : station_count();
	if (radio_page(v) && sd.nav < NAV_MODES)
		return (uint16_t)(1u + fm_table()[1]);	// the frequency and the stations
	uint8_t n = 0;
	const uint8_t *f = page_fields(v);
	while (n < FIELDS_MAX && f[n] != F_NONE)
		n++;
	return n;
}

static void close_all(void)
{
	sd.typing = false;
	sd.len = 0;
	sd.text[0] = 0;
	sd.tap = 0;
	sd.list = LIST_NONE;
}

static void changed(void)
{
	sd.changed = true;
	sd.change_ms = sd.now;
}

static uint32_t talk_id(const radio_view_t *v)
{
	switch (v->ch.mode) {
#if CONFIG_DMR
	case RADIO_MODE_DMR: return v->dmr.target_private ? 0 : v->dmr.target_id;
#endif
#if CONFIG_P25
	case RADIO_MODE_P25: return (v->p25.flags & RADIO_P25_TALK_UNIT) ? 0 : v->p25.talk;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN: return (v->nxdn.flags & RADIO_NXDN_TALK_UNIT) ? 0 : v->nxdn.talk;
#endif
	default: return 0;
	}
}

// --- leaving the stored channel ---

// The fields that a stored channel can't change for now (frequency, shift, and M17's and D-STAR's) work on its copy in
// the VFO. The channel itself is never touched
#if CONFIG_YSF
#define YSF_DT_CHANNEL	0xFFu	// ysf_dt_want: the channel's own type
static uint8_t ysf_dt_want = YSF_DT_CHANNEL;	// ysf_type_set: the type the copy takes instead of the channel's
#endif

static bool to_vfo(const radio_view_t *v)
{
	if (v->vfo)
		return true;
	uint16_t num = v->channel_number;
	uint8_t nav = radio_nav(v);
	if (v->ch.kind == CODEPLUG_KIND_NONE) {
		if (ui_svc_vfo_copy(v) != VFO_COPY_OK) {
			ui_toast("NOT ON THIS CHANNEL");
			return false;
		}
	} else {
		switch (v->ch.kind) {
#if CONFIG_P25
		case CODEPLUG_KIND_P25: {
			radio_p25_settings_t s;
			radio_p25_settings(&s);
			s.rx_nac = v->p25.rx_nac;
			s.tx_nac = v->p25.tx_nac;
			s.tx_dst = v->p25.talk;
			s.unit_call = (v->p25.flags & RADIO_P25_TALK_UNIT) != 0;
			radio_req_p25_settings(&s);
			break;
		}
#endif
#if CONFIG_NXDN
		case CODEPLUG_KIND_NXDN: {
			radio_nxdn_settings_t s;
			radio_nxdn_settings(&s);
			s.rate9600 = (v->nxdn.flags & RADIO_NXDN_9600) != 0;
			s.rx_ran = v->nxdn.rx_ran;
			s.tx_ran = v->nxdn.tx_ran;
			s.tx_dst = v->nxdn.talk;
			s.unit_call = (v->nxdn.flags & RADIO_NXDN_TALK_UNIT) != 0;
			radio_req_nxdn_settings(&s);
			break;
		}
#endif
#if CONFIG_YSF
		case CODEPLUG_KIND_YSF: {
			radio_ysf_settings_t s;
			radio_ysf_settings(&s);
			s.rx_dgid = v->ysf.rx_dgid;
			s.tx_dgid = v->ysf.tx_dgid;
			s.dt = ysf_dt_want != YSF_DT_CHANNEL ? ysf_dt_want : v->ysf.tx_dt;
			str_copy(s.dest, sizeof s.dest, v->ysf.talk);
			radio_req_ysf_settings(&s);
			break;
		}
#endif
#if CONFIG_M17
		case CODEPLUG_KIND_M17: {
			radio_m17_settings_t s = { .can = v->m17.tx_can };
			str_copy(s.dest, sizeof s.dest, v->m17.talk);
			radio_req_m17_settings(&s);
			break;
		}
#endif
#if CONFIG_DSTAR
		case CODEPLUG_KIND_DSTAR: {
			dstar_route_t r;
			dstar_channel_read(num, &v->ch, &r);
			dstar_vfo_route_set(&r);
			break;
		}
#endif
		default:
			ui_toast("NOT ON THIS CHANNEL");
			return false;
		}
		radio_req_vfo(true);
		ui_svc_vfo_mode(v->ch.mode, VFO_VARIANT_DEFAULT);
		radio_req_vfo_set(v->ch.rx_hz);
		radio_req_vfo_tx(v->ch.tx_hz == v->ch.rx_hz ? 0 : v->ch.tx_hz);
	}
	sd.src = num;
	sd.rx[nav] = v->ch.rx_hz;
	sd.tx[nav] = v->ch.tx_hz != 0 ? v->ch.tx_hz : v->ch.rx_hz;
	sd.hold_ms = sd.now + HOLD_MS;
	return true;
}

#if CONFIG_YSF
// DN, VW or V/D-1. On a stored channel as any other value: the working copy (to_vfo) takes it, the channel only once it
// is saved. The copy carries the new type (ysf_dt_want) into the VFO it makes
static bool ysf_type_set(const radio_view_t *v, uint8_t dt)
{
	if (v->vfo)
		return ui_svc_ysf_dt(dt);
	if (v->hotspot || (dt == YSF_DT_VOICE_FR && !(CONFIG_P25 && CONFIG_IMBE)))
		return false;
	ysf_dt_want = dt;
	bool ok = to_vfo(v);
	ysf_dt_want = YSF_DT_CHANNEL;
	return ok;
}
#endif

static void enter_vfo(const radio_view_t *v, uint8_t variant);
static void pack(void);
static void unpack(void);

static void toast_vfo(uint8_t ab)
{
	ui_toast(ab ? "VFO B" : "VFO A");
}

// Where channel num is: there if it still is, else in that zone, else in the next one that has it
static bool num_find(uint16_t zone, uint16_t pos, uint16_t num, ui_dual_ref_t *r)
{
	uint16_t n = codeplug_zone_count();
	r->vfo = false;
	for (uint16_t k = 0; k < n; k++) {
		r->zone = (uint16_t)((zone + k) % n);
		if (!codeplug_zone(r->zone, &zone_work))
			continue;
		r->pos = pos;
		if (k == 0 && r->pos < zone_work.count && zone_work.channels[r->pos] == num)
			return true;
		for (r->pos = 0; r->pos < zone_work.count; r->pos++)
			if (zone_work.channels[r->pos] == num)
				return true;
	}
	return false;
}

// The channel of A or B
static bool mem_find(uint8_t i, ui_dual_ref_t *r)
{
	return sd.mem[i].known && num_find(sd.mem[i].zone, sd.mem[i].pos, sd.mem[i].num, r);
}

static bool chan_go(const radio_view_t *v, uint16_t num)
{
	ui_dual_ref_t r;
	bool open = sd.open_ms != 0 && (int32_t)(sd.open_ms - sd.now) > 0;
	if (num == 0 || !num_find(open ? sd.open_zone : v->zone_index, sd.nav == NAV_CHAN ? sd.cur : v->zone_pos, num, &r))
		return false;
	if (v->vfo)
		radio_req_vfo(false);
	radio_req_zone(r.zone);
	radio_req_zone_pos(r.pos);
	sd.src = 0;
	sd.hold_ms = sd.now + HOLD_MS;
	return true;
}

static bool mem_go(uint8_t i)
{
	ui_dual_ref_t r;
	if (!mem_find(i, &r))
		return false;
	radio_req_vfo(false);
	radio_req_zone(r.zone);
	radio_req_zone_pos(r.pos);
	sd.hold_ms = sd.now + HOLD_MS;
	ui_toast(i ? "MEMORY B" : "MEMORY A");
	return true;
}

static void mem_note(const radio_view_t *v)
{
	if (v->vfo || v->zone_size == 0) {
		sd.mem[sd.ab].on = false;
		return;
	}
	sd.mem[sd.ab].on = sd.mem[sd.ab].known = true;
	sd.mem[sd.ab].zone = v->zone_index;
	sd.mem[sd.ab].pos = v->zone_pos;
	sd.mem[sd.ab].num = v->channel_number;
}

// --- the air band's channels ---

#define AIR_LO	(108000u / 5u)		// 5 kHz, as they are called
#define AIR_HI	(137000u / 5u)		// not itself
#define AIR_START	(118000u / 5u)

// The frequency of a channel (ICAO Doc 9705): 118.700 and 118.705 are 118.7 MHz, 118.710 and 118.715 one and two times
// 8.33 kHz more. 0: there is no 118.720
static uint32_t air_hz(uint16_t ch)
{
	static const uint16_t add[5] = { 0, 0, 8333, 16667 };
	unsigned r = ch % 5u;
	return r == 4 ? 0 : (ch - r) * 5000u + add[r];
}

static uint16_t air_channel(const radio_view_t *v)
{
	uint32_t hz = v->ch.rx_hz, rem = hz % 25000u;
	if (!v->am || air_hz(sd.air_ch) == hz)
		return sd.air_ch;	// 118.705 stays that, not 118.700
	return (uint16_t)(hz / 25000u * 5u + (rem < 4167u ? 0u : rem < 12500u ? 2u : rem < 20833u ? 3u : 5u));
}

static void sb_air(sbuf_t *b, uint16_t ch)
{
	sb_u32(b, ch / 200u, 1);
	sb_chr(b, '.');
	sb_u32(b, ch % 200u * 5u, 3);
}

static bool air_set(uint16_t ch)
{
	uint32_t hz = air_hz(ch);
	if (ch < AIR_LO || ch >= AIR_HI || !board_in_band(hz, false))
		return false;
	sd.air_ch = ch;
	radio_req_bcast_band(hz);
	sd.hold_ms = sd.now + HOLD_MS;
	return true;
}

static bool air_wide(void) { return ui_svc_setting_get(UI_SET_AIRBAND_STEP) != 833; }

// The next channel: each 25 kHz, or each of 8.33 kHz by its own name (.005 .010 .015 .030)
static void air_step(const radio_view_t *v, int dir)
{
	int c = air_channel(v), n = AIR_HI - AIR_LO;
	bool wide = air_wide(), ok;
	do {
		c = AIR_LO + (c - AIR_LO + n + dir) % n;
		ok = (wide ? c % 5 == 0 : c % 5 != 0 && c % 5 != 4) && air_hz((uint16_t)c) != v->ch.rx_hz;
	} while (!ok);
	(void)air_set((uint16_t)c);
}

// --- the stations of FM RADIO and of AIR BAND ---

static uint8_t fm_row_len(void) { return sd.air ? SIDE_AIR_ROW : SIDE_FM_ROW; }
static uint8_t fm_name_len(void) { return (uint8_t)(fm_row_len() - 2u); }
static uint8_t *fm_row(uint8_t i) { return fm_table() + 4 + i * fm_row_len(); }
static uint16_t fm_freq(uint8_t i) { return (uint16_t)(fm_row(i)[0] | fm_row(i)[1] << 8); }

// The station on now, as the table holds it: 10 kHz, or the channel
static uint16_t fm_now(const radio_view_t *v)
{
	return sd.air ? air_channel(v) : (uint16_t)(v->ch.rx_hz / 10000u);
}

static void fm_tune(uint8_t i)
{
	if (sd.air)
		(void)air_set(fm_freq(i));
	else
		radio_req_vfo_set(fm_freq(i) * 10000u);
}

static void fm_store(void)
{
	sd.fm[0] = 1;
	sd.fm_changed = !ui_svc_side_fm_store(sd.fm);	// a write is going on: again later
}

static void am_store(void)
{
	sd.am[0] = 1;
	sd.am_changed = !ui_svc_side_air_store(sd.am);
}

static void stations_store(void)
{
	if (sd.air)
		am_store();
	else
		fm_store();
}

static void fm_name(uint8_t i, char out[SIDE_AIR_ROW])
{
	uint8_t n = fm_name_len();
	memcpy(out, fm_row(i) + 2, n);
	out[n] = 0;
}

static void fm_name_set(uint8_t i, const char *name)
{
	char t[SIDE_AIR_ROW];
	str_copy(t, fm_name_len() + 1u, name);
	ui_side_upper(t);
	uint8_t n = (uint8_t)strlen(t);
	while (n > 0 && t[n - 1] == ' ')
		n--;
	memset(fm_row(i) + 2, 0, fm_name_len());
	memcpy(fm_row(i) + 2, t, n);
}

// The station that is on, into its place by frequency. Its name is the one it sends (RDS), else it is typed later; the
// air band sends none, so the cursor goes there
static void fm_save(const radio_view_t *v)
{
	uint16_t f = fm_now(v);
	uint8_t n = fm_table()[1], i = 0;
	sbuf_t s;
	while (i < n && fm_freq(i) < f)
		i++;
	sb_init(&s, msg, sizeof msg);
	if (i < n && fm_freq(i) == f) {
		sb_str(&s, "ALREADY STATION ");
	} else if (n >= SIDE_FM_MAX) {
		ui_toast("20 STATIONS: FULL");
		return;
	} else {
		memmove(fm_row((uint8_t)(i + 1u)), fm_row(i), (size_t)(n - i) * fm_row_len());
		fm_row(i)[0] = (uint8_t)f;
		fm_row(i)[1] = (uint8_t)(f >> 8);
		fm_name_set(i, sd.air ? "" : v->rds_ps);
		fm_table()[1]++;
		stations_store();
		if (sd.air) {
			sd.cur = (uint16_t)(i + 1u);
			ui_toast("SAVED: TYPE A NAME");
			return;
		}
		sb_str(&s, "SAVED: STATION ");
	}
	sb_u32(&s, i + 1u, 1);
	ui_toast(msg);
}

static void fm_delete(uint8_t i)
{
	uint8_t *t = fm_table();
	memmove(fm_row(i), fm_row((uint8_t)(i + 1u)), (size_t)(t[1] - i - 1u) * fm_row_len());
	t[1]--;
	if (sd.cur > t[1])
		sd.cur = t[1];
	stations_store();
	ui_toast("STATION DELETED");
}

// --- each mode's microphone gain ---

static uint8_t *level_of(uint8_t row) { return &sd.level[1u + row]; }

static void level_load(void)
{
	bool known = codeplug_kv_get(SIDE_LEVEL_KEY, sd.level, SIDE_LEVEL_LEN) >= (int)SIDE_LEVEL_LEN && sd.level[0] == 1;
	int32_t old = ui_svc_setting_get(UI_SET_MIC_GAIN);	// up to 0.10: one step for every digital mode
	for (uint8_t i = 0; i < SIDE_MODES; i++) {
		uint8_t *p = level_of(i);
		if (!known)
			*p = nav_mode[i] != RADIO_MODE_FM ? (uint8_t)old : MODE_LEVEL_NORMAL;
		if (*p < MODE_LEVEL_MIN || *p > MODE_LEVEL_MAX)
			*p = MODE_LEVEL_NORMAL;
		mode_level_set(nav_mode[i], *p);
	}
	sd.level[0] = 1;
}

static void level_set_at(uint8_t k, int step)
{
	uint8_t *p = level_of(k);
	step = step < (int)MODE_LEVEL_MIN ? (int)MODE_LEVEL_MIN : step > (int)MODE_LEVEL_MAX ? (int)MODE_LEVEL_MAX : step;
	if (*p == step)
		return;
	*p = (uint8_t)step;
	mode_level_set(nav_mode[k], *p);
	sd.level_changed = true;
	sd.level_ms = sd.now;
}

static void level_set(int step) { level_set_at((uint8_t)sd.cur, step); }

// P1/P2 on the air: the mic gain of the mode that transmits, from now on and for the next time
void ui_side_tx_mic(const radio_view_t *v, int dir)
{
	uint8_t k = mode_nav(v->ch.mode);
	if (k >= SIDE_MODES)
		return;
	level_set_at(k, *level_of(k) + dir);
	sbuf_t b;
	sb_init(&b, msg, sizeof msg);
	sb_str(&b, "MIC GAIN ");
	sb_str(&b, nav_name[k]);
	sb_chr(&b, ' ');
	sb_u32(&b, *level_of(k), 1);
	ui_toast(msg);
}

// --- the volume of the station that is heard (ui_side_station.h) ---

// P1 and P2 set it while the cursor is on the frequency, where they would change the channel
static bool station_keys(const radio_view_t *v)
{
	return sd.nav < NAV_MODES && sd.cur == 0 && sd.list == LIST_NONE && !sd.typing && !radio_page(v) && v->state != RS_TX &&
	       station_heard();
}

static void sb_station(sbuf_t *b, const station_t *s)
{
	if (s->call[0] != 0)
		sb_str(b, s->call);
	else
		sb_u32(b, s->id, 1);
}

static void sb_db(sbuf_t *b, int db)
{
	if (db > 0)
		sb_chr(b, '+');
	sb_i32(b, db);
	sb_str(b, " dB");
}

static void station_key(int dir)
{
	if (station_step(dir) != NULL)
		sd.vol_ms = sd.now | 1u;	// shown beside HEARING
}

static bool can_test(void) { return board.radio != NULL && board.radio->mic_test != NULL; }

static void test_set(bool on)
{
	sd.test = on;
	sd.test_ms = sd.test_at = sd.now;
	sd.loud_ms = 0;
	sd.test_level = (int16_t)board.radio->mic_test(on);
}

// The level with the mode's gain on it, dB below full scale
static int test_db(void)
{
	return (sd.test_level - 100) * 72 / 100 + mode_level_db(*level_of((uint8_t)sd.cur));
}

static void level_tick(const radio_view_t *v, uint32_t now)
{
	if (sd.level_changed && now - sd.level_ms >= 1000u && v->state != RS_TX)
		sd.level_changed = !ui_svc_side_level_store(sd.level);	// a write is going on: again later
	if (!sd.test)
		return;
	if (sd.page != 1 || v->state == RS_TX || now - sd.test_ms >= TEST_MS) {
		test_set(false);
		ui_dirty();
	} else if (now - sd.test_at >= 50u) {
		sd.test_at = now;
		sd.test_level = (int16_t)board.radio->mic_test(true);
		if (sd.test_level >= 0 && test_db() > -3)
			sd.loud_ms = now | 1u;
		ui_dirty();
	}
}

static void fm_load(void)
{
	if (codeplug_kv_get(SIDE_FM_KEY, sd.fm, SIDE_FM_LEN) != (int)SIDE_FM_LEN || sd.fm[0] != 1 || sd.fm[1] > SIDE_FM_MAX)
		memset(sd.fm, 0, sizeof sd.fm);
	if (codeplug_kv_get(SIDE_AIR_KEY, sd.am, SIDE_AIR_LEN) != (int)SIDE_AIR_LEN || sd.am[0] != 1 ||
	    sd.am[1] > SIDE_FM_MAX)
		memset(sd.am, 0, sizeof sd.am);
}

// P1 and P2: 0.1 MHz (or the air band's next channel) on the frequency, the next station on a station
static void fm_step(const radio_view_t *v, int dir)
{
	uint32_t lo, hi, hz = v->ch.rx_hz;
	uint8_t n = fm_table()[1];
	if (sd.cur != 0) {
		sd.cur = (uint16_t)((sd.cur - 1 + n + dir) % n + 1);
		fm_tune((uint8_t)(sd.cur - 1u));
		return;
	}
	if (sd.air) {
		air_step(v, dir);
		return;
	}
	radio_bcast_limits(&lo, &hi);
	hz = (hz / 100000u + (unsigned)dir) * 100000u;
	radio_req_vfo_set(hz > hi ? (lo + 99999u) / 100000u * 100000u : hz < lo ? hi / 100000u * 100000u : hz);
}

// --- the needle meter ---

bool ui_side_meter(void)
{
	return (sd.fm[2] & (SIDE_FM_METER | SIDE_FM_FALL)) != 0 && sd.nav < NAV_MODES && !ui_st.dual.on;
}

// The waterfall needs the receive audio, which only the FM receiver hands over. Elsewhere the needle stands in for it
static bool fall_here(const radio_view_t *v)
{
	return AUDIO_FALL && v->ch.mode == RADIO_MODE_FM && !v->am && !radio_page(v) && !ui_st.scanning;
}

static bool fall_shown(const radio_view_t *v)
{
	return ui_side_meter() && (sd.fm[2] & SIDE_FM_FALL) != 0 && fall_here(v);
}

// The level without the receiver's own noise: it reports both together, so an empty frequency would show several S. Up to
// 4 dB over the noise is nothing, from 12 dB the reading stands as it is
static int meter_dbm(const radio_view_t *v)
{
	int r = v->rssi_dbm, noise = v->bcast ? FLOOR_BCAST : sd.floor;
	if (v->state == RS_TX || r >= 0 || r <= noise + 4 || r < METER_MIN)
		return METER_MIN;
	return r >= noise + 12 ? r : METER_MIN + (r - METER_MIN) * (r - noise - 4) / 8;
}

// The noise: the highest reading in a second in which nothing was received. Later it follows, up slowly, as a signal
// that this mode can't receive must not turn into noise at once
static void floor_tick(const radio_view_t *v, uint32_t now)
{
	if (sd.floor == 0)
		sd.floor = FLOOR_START;
	if (radio_rx_frequency(v) != sd.floor_hz) {
		sd.floor_hz = radio_rx_frequency(v);
		sd.floor_new = true;
		sd.floor_ms = now;
		sd.floor_top = METER_MIN;
	}
	if (v->state != RS_IDLE || v->monitor || v->bcast || v->rssi_dbm >= 0 || v->rssi_dbm < METER_MIN) {
		sd.floor_ms = now;
		sd.floor_top = METER_MIN;
		return;
	}
	if (v->rssi_dbm > sd.floor_top)
		sd.floor_top = v->rssi_dbm;
	if (now - sd.floor_ms < FLOOR_MS)
		return;
	int16_t top = sd.floor_top, most = sd.floor_new ? FLOOR_NEW : sd.floor > FLOOR_MAX ? sd.floor : FLOOR_MAX;
	if (top > most)
		top = most;
	if (sd.floor_new)
		sd.floor = top;
	else if (top < sd.floor)
		sd.floor = (int16_t)(sd.floor - (sd.floor - top + 1) / 2);
	else if (top > sd.floor && ++sd.floor_n >= 4)
		sd.floor++;
	if (sd.floor_new || top <= sd.floor || sd.floor_n >= 4)
		sd.floor_n = 0;
	sd.floor_new = false;
	sd.floor_ms = now;
	sd.floor_top = METER_MIN;
}

static void meter_key(const radio_view_t *v)
{
	close_all();
	sd.keys = false;
	sd.page = 0;
	if (sd.nav >= NAV_MODES) {
		sd.nav = radio_nav(v);
		sd.cur = 0;
	}
	if ((sd.fm[2] & (SIDE_FM_METER | SIDE_FM_FALL)) == 0) {
		sd.fm[2] |= SIDE_FM_METER;
		ui_toast("S METER ON");
	} else if ((sd.fm[2] & SIDE_FM_FALL) == 0 && fall_here(v)) {
		sd.fm[2] = (uint8_t)((sd.fm[2] & ~SIDE_FM_METER) | SIDE_FM_FALL);
		ui_toast("WATERFALL ON");
	} else {
		ui_toast(fall_shown(v) ? "WATERFALL OFF" : "S METER OFF");
		sd.fm[2] &= (uint8_t)~(SIDE_FM_METER | SIDE_FM_FALL);
	}
	sd.needle = METER_MIN * 8;
	fm_store();
}

// SET > START HINTS: the start screen with the hints and the bar, or the short one
static void hints_toggle(void)
{
	sd.fm[2] ^= SIDE_FM_NO_HINTS;
	fm_store();
}

#if CONFIG_VOX
// SET > VOX: the setting, on every FM channel or off; view.vox_on says only whether it listens on this channel
static __attribute__((noinline)) bool vox_set_on(void)
{
	radio_settings_t s;
	radio_get_settings(&s);
	return s.vox != RADIO_VOX_OFF;
}
#endif

// ALL SETTINGS > Display > Start hints (UI_SET_START_HINTS): the same flag
// Read from what the side menu loaded at its start, not from the codeplug: ui_svc_setting_get is on every task's
// deepest path already (the crash report), and the menu that changes it comes after the load
bool ui_side_start_hints(void) { return (sd.fm[2] & SIDE_FM_NO_HINTS) == 0; }

void ui_side_start_hints_set(bool on)
{
	if (sd.loaded && ui_side_start_hints() != on)
		hints_toggle();
}

#if MDC_LISTEN
// SET > MDC ID: MDC-1200 IDs on every FM frequency, or only on the channels set to decode them
static void mdc_apply(void) { mdc_listen_set((sd.fm[2] & SIDE_FM_MDC) != 0); }
static void mdc_toggle(void)
{
	sd.fm[2] ^= SIDE_FM_MDC;
	mdc_apply();
	fm_store();
}
#endif

// Up fast and down slowly, as a needle goes
static void meter_tick(const radio_view_t *v, uint32_t now)
{
#if AUDIO_FALL
	bool fall = fall_shown(v);
	audio_fall_want(fall);
	if (fall && audio_fall_serial() != sd.fall) {
		sd.fall = audio_fall_serial();
		ui_dirty();
	}
#endif
	if (!ui_side_meter())
		return;
	floor_tick(v, now);
	if (now - sd.needle_ms < 50u)
		return;
	sd.needle_ms = now;
	int to = meter_dbm(v) * 8;
	int d = to - sd.needle;
	int step = d > 0 ? (d + 1) / 2 : d / 6;
	if (step == 0)
		step = d;
	if (step != 0) {
		sd.needle = (int16_t)(sd.needle + step);
		ui_dirty();
	}
}

static void fm_switch(const radio_view_t *v, const char *toast)
{
	close_all();
	sd.keys = sd.pending = false;
	sd.page = 0;
	sd.cur = 0;
	sd.nav = radio_nav(v);	// off CHAN, ZONES and SETUP; then it follows the radio (tick)
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	ui_toast(toast);
	sd.hold_ms = sd.now + HOLD_MS;
	ui_dirty();
}

// Back, or holding Back or 8: to where the radio was before FM RADIO
static void fm_off(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	fm_switch(v, sd.air ? "AIR BAND OFF" : "FM RADIO OFF");
	sd.air = false;
	sd.dual_again = sd.fm_dual;
	sd.fm_dual = false;
	radio_req_bcast_toggle();
}

// Holding 2: the broadcast radio, again: the air band, and again: the broadcast radio
static void fm_key(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	if (!radio_bcast_capable()) {
		ui_toast("NO FM RADIO");
		return;
	}
	if (sd.air) {
		fm_switch(v, "FM RADIO ON");
		sd.air = false;
		radio_req_bcast_band(0);
	} else if (!v->bcast) {
		sd.fm_rx = v->ch.rx_hz;
		sd.fm_tx = v->ch.tx_hz != 0 ? v->ch.tx_hz : v->ch.rx_hz;
		fm_switch(v, "FM RADIO ON");
		radio_req_bcast_toggle();
#if CONFIG_AM_RX
	} else if (radio_am_capable()) {
		fm_switch(v, "AIR BAND ON");
		sd.air = true;
		if (sd.air_ch == 0 || !air_set(sd.air_ch))	// the first time: the first station
			(void)air_set(sd.am[1] != 0 ? fm_freq(0) : AIR_START);
#endif
	} else {
		fm_off(v);
	}
}

// Holding 9: the tools (Satellite among them)
static void tools_key(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	if (radio_page(v))
		fm_off(v);
	close_all();
	sd.keys = false;
	sd.page = 0;
	ui_push(SCR_TOOLS, 0);
}

#if CONFIG_MONITOR_SCAN
// Holding 3: the frequency scan, which says what it finds
static void sweep_key(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	if (radio_page(v))
		fm_off(v);
	close_all();
	sd.keys = false;
	sd.page = 0;
	ui_push(SCR_MONITOR_SCAN, 0);
}
#endif

// EasyDV: a mode change on a stored channel (or its copy) stays on the channel's frequency and on the channel: the
// copy in the new mode (CH3*), the stored channel untouched. Holding Back goes back to it as stored
static uint16_t mode_on_chan;

// The mode the side menu rests on: its own frequencies come back with it
static void settle(const radio_view_t *v)
{
	sd.pending = false;
	if (sd.nav >= NAV_MODES)
		return;
	if (radio_nav(v) != sd.nav && v->state != RS_TX) {
		// AUTO is the VFO's search: it listens on the channel's frequency, in the VFO
		mode_on_chan = sd.nav != NAV_AUTO && !radio_page(v) && !v->bcast && !sd.air ?
			(!v->vfo ? v->channel_number : sd.src) : 0;
		enter_vfo(v, VFO_VARIANT_DEFAULT);
		mode_on_chan = 0;
	}
}

// The VFO in the side menu's mode: from the VFO on its frequency, else on the frequencies that mode had last. AUT
// listens where the radio is
static void enter_vfo(const radio_view_t *v, uint8_t variant)
{
	uint8_t mode = nav_mode[sd.nav];
	uint32_t rx = sd.rx[sd.nav], tx = sd.tx[sd.nav];
	if (sd.nav == NAV_AUTO && !radio_page(v)) {
		rx = v->ch.rx_hz;
		tx = radio_tx_frequency(v) != 0 ? radio_tx_frequency(v) : (uint32_t)((int32_t)rx + auto_shift(rx) * 1000);
		sd.rx[sd.nav] = rx;
		sd.tx[sd.nav] = tx;
	} else if ((v->vfo || mode_on_chan != 0) && !radio_page(v) && !v->bcast && !sd.air && v->ch.rx_hz != 0 &&
		   radio_nav(v) != NAV_AUTO && (mode == RADIO_MODE_FM || board_in_band(v->ch.rx_hz, true))) {
		// In the VFO a new mode stays on the frequency and its shift. From a channel, the FM radio, the air band, a
		// frequency it can't send on or AUTO (aut_go set where it goes) it is on the frequency it had last
		rx = v->ch.rx_hz;
		tx = radio_tx_frequency(v) != 0 ? radio_tx_frequency(v) : rx;
		sd.rx[sd.nav] = rx;
		sd.tx[sd.nav] = tx;
	}
	if (rx == 0) {
		rx = v->ch.rx_hz;	// the first time in this mode: where the radio is
		tx = v->ch.tx_hz != 0 ? v->ch.tx_hz : rx;
		if (radio_page(v) && sd.fm_rx != 0) {
			rx = sd.fm_rx;
			tx = sd.fm_tx;
		}
	}
	// A digital mode only where the radio can transmit: never on an air band or receive-only frequency it was
	// brought to from FM (it came up there in AM). Then where the radio is, else another mode's last one, else the
	// first band's start
	if (mode != RADIO_MODE_FM && !board_in_band(rx, true)) {
		uint32_t to = board_in_band(v->ch.rx_hz, true) ? v->ch.rx_hz : 0;
		for (int i = 0; to == 0 && i < NAV_MODES; i++)
			if (board_in_band(sd.rx[i], true))
				to = sd.rx[i];
		rx = tx = to != 0 ? to : board.band_count != 0 ? board.bands[0].lo_hz : rx;
		sd.rx[sd.nav] = sd.tx[sd.nav] = rx;
	}
	sd.src = mode_on_chan != 0 && rx == v->ch.rx_hz ? mode_on_chan : 0;
	sd.fm_dual = false;
	if (!v->vfo)
		radio_req_vfo(true);
	if (sd.air) {
		sd.air = false;
		radio_req_bcast_toggle();	// the mode's own frequency can be in the air band too, which wouldn't end it
		radio_req_vfo_set(rx);
	} else if (v->bcast)
		radio_req_vfo_set(rx);	// ends the broadcast radio: the VFO's own settings are back before the mode
	// Out of AUTO: the mode request is the search's way out (radio_auto_navigation); a separate stop would leave it
	// suspended if the mode were refused
	if (!ui_svc_vfo_mode(mode, variant)) {
		ui_toast("MODE NOT AVAILABLE");
		return;
	}
	if (sd.want != sd.nav) {
		sd.want = sd.nav;
		sd.want_tries = 0;
	}
	sd.want_ms = sd.now;
	radio_req_vfo_set(rx);
	if (mode != RADIO_MODE_AUTO)	// AUT sends nothing: its shift is for the mode it goes to
		radio_req_vfo_tx(tx == rx ? 0 : tx);
	sd.hold_ms = sd.now + HOLD_MS;
	changed();
}

// Holding Back: from the stored channel to the VFO and back, in the mode the radio is in. The edited copy of a channel
// (CH3*) is in the VFO already: it stays there as the VFO, so nothing typed is lost, and the next hold goes back to the
// channel as it is stored
void ui_side_vfo_toggle(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	if (radio_page(v)) {
		fm_off(v);
		return;
	}
	close_all();
	sd.keys = false;
	sd.page = 0;
	sd.cur = 0;
	if (sd.pending && sd.nav < NAV_MODES && radio_nav(v) != sd.nav) {
		settle(v);		// the mode scrolled to comes up in the VFO
		toast_vfo(sd.ab);
		return;
	}
	sd.pending = false;
	sd.nav = radio_nav(v);
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	if (!v->vfo) {
		enter_vfo(v, VFO_VARIANT_DEFAULT);
		toast_vfo(sd.ab);
	} else if (sd.src != 0) {
		sd.src = 0;
		changed();
		toast_vfo(sd.ab);
	} else {
		// The channel it was on, whatever the mode of the VFO; the first time the zone's
		if (!mem_go(sd.ab) && rows_zone(v) != 0) {
			radio_req_vfo(false);
			sd.hold_ms = sd.now + HOLD_MS;
			ui_toast(sd.ab ? "MEMORY B" : "MEMORY A");
		}
	}
	ui_dirty();
}

// Holding 8: from A to B and back. Each one is on its channel or on its VFO, with its own mode, frequencies and values
static void ab_key(const radio_view_t *v)
{
	if (v->state == RS_TX)
		return;
	if (radio_page(v)) {
		fm_off(v);
		return;
	}
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	close_all();
	sd.keys = sd.pending = false;
	sd.page = 0;
	sd.cur = 0;
	sd.src = 0;
	pack();
	sd.ab ^= 1u;
	unpack();
	radio_req_vfo_other();
	sd.hold_ms = sd.now + HOLD_MS;	// then the menu follows to its mode (tick)
	sd.nav = radio_nav(v);
	changed();
	if (!sd.mem[sd.ab].on || !mem_go(sd.ab))
		toast_vfo(sd.ab);
}

#if CONFIG_DUAL_WATCH
uint8_t ui_side_bands(ui_dual_ref_t r[2], ui_dual_ref_t ch[2], bool ok[2])
{
	for (uint8_t i = 0; i < 2; i++) {
		ok[i] = mem_find(i, &ch[i]);
		r[i] = sd.mem[i].on && ok[i] ? ch[i] : (ui_dual_ref_t){ true, 0, i };
	}
	return sd.ab;
}

void ui_side_bands_set(const ui_dual_ref_t r[2], uint8_t sel)
{
	if (!sd.loaded)
		return;
	for (uint8_t i = 0; i < 2; i++) {
		bool was = sd.mem[i].on;
		uint16_t num = sd.mem[i].num;
		sd.mem[i].on = !r[i].vfo;
		if (!r[i].vfo && codeplug_zone(r[i].zone, &zone_work) && r[i].pos < zone_work.count) {
			sd.mem[i].known = true;
			sd.mem[i].zone = r[i].zone;
			sd.mem[i].pos = r[i].pos;
			sd.mem[i].num = zone_work.channels[r[i].pos];
		}
		if (i != sel && (was != sd.mem[i].on || num != sd.mem[i].num))
			changed();	// the radio itself keeps where the one in use is
	}
	sd.hold_ms = sd.now + HOLD_MS;
	if (sel != sd.ab) {
		pack();
		sd.ab = sel;
		unpack();
		changed();
	}
}
#endif

// Holding 7: the next power level, from the highest back to the lowest
static void power_key(const radio_view_t *v)
{
	if (v->state == RS_TX || board.power_count == 0)
		return;
	uint8_t next = (uint8_t)((v->power + 1u) % board.power_count);
	radio_req_power(1);
	toast2("POWER ", ui_power_name(next, v->ch.tx_hz));
}

// Holding 1: the zone list, on the zone in use. OK goes into it, a digit picks one, as on the ZONE row
static void zones_key(const radio_view_t *v)
{
	uint16_t n = codeplug_zone_count();
	if (v->state == RS_TX || n == 0)
		return;
	close_all();
	sd.keys = false;
	sd.page = 0;
	sd.nav = NAV_ZONES;
#if SIDE_AUT
	sd.aut_went = NONE;	// walked away from where AUT went: it stays there
#endif
	sd.cur = v->zone_index < n ? v->zone_index : 0;
	sd.pending = false;
	sd.nav_ms = sd.now;
	ui_dirty();
}

void ui_side_menu_step(int dir)
{
	close_all();
	sd.keys = false;
	sd.page = 0;
	sd.cur = 0;
	uint8_t row = 0;
	while (row < NAV_COUNT - 1u && nav_order[row] != sd.nav)
		row++;
	sd.nav = nav_order[(row + NAV_COUNT + dir) % NAV_COUNT];
#if SIDE_AUT
	sd.aut_went = NONE;	// walked away from where AUT went: it stays there
#endif
	if (sd.nav == NAV_CHAN) {	// on the channel in use
		const radio_view_t *v = ui_view();
		sd.open_ms = 0;
		sd.cur = v->zone_pos < rows(v) ? v->zone_pos : 0;
	}
	sd.pending = sd.nav < NAV_MODES;
	sd.nav_ms = sd.now;
	ui_dirty();
}

// --- the stored values ---

static uint8_t *put32(uint8_t *p, uint32_t x)
{
	for (int i = 0; i < 4; i++)
		*p++ = (uint8_t)(x >> (8 * i));
	return p;
}

static uint32_t get32(const uint8_t *p)
{
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// The VFO in use into its record
static void pack(void)
{
	uint8_t *p = sd.rec[sd.ab];
	memset(p, 0, SIDE_KV_LEN);
	*p++ = SIDE_KV_VERSION;
	*p++ = sd.nav;
	for (int i = 0; i < SIDE_MODES; i++) {
		p = put32(p, sd.rx[i]);
		p = put32(p, sd.tx[i]);
	}
	uint8_t *m = p;
#if CONFIG_P25
	radio_p25_settings_t p25;
	radio_p25_settings(&p25);
	m = put32(put32(put32(m, p25.rx_nac | (uint32_t)p25.tx_nac << 16), p25.tx_dst), p25.rx_tgid);
#endif
	p += 12;
	m = p;
#if CONFIG_NXDN
	radio_nxdn_settings_t nx;
	radio_nxdn_settings(&nx);
	m = put32(put32(put32(m, nx.rx_ran | (uint32_t)nx.tx_ran << 8 | (nx.rate9600 ? 1u << 16 : 0)), nx.tx_dst), nx.rx_gid);
#endif
	p += 12;
	m = p;
#if CONFIG_M17
	radio_m17_settings_t m17;
	radio_m17_settings(&m17);
	*m++ = m17.can;
	memcpy(m, m17.dest, strlen(m17.dest) < 9 ? strlen(m17.dest) : 9);
#endif
	p += 10;
#if CONFIG_DSTAR
	dstar_route_t r;
	dstar_vfo_route_get(&r);
	for (int i = 0; i < DSTAR_ROUTE_FIELDS; i++)
		memcpy(p + 8 * i, r.call[i], strlen(r.call[i]));
#endif
	p += 24;
	*p++ = (uint8_t)((sd.mem[sd.ab].on ? 1u : 0) | (sd.mem[sd.ab].known ? 2u : 0));
	const uint16_t at[3] = { sd.mem[sd.ab].zone, sd.mem[sd.ab].pos, sd.mem[sd.ab].num };
	for (int i = 0; i < 3; i++) {
		*p++ = (uint8_t)at[i];
		*p++ = (uint8_t)(at[i] >> 8);
	}
	(void)m;
}

static void store(void)
{
	pack();
	if (ui_svc_side_store(sd.rec[0], sizeof sd.rec))
		sd.changed = false;
	else
		sd.change_ms = sd.now;	// a write is going on: later
}

static void theme_reload(void);

static void load(const radio_view_t *v)
{
	sd.loaded = true;
	fm_load();
#if MDC_LISTEN
	mdc_apply();
#endif
	level_load();
	station_load();
	theme_reload();	// the theme was set before the codeplug could be read
	if (ui_st.large_text) {		// Large text is gone from Settings: what an older version left on would stay on unseen
		ui_st.large_text = false;
		ui_svc_setting_set(UI_SET_LARGE_TEXT, 0);
	}
	sd.ab = v->vfo_index & 1u;
	for (uint16_t i = 0; i < 2; i++) {
		int n = codeplug_kv_get((uint16_t)(SIDE_KV_KEY + i), sd.rec[i], SIDE_KV_LEN);
		if ((n != (int)SIDE_KV_LEN && n != (int)SIDE_KV_OLD) || sd.rec[i][0] != SIDE_KV_VERSION) {
			sd.rec[i][0] = 0;	// none
			continue;
		}
		if (n == (int)SIDE_KV_OLD)
			memset(sd.rec[i] + SIDE_KV_OLD, 0, SIDE_KV_LEN - SIDE_KV_OLD);
		const uint8_t *p = sd.rec[i] + SIDE_KV_OLD;
		sd.mem[i].on = (p[0] & 1u) != 0;
		sd.mem[i].known = (p[0] & 2u) != 0;
		sd.mem[i].zone = (uint16_t)(p[1] | p[2] << 8);
		sd.mem[i].pos = (uint16_t)(p[3] | p[4] << 8);
		sd.mem[i].num = (uint16_t)(p[5] | p[6] << 8);
	}
	if (sd.rec[0][0] == 0 && sd.rec[1][0] == 0) {
		// The first start: hear every talkgroup, as nothing is programmed that could pick them
#if CONFIG_DMR
		ui_svc_setting_set(UI_SET_HEAR_ALL_DEFAULT, 1);
		ui_apply_setting(UI_SET_HEAR_ALL_DEFAULT, 1);
#endif
		return;
	}
	unpack();
}

// The record of the VFO in use into the radio. One never used starts with the values there are, on its own frequency
static void unpack(void)
{
	memset(sd.rx, 0, sizeof sd.rx);
	if (sd.rec[sd.ab][0] == 0)
		return;
	const uint8_t *p = sd.rec[sd.ab] + 2;
	for (int i = 0; i < SIDE_MODES; i++, p += 8) {
		uint32_t rx = get32(p), tx = get32(p + 4);
		if (board_in_band(rx, false)) {
			sd.rx[i] = rx;
			sd.tx[i] = tx;
		}
	}
#if CONFIG_P25
	radio_p25_settings_t p25;
	radio_p25_settings(&p25);
	p25.rx_nac = (uint16_t)(get32(p) & 0xFFFu);
	p25.tx_nac = (uint16_t)(get32(p) >> 16 & 0xFFFu);
	p25.tx_dst = get32(p + 4);
	p25.rx_tgid = (uint16_t)get32(p + 8);
	p25.unit_call = false;
	radio_req_p25_settings(&p25);
#endif
	p += 12;
#if CONFIG_NXDN
	radio_nxdn_settings_t nx;
	radio_nxdn_settings(&nx);
	nx.rx_ran = p[0] & 63u;
	nx.tx_ran = p[1] & 63u;
	nx.rate9600 = (p[2] & 1u) != 0;
	nx.tx_dst = (uint16_t)get32(p + 4);
	nx.rx_gid = (uint16_t)get32(p + 8);
	nx.unit_call = false;
	radio_req_nxdn_settings(&nx);
#endif
	p += 12;
#if CONFIG_M17
	radio_m17_settings_t m17;
	m17.can = p[0] & 15u;
	memcpy(m17.dest, p + 1, 9);
	m17.dest[9] = 0;
	radio_req_m17_settings(&m17);
#endif
	p += 10;
#if CONFIG_DSTAR
	dstar_route_t r;
	for (int i = 0; i < DSTAR_ROUTE_FIELDS; i++) {
		memcpy(r.call[i], p + 8 * i, 8);
		r.call[i][8] = 0;
	}
	dstar_vfo_route_set(&r);
#endif
}

// --- values ---

static uint32_t freq_rx(const radio_view_t *v)
{
	return sd.pending && sd.nav < NAV_MODES && sd.nav != NAV_AUTO && sd.rx[sd.nav] != 0 && radio_nav(v) != sd.nav ?
		sd.rx[sd.nav] : radio_rx_frequency(v);
}

static uint32_t freq_tx(const radio_view_t *v)
{
	if (sd.pending && sd.nav < NAV_MODES && sd.nav != NAV_AUTO && sd.rx[sd.nav] != 0 && radio_nav(v) != sd.nav)
		return sd.tx[sd.nav];
	if (aut_on(v) && sd.nav == NAV_AUTO)	// AUT keeps the shift for the mode it goes to; the radio sends nothing
		return sd.rx[NAV_AUTO] == v->ch.rx_hz && sd.tx[NAV_AUTO] != 0 ? sd.tx[NAV_AUTO] :
			(uint32_t)((int32_t)v->ch.rx_hz + auto_shift(v->ch.rx_hz) * 1000);
	uint32_t tx = radio_tx_frequency(v);
	return tx != 0 ? tx : v->ch.rx_hz;
}

static void sb_freq5(sbuf_t *b, uint32_t hz)
{
	sb_u32(b, hz / 1000000u, 3);
	sb_chr(b, '.');
	sb_u32(b, hz % 1000000u / 10u, 5);
}

static void sb_shift(sbuf_t *b, int32_t khz)
{
	if (khz == 0) {
		sb_str(b, "SIMPLEX");
		return;
	}
	sb_chr(b, khz < 0 ? '-' : '+');
	uint32_t a = (uint32_t)(khz < 0 ? -khz : khz);
	sb_u32(b, a / 1000u, 1);
	sb_chr(b, '.');
	sb_u32(b, a % 1000u, 3);
}

static int32_t shift_khz(const radio_view_t *v)
{
	if (v->reverse)		// the programmed one, which it goes back to
		return ((int32_t)v->ch.tx_hz - (int32_t)v->ch.rx_hz) / 1000;
	return ((int32_t)freq_tx(v) - (int32_t)freq_rx(v)) / 1000;
}

static const int16_t shifts[] = { 0, -600, -5000, -7600, -9400, 600, 5000, 7600 };	// 5 MHz: 70 cm in the USA; -9.4 MHz: hotspots

// The usual repeater offsets of the IARU Region 1 band plans in Austria and Germany, by the repeater's output
static int32_t auto_shift(uint32_t hz)
{
	if (hz >= 145575000u && hz <= 145793750u)
		return -600;
	if (hz >= 438650000u && hz <= 439425000u)
		return -7600;
	return 0;
}

static bool listen_all(const radio_view_t *v)
{
#if CONFIG_P25
	if (v->ch.mode == RADIO_MODE_P25) {
		radio_p25_settings_t s;
		radio_p25_settings(&s);
		return s.rx_tgid == 0;
	}
#endif
#if CONFIG_NXDN
	if (v->ch.mode == RADIO_MODE_NXDN) {
		radio_nxdn_settings_t s;
		radio_nxdn_settings(&s);
		return s.rx_gid == 0;
	}
#endif
#if CONFIG_DMR
	return v->dmr.hear_all_latch;
#else
	return true;
#endif
}

static void field_text(const radio_view_t *v, field_t f, char *out, size_t len)
{
	sbuf_t b;
	sb_init(&b, out, len);
	// Not on the mode yet: its values are not known
	if (sd.nav < NAV_MODES && radio_nav(v) != sd.nav && f != F_SHIFT && f != F_POWER) {
		sb_str(&b, "-");
		return;
	}
	switch (f) {
	case F_SHIFT:
		if (v->reverse)
			sb_str(&b, "REVERSE");
		else
			sb_shift(&b, shift_khz(v));
		break;
#if CONFIG_DMR
	case F_TS:
		sb_str(&b, "TS ");
		sb_u32(&b, v->dmr.active && v->dmr.ts ? v->dmr.ts : v->ch.timeslot == 2 ? 2u : 1u, 1);
		break;
	case F_CC: sb_u32(&b, v->dmr.active ? v->dmr.cc : v->ch.color_code, 1); break;
#endif
	case F_TG: {
		uint32_t id = talk_id(v);
		if (id != 0)
			sb_u32(&b, id, 1);
		else
			sb_str(&b, "PRIVATE");
		break;
	}
	case F_LISTEN: sb_str(&b, listen_all(v) ? "ALL TGS" : "TG ONLY"); break;
	case F_POWER: sb_str(&b, ui_power_name(v->power, v->ch.tx_hz)); break;
	case F_TXTONE:
	case F_RXTONE: {
		const subtone_t *t = f == F_TXTONE ? &v->ch.tx_tone : &v->ch.rx_tone;
		if (t->type == TONE_NONE)
			sb_str(&b, "OFF");
		else
			sb_tone(&b, t);
		break;
	}
	case F_WIDTH: sb_str(&b, v->ch.bw == RADIO_BW_25K ? "25 KHZ" : "12.5 KHZ"); break;
	case F_STEP: sb_str(&b, ui_svc_setting_get(UI_SET_AIRBAND_STEP) == 833 ? "8.33 KHZ" : "25 KHZ"); break;
	case F_VSTEP:
		if (v->vfo_step_auto)
			sb_str(&b, "AUTO ");
		sb_step(&b, v->vfo_step_hz);
		break;
	case F_SQUELCH: sb_u32(&b, v->squelch, 1); break;
#if CONFIG_M17
	case F_CAN: sb_u32(&b, v->m17.tx_can, 1); break;
#endif
	case F_DEST:
#if CONFIG_M17
		if (v->ch.mode == RADIO_MODE_M17)
			sb_str(&b, v->m17.talk[0] ? v->m17.talk : "ALL");
#endif
#if CONFIG_YSF
		if (v->ch.mode == RADIO_MODE_YSF)
			sb_str(&b, v->ysf.talk[0] ? v->ysf.talk : "ALL");
#endif
		break;
#if CONFIG_NXDN
	case F_RATE: sb_str(&b, (v->nxdn.flags & RADIO_NXDN_9600) ? "NXDN96" : "NXDN48"); break;
	case F_RAN:
		if (v->nxdn.rx_ran == 0)
			sb_str(&b, "ANY");
		else
			sb_u32(&b, v->nxdn.tx_ran, 1);
		break;
#endif
#if CONFIG_P25
	case F_NAC:
		if (v->p25.rx_nac == P25_NAC_ANY)
			sb_str(&b, "ANY");
		else
			sb_hex(&b, v->p25.tx_nac, 3);
		break;
#endif
#if CONFIG_YSF
	case F_TYPE:
		sb_str(&b, v->ysf.tx_dt == YSF_DT_VD_MODE1 ? "V/D-1" : v->ysf.tx_dt == YSF_DT_VOICE_FR ? "VW" : "DN");
		break;
	case F_DGID: sb_u32(&b, v->ysf.tx_dgid, 2); break;
#endif
#if CONFIG_DSTAR
	case F_UR:
	case F_RPT1:
	case F_RPT2: {
		dstar_route_t r;
		if (v->vfo)
			dstar_vfo_route_get(&r);
		else
			dstar_channel_read(v->channel_number, &v->ch, &r);
		const char *c = r.call[f - F_UR];
		sb_str(&b, c[0] ? c : f == F_UR ? "CQCQCQ" : "DIRECT");
		break;
	}
#endif
	case F_CALL: {
		char n[17];
		ui_svc_name_get(UI_NAME_RADIO, n);
		sb_str(&b, n[0] ? n : "SET IT");
		break;
	}
	case F_DMRID: {
		int32_t id = ui_svc_setting_get(UI_SET_DMR_ID);
		if (id == 0)
			sb_str(&b, "SET IT");
		else
			sb_u32(&b, (uint32_t)id, 1);
		break;
	}
	case F_NXDNID: sb_u32(&b, ui_svc_mode_id_get(CODEPLUG_KIND_NXDN), 1); break;
	case F_P25ID: sb_u32(&b, ui_svc_mode_id_get(CODEPLUG_KIND_P25), 1); break;
	case F_LIGHT:
		sb_u32(&b, ui_st.brightness, 1);
		sb_str(&b, " %");
		break;
	case F_HINTS: sb_str(&b, (sd.fm[2] & SIDE_FM_NO_HINTS) ? "OFF" : "ON"); break;
#if CONFIG_VOX
	case F_VOX: sb_str(&b, vox_set_on() ? "ON" : "OFF"); break;
	case F_VOXM: sb_str(&b, vox_set_on() ? "ON >" : "OFF >"); break;
	case F_VOXGAIN: sb_u32(&b, (uint32_t)ui_svc_setting_get(UI_SET_VOX_LEVEL), 1); break;
	case F_VOXDELAY:
		sb_u32(&b, (uint32_t)ui_svc_setting_get(UI_SET_VOX_TAIL_MS), 1);
		sb_str(&b, " MS");
		break;
#endif
#if MDC_LISTEN
	case F_MDC: sb_str(&b, (sd.fm[2] & SIDE_FM_MDC) ? "ON" : "OFF"); break;
#endif
	case F_IDS:
	case F_KEYS:
	case F_MIC:
	case F_VOL:
	case F_MENU:
	case F_MORE: sb_chr(&b, '>'); break;
	default: break;
	}
	ui_side_upper(out);
}

// --- changing values ---

static void set_listen(const radio_view_t *v, bool all)
{
	uint32_t tg = talk_id(v);
	(void)tg;
#if CONFIG_P25
	if (v->ch.mode == RADIO_MODE_P25) {
		radio_p25_settings_t s;
		if (!to_vfo(v))
			return;
		radio_p25_settings(&s);
		s.tx_dst = tg != 0 ? tg : s.tx_dst;
		s.rx_tgid = all ? 0 : (uint16_t)s.tx_dst;
		radio_req_p25_settings(&s);
		changed();
		return;
	}
#endif
#if CONFIG_NXDN
	if (v->ch.mode == RADIO_MODE_NXDN) {
		radio_nxdn_settings_t s;
		if (!to_vfo(v))
			return;
		radio_nxdn_settings(&s);
		s.tx_dst = tg != 0 ? (uint16_t)tg : s.tx_dst;
		s.rx_gid = all ? 0 : s.tx_dst;
		radio_req_nxdn_settings(&s);
		changed();
		return;
	}
#endif
#if CONFIG_DMR
	ui_svc_hear_all(all);
	ui_st.hear_all = all;
	ui_svc_setting_set(UI_SET_HEAR_ALL_DEFAULT, all);
	ui_apply_setting(UI_SET_HEAR_ALL_DEFAULT, all);
#endif
}

static void set_tg(const radio_view_t *v, uint32_t id)
{
	uint32_t max = v->ch.mode == RADIO_MODE_DMR ? CODEPLUG_DMR_ID_MAX : 0xFFFFu;
	if (id == 0 || id > max) {
		ui_toast("NOT A TALKGROUP");
		return;
	}
	if (v->ch.mode == RADIO_MODE_DMR) {
		ui_svc_talk_to(id, false, UI_TALK_TEMPORARY);
		return;
	}
	bool follow = !listen_all(v);
	if (!ui_svc_air_target(id)) {
		ui_toast("NOT ON THIS CHANNEL");
		return;
	}
	if (follow && v->vfo) {		// "TG only" means the one PTT calls
#if CONFIG_P25
		if (v->ch.mode == RADIO_MODE_P25) {
			radio_p25_settings_t s;
			radio_p25_settings(&s);
			s.tx_dst = id;
			s.rx_tgid = (uint16_t)id;
			radio_req_p25_settings(&s);
		}
#endif
#if CONFIG_NXDN
		if (v->ch.mode == RADIO_MODE_NXDN) {
			radio_nxdn_settings_t s;
			radio_nxdn_settings(&s);
			s.tx_dst = s.rx_gid = (uint16_t)id;
			radio_req_nxdn_settings(&s);
		}
#endif
	}
	changed();
}

static void set_shift(const radio_view_t *v, int32_t khz)
{
	uint32_t rx = v->ch.rx_hz, tx = (uint32_t)((int32_t)rx + khz * 1000);
	if (khz != 0 && !board_in_band(tx, true)) {
		ui_toast("TX OUT OF BAND");
		return;
	}
	if (aut_on(v)) {		// kept for the mode it goes to
		sd.rx[NAV_AUTO] = rx;
		sd.tx[NAV_AUTO] = tx;
		return;
	}
	if (!to_vfo(v))
		return;
	radio_req_vfo_tx(khz == 0 ? 0 : tx);
	sd.rx[radio_nav(v)] = rx;
	sd.tx[radio_nav(v)] = tx;
	changed();
}

static void set_freq(const radio_view_t *v, uint32_t hz)
{
	if (!to_vfo(v))
		return;
	int32_t khz = auto_shift(hz);
	uint32_t tx = (uint32_t)((int32_t)hz + khz * 1000);
	radio_req_vfo_set(hz);
	if (!aut_on(v))
		radio_req_vfo_tx(khz == 0 ? 0 : tx);
	sd.rx[radio_nav(v)] = hz;
	sd.tx[radio_nav(v)] = tx;
	sd.hold_ms = sd.now + HOLD_MS;
	changed();
	if (khz != 0) {
		sbuf_t b;
		sb_init(&b, msg, sizeof msg);
		sb_str(&b, "AUTO SHIFT ");
		sb_shift(&b, khz);
		ui_toast(msg);
	}
}

// --- AUT: every mode on one frequency ---

// AUTO's own menu (OK on AUTO): AUTOMATIC SWITCH goes to the mode heard, CONFIRM SWITCH asks first. HANG TIME: how
// long it stays in that mode once it is quiet there before AUTO tries every mode again; STAY: it stays

#if SIDE_AUT
static bool aut_asks(void) { return (sd.fm[2] & SIDE_FM_AUT_ASK) != 0; }
static const uint8_t aut_hang_s[4] = { 30, 60, 0, 10 };	// by SIDE_FM_AUT_HANG, 0 STAY
static uint8_t aut_hang(void) { return aut_hang_s[(sd.fm[2] & SIDE_FM_AUT_HANG) >> 6]; }
#define AUT_MENU_ROWS	3u

// The mode heard (monitor scan's MC_*): its row, and the VFO's variant. False: none the menu has
static bool aut_target(uint8_t mc, uint8_t *nav, uint8_t *variant)
{
	uint8_t mode;
	*variant = VFO_VARIANT_DEFAULT;
	switch (mc) {
	case MC_FM: mode = RADIO_MODE_FM; break;
	case MC_DMR: mode = RADIO_MODE_DMR; break;
	case MC_P25: mode = RADIO_MODE_P25; break;
	case MC_NXDN48:
	case MC_NXDN96:
		mode = RADIO_MODE_NXDN;
		*variant = mc == MC_NXDN96 ? VFO_VARIANT_SECOND : VFO_VARIANT_FIRST;
		break;
	case MC_YSF: mode = RADIO_MODE_YSF; break;
	case MC_M17: mode = RADIO_MODE_M17; break;
	case MC_DSTAR: mode = RADIO_MODE_DSTAR; break;
	default: return false;
	}
	*nav = mode_nav(mode);
	return *nav < SIDE_MODES && nav_mode[*nav] == mode;
}

static const char *aut_name(uint8_t mc)
{
	uint8_t n, variant;
	if (mc == MC_NXDN48 || mc == MC_NXDN96)
		return mc == MC_NXDN96 ? "NXDN96" : "NXDN48";
	return aut_target(mc, &n, &variant) ? nav_name[n] : "";
}

// To the mode heard, on AUT's frequency and shift; DMR with the color code and timeslot heard
static void aut_go(const radio_view_t *v, uint8_t mc)
{
	uint8_t n, variant;
	if (!aut_target(mc, &n, &variant) || v->state == RS_TX)
		return;
	uint32_t rx = v->monitor_scan.hz != 0 ? v->monitor_scan.hz : sd.rx[NAV_AUTO];
	uint32_t tx = sd.rx[NAV_AUTO] == rx && sd.tx[NAV_AUTO] != 0 ? sd.tx[NAV_AUTO] :
		(uint32_t)((int32_t)rx + auto_shift(rx) * 1000);
#if CONFIG_DMR
	uint8_t cc = v->monitor_scan.cc, ts = v->monitor_scan.ts;
#endif
	uint16_t code = v->monitor_scan.id;
	uint8_t dt = v->monitor_scan.ysf_dt;
	close_all();
	sd.keys = sd.pending = false;
	sd.page = 0;
	sd.cur = 0;
	if (rx == 0)
		return;
	sd.rx[n] = rx;
	sd.tx[n] = tx;
	sd.nav = n;
	enter_vfo(v, variant);
#if CONFIG_DMR
	if (mc == MC_DMR) {
		if (cc < 16u)
			ui_svc_dmr_color_code(cc);
		if (ts == 1u || ts == 2u)
			ui_svc_dmr_timeslot(ts);
	}
#endif
	sd.aut_code_mode = RADIO_MODE_AUTO;
	if (code != UINT16_MAX && (mc == MC_P25 || mc == MC_NXDN48 || mc == MC_NXDN96 || mc == MC_YSF || mc == MC_M17)) {
		sd.aut_code_mode = mc == MC_P25 ? RADIO_MODE_P25 : mc == MC_YSF ? RADIO_MODE_YSF :
			mc == MC_M17 ? RADIO_MODE_M17 : RADIO_MODE_NXDN;
		sd.aut_code = code;
		sd.aut_code_dt = mc == MC_YSF ? dt : 0xFFu;
		sd.aut_code_ms = sd.now;
	}
	sd.aut_went = aut_hang() == 0 ? NONE : n;
	sd.aut_quiet = sd.now;
	toast2(aut_name(mc), " HEARD");
	ui_dirty();
}

// What the radio hears in AUT, every UI pass: a mode held long enough is gone to, or asked about. SWITCH goes back to
// AUT when it has been quiet where it went
static void aut_tick(const radio_view_t *v, uint32_t now)
{
	uint8_t heard = MC_UNKNOWN, n, variant;
	// On AUTO with its search stopped (the radio core suspends it on a stop that a refused mode change left behind):
	// asking for AUTO again starts it (RREQ_MODE clears the suspension even when the mode is already AUTO)
	if (sd.nav == NAV_AUTO && v->vfo && v->ch.mode == RADIO_MODE_AUTO && v->monitor_scan.state == MC_OFF &&
	    !sd.pending && sd.want == NONE && v->state != RS_TX && !radio_page(v)) {
		if (sd.aut_off_ms == 0) {
			sd.aut_off_ms = now | 1u;
		} else if (now - sd.aut_off_ms >= AUT_RESTART_MS) {
			ui_svc_mode(RADIO_MODE_AUTO);
			sd.aut_off_ms = now | 1u;
		}
	} else {
		sd.aut_off_ms = 0;
	}
	if (aut_on(v) && v->monitor_scan.state == MC_HELD && aut_target(v->monitor_scan.mode, &n, &variant))
		heard = v->monitor_scan.mode;
	if (heard != sd.aut_heard) {
		sd.aut_heard = heard;
		sd.aut_since = now;
		sd.aut_done = false;
		ui_dirty();
	}
	if (heard != MC_UNKNOWN && !sd.aut_done && now - sd.aut_since >= AUT_HEAR_MS && v->state != RS_TX) {
		sd.aut_done = true;
		if (sd.pending || sd.want != NONE || (sd.nav != NAV_AUTO && sd.nav < NAV_MODES))
			return;		// on the way to another mode: that one, not the one heard
		if (!aut_asks()) {
			aut_go(v, heard);
			return;
		}
		sd.aut_ask = heard;
		sd.aut_ask_ms = now;
		if (sd.nav == NAV_AUTO && !sd.typing && (sd.list == LIST_NONE || sd.list == LIST_ASK)) {
			sd.list = LIST_ASK;
			sd.pick = 0;
		} else {
			toast2(aut_name(heard), " HEARD IN AUTO");
		}
		ui_dirty();
	}
	if (sd.list == LIST_ASK && (sd.nav != NAV_AUTO || now - sd.aut_ask_ms >= AUT_ASK_MS)) {
		sd.list = LIST_NONE;	// not answered, or AUT left
		ui_dirty();
	}
	if (sd.aut_went == NONE)
		return;
	if (sd.nav != sd.aut_went || !v->vfo || radio_page(v)) {
		sd.aut_went = NONE;	// gone elsewhere: it stays there
		return;
	}
	if (v->state == RS_RX || v->state == RS_TX || sd.typing || sd.list != LIST_NONE || ui_st.scanning)
		sd.aut_quiet = now;
	if (now - sd.aut_quiet >= aut_hang() * 1000u && radio_nav(v) == sd.aut_went) {
		sd.aut_went = NONE;
		sd.nav = NAV_AUTO;
		sd.cur = 0;
		enter_vfo(v, VFO_VARIANT_DEFAULT);
		ui_toast("AUTO: ALL MODES");
		ui_dirty();
	}
}

static const char *aut_question(void)
{
	sbuf_t b;
	sb_init(&b, msg, sizeof msg);
	sb_str(&b, aut_name(sd.aut_ask));
	sb_str(&b, " HEARD - SWITCH?");
	return msg;
}
#endif

#if CONFIG_M17
static void set_m17(const radio_view_t *v, int can, const char *dest)
{
	radio_m17_settings_t s = { .can = v->m17.tx_can };
	str_copy(s.dest, sizeof s.dest, v->m17.talk);
	if (!to_vfo(v))
		return;
	if (can >= 0)
		s.can = (uint8_t)can;
	if (dest != NULL)
		str_copy(s.dest, sizeof s.dest, dest);
	radio_req_m17_settings(&s);
	changed();
}
#endif

#if CONFIG_DSTAR
static void set_route(const radio_view_t *v, int which, const char *text)
{
	if (!to_vfo(v))
		return;
	dstar_route_t r;
	dstar_vfo_route_get(&r);
	str_copy(r.call[which], sizeof r.call[which], text);
	if (which == DSTAR_RPT1 && text[0] && r.call[DSTAR_RPT2][0] == 0) {
		// The gateway goes with the repeater: RPT2 is its call with module G
		size_t n = strlen(text);
		memcpy(r.call[DSTAR_RPT2], r.call[DSTAR_RPT1], sizeof r.call[DSTAR_RPT2]);
		if (n >= 2 && text[n - 2] == ' ')
			r.call[DSTAR_RPT2][n - 1] = 'G';
	}
	if (which != DSTAR_UR && text[0] == 0)	// both or none
		r.call[DSTAR_RPT1][0] = r.call[DSTAR_RPT2][0] = 0;
	if (!dstar_vfo_route_set(&r)) {
		ui_toast("CALL, SPACE, MODULE");	// "OE4XYZ B"
		return;
	}
	changed();
}
#endif

static void zone_enter(uint16_t z)
{
	radio_req_zone(z);
	sd.open_zone = z;
	sd.open_ms = sd.now + ZONE_MS;
}

static void zone_go(const radio_view_t *v, int dir)
{
	uint16_t n = codeplug_zone_count();
	if (n == 0)
		return;
	uint16_t z = (uint16_t)((v->zone_index + n + dir) % n);
	char name[CODEPLUG_NAME_LEN + 1];
	zone_enter(z);
	sd.src = 0;
	if (codeplug_zone_name(z, name)) {
		ui_side_upper(name);
		toast2("ZONE ", name);
	}
}

static void set_setting(uint8_t id, int32_t val, int32_t lo, int32_t hi)
{
	val = val < lo ? lo : val > hi ? hi : val;
	ui_svc_setting_set(id, val);
	ui_apply_setting(id, val);
}

#if CONFIG_VOX
// VOX gain and delay: the radio core keeps them (ui_svc_apply hands them over, as ALL SETTINGS does)
static void vox_value(uint8_t id, int32_t val, int32_t lo, int32_t hi)
{
	val = val < lo ? lo : val > hi ? hi : val;
	ui_svc_setting_set(id, val);
	ui_svc_apply(id, val);
	changed();
}
#endif

static void am_step(bool wide)	// the air band's channels: 25 or 8.33 kHz apart
{
	int32_t val = wide ? 2500 : 833;
	ui_svc_setting_set(UI_SET_AIRBAND_STEP, val);
	ui_apply_setting(UI_SET_AIRBAND_STEP, val);
}

static void step_key_fn(int dir)
{
	uint8_t id = (uint8_t)(UI_SET_KEY_FIRST + sd.cur);
	int32_t val = ui_svc_setting_get(id);
	for (int i = 0; i < KEYFN_COUNT; i++) {
		val = (val + KEYFN_COUNT + dir) % KEYFN_COUNT;
		if (ui_svc_key_offered(id, val)) {
			ui_svc_setting_set(id, val);
			return;
		}
	}
}

static bool key_fixed(uint8_t row)
{
	return row < 2u * KEYASSIGN_MENU_KEYS && (row & 1u) == 0;
}

// On a channel: the next one of its mode, through every zone
static void step(const radio_view_t *v, int dir)
{
	if (sd.page == 1) {
		level_set(*level_of((uint8_t)sd.cur) + dir);
		return;
	}
	if (sd.page == 2) {
		if (sd.cur < station_count())
			station_change((uint8_t)sd.cur, dir);
		return;
	}
	if (station_keys(v)) {
		station_key(dir);
		return;
	}
	if (sd.keys) {
		if (key_fixed(sd.cur))
			ui_toast("FIXED: SIDE MENU");
		else
			step_key_fn(dir);
		return;
	}
	field_t f = field();
	switch (f) {
	case F_STATION:
		fm_step(v, dir);
		break;
	case F_FREQ:
		if (radio_page(v)) {
			fm_step(v, dir);
			break;
		}
		if (v->vfo)
			radio_req_vfo_step((int8_t)dir);
		else
			radio_req_channel_step((int8_t)dir);	// the zone's channels, whatever their modes: the menu follows
		changed();
		break;
	case F_SHIFT: {
		int32_t k = shift_khz(v);
		int n = sizeof shifts / sizeof shifts[0], i = 0;
		while (i < n && shifts[i] != k)
			i++;
		set_shift(v, shifts[i == n ? 0 : (i + n + dir) % n]);
		break;
	}
#if CONFIG_DMR
	case F_TS: ui_svc_dmr_timeslot((v->dmr.active && v->dmr.ts ? v->dmr.ts : v->ch.timeslot) == 2 ? 1 : 2); break;
	case F_CC: ui_svc_dmr_color_code((uint8_t)(((v->dmr.active ? v->dmr.cc : v->ch.color_code) + 16 + dir) & 15)); break;
#endif
	case F_TG: {
		uint32_t id = talk_id(v) + (uint32_t)dir;
		if (id != 0)
			set_tg(v, id);
		break;
	}
	case F_LISTEN: set_listen(v, !listen_all(v)); break;
	case F_POWER: radio_req_power((int8_t)dir); break;
	case F_TXTONE:
	case F_RXTONE:
		radio_req_tone(f == F_TXTONE ? RADIO_TONE_TX : RADIO_TONE_RX,
			       tones_step(f == F_TXTONE ? &v->ch.tx_tone : &v->ch.rx_tone, dir));
		break;
	case F_WIDTH: radio_req_bandwidth(v->ch.bw == RADIO_BW_25K ? RADIO_BW_12K5 : RADIO_BW_25K); break;
	case F_STEP: am_step(ui_svc_setting_get(UI_SET_AIRBAND_STEP) == 833); break;
	case F_VSTEP: {
		int i = (int)vstep_at(v) + dir;
		vstep_set((uint8_t)(i < 0 ? 0 : i >= (int)VSTEPS ? VSTEPS - 1u : (unsigned)i));
		break;
	}
	case F_SQUELCH:
		if ((dir > 0 && v->squelch < 9) || (dir < 0 && v->squelch > 0))
			radio_req_squelch((int8_t)dir);
		break;
#if CONFIG_M17
	case F_CAN: set_m17(v, (v->m17.tx_can + 16 + dir) & 15, NULL); break;
#endif
#if CONFIG_NXDN
	case F_RATE:
		if (to_vfo(v)) {
			ui_svc_vfo_mode(RADIO_MODE_NXDN, (v->nxdn.flags & RADIO_NXDN_9600) ? VFO_VARIANT_FIRST :
					VFO_VARIANT_SECOND);
			changed();
		}
		break;
	case F_RAN:
		ui_svc_air_code((uint32_t)(((v->nxdn.rx_ran == 0 ? 0 : v->nxdn.tx_ran) + 64 + dir) & 63));
		changed();
		break;
#endif
#if CONFIG_P25
	case F_NAC: {
		uint32_t nac = (uint32_t)(v->p25.tx_nac + dir) & 0xFFFu;
		if (nac == P25_NAC_REPEAT_ANY)
			nac = (nac + (uint32_t)dir) & 0xFFFu;
		ui_svc_air_code(nac);
		changed();
		break;
	}
#endif
#if CONFIG_YSF
	case F_TYPE: {
		static const uint8_t t[] = { YSF_DT_VD_MODE2, YSF_DT_VOICE_FR, YSF_DT_VD_MODE1 };
		int i = v->ysf.tx_dt == YSF_DT_VOICE_FR ? 1 : v->ysf.tx_dt == YSF_DT_VD_MODE1 ? 2 : 0;
		if (ysf_type_set(v, t[(i + 3 + dir) % 3]))
			changed();
		break;
	}
	case F_DGID: ui_svc_air_code((uint32_t)((v->ysf.tx_dgid + 100 + dir) % 100)); break;
#endif
	case F_LIGHT: set_setting(UI_SET_BRIGHTNESS, ui_st.brightness + 10 * dir, 10, 100); break;
	case F_HINTS: hints_toggle(); break;
#if CONFIG_VOX
	case F_VOX: ui_svc_vox(!vox_set_on()); break;
	case F_VOXGAIN: vox_value(UI_SET_VOX_LEVEL, ui_svc_setting_get(UI_SET_VOX_LEVEL) + dir, 1, 10); break;
	case F_VOXDELAY:
		vox_value(UI_SET_VOX_TAIL_MS, ui_svc_setting_get(UI_SET_VOX_TAIL_MS) + 100 * dir, 0, 5000);
		break;
#endif
#if MDC_LISTEN
	case F_MDC: mdc_toggle(); break;
#endif
	default: break;
	}
}

// --- typing ---

static bool is_text(const radio_view_t *v, field_t f)
{
	(void)v;
	return f == F_STATION || f == F_UR || f == F_RPT1 || f == F_RPT2 || f == F_DEST || f == F_CALL;
}

static uint8_t entry_max(const radio_view_t *v, field_t f)
{
	switch (f) {
	case F_FREQ: return sd.air ? 6 : 8;
	case F_SHIFT: return 6;		// the sign and 5 digits of kHz
	case F_TG: return v->ch.mode == RADIO_MODE_DMR ? 8 : 5;
	case F_CC: case F_CAN: case F_RAN: case F_DGID: return 2;
	case F_NAC: return 3;
	case F_TXTONE: case F_RXTONE: return 4;
	case F_UR: case F_RPT1: case F_RPT2: case F_CALL: return 8;
	case F_STATION: return fm_name_len();
	case F_DEST: return v->ch.mode == RADIO_MODE_M17 ? 9 : 10;
	case F_DMRID: case F_P25ID: return 8;
	case F_NXDNID: return 5;
	default: return 0;
	}
}

static void entry_start(void)
{
	sd.typing = true;
	sd.len = 0;
	sd.text[0] = 0;
	sd.tap = 0;
}

static void entry_add(char c, uint8_t max)
{
	if (sd.len < max) {
		sd.text[sd.len++] = c;
		sd.text[sd.len] = 0;
	}
}

static const char *const tap_keys[10] = { " 0", "1/", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };

static void type_letter(int d, uint8_t max)
{
	const char *set = tap_keys[d];
	if (sd.tap == d + 1 && sd.now - sd.tap_ms < TAP_MS && sd.len > 0) {
		sd.tap_i = (uint8_t)((sd.tap_i + 1u) % strlen(set));
		sd.text[sd.len - 1] = set[sd.tap_i];
	} else {
		sd.tap_i = 0;
		entry_add(set[0], max);
	}
	sd.tap = (uint8_t)(d + 1);
	sd.tap_ms = sd.now;
}

static void type_digit(const radio_view_t *v, int d)
{
	if (own_page()) {
		if (d != 0 && sd.page == 1)
			level_set(d);
		return;
	}
	if (sd.keys) {
		if (key_fixed(sd.cur))
			ui_toast("FIXED: SIDE MENU");
		return;
	}
	field_t f = field();
	uint8_t max = entry_max(v, f);
	// The values with a key of their own
	if (f == F_TS && (d == 1 || d == 2)) {
		ui_svc_dmr_timeslot((uint8_t)d);
		return;
	}
	if (f == F_SQUELCH) {
		for (int n = d - v->squelch; n != 0; n += n > 0 ? -1 : 1)
			radio_req_squelch(n > 0 ? 1 : -1);
		return;
	}
#if CONFIG_VOX
	if (f == F_VOXGAIN) {
		vox_value(UI_SET_VOX_LEVEL, d == 0 ? 10 : d, 1, 10);	// 0 is 10, as on the keypad's end
		return;
	}
#endif
	if (max == 0)
		return;
	if (!sd.typing) {
		entry_start();
		if (f == F_SHIFT)
			entry_add('-', max);
		if (f == F_FREQ && v->bcast && d >= 8)
			entry_add('0', max);	// 99.9 is typed 9 9 9
	}
	if (is_text(v, f))
		type_letter(d, max);
	else
		entry_add((char)('0' + d), max);
}

static uint32_t entry_number(uint32_t base)
{
	uint32_t n = 0;
	for (uint8_t i = 0; i < sd.len; i++) {
		char c = sd.text[i];
		if (c >= '0' && c <= '9')
			n = n * base + (uint32_t)(c - '0');
		else if (base == 16 && c >= 'A' && c <= 'F')
			n = n * base + (uint32_t)(c - 'A' + 10);
	}
	return n;
}

static void commit(const radio_view_t *v)
{
	field_t f = field();
	uint32_t n = entry_number(f == F_NAC ? 16 : 10);
	char text[ENTRY_MAX + 1];
	uint8_t len = sd.len;
	while (len > 0 && sd.text[len - 1] == ' ')
		len--;
	memcpy(text, sd.text, len);
	text[len] = 0;
	bool empty = len == 0 || (f == F_SHIFT && len < 2);
	close_all();
	if (empty && !is_text(v, f))
		return;
	switch (f) {
	case F_FREQ: {
		if (sd.air) {
			for (uint8_t i = len; i < 6; i++)
				n *= 10u;
			if (len == 5 && (n / 10u % 10u == 2 || n / 10u % 10u == 7))
				n += 5u;	// 121.97 is said for 121.975
			if (len < 3 || n < AIR_LO * 5u || n >= AIR_HI * 5u)
				ui_toast("108 TO 137 MHZ");
			else if (n % 5u != 0 || !air_set((uint16_t)(n / 5u)))
				ui_toast("NO SUCH CHANNEL");
			break;
		}
		for (uint8_t i = len; i < 8; i++)
			n *= 10u;
		uint32_t hz = n * 10u;
		if (len < 3 || n > 99999999u || !board_in_band(hz, false))
			ui_toast("OUT OF BAND");
		else
			set_freq(v, hz);
		break;
	}
	case F_STATION:
		fm_name_set((uint8_t)(sd.cur - 1u), text);
		stations_store();
		break;
	case F_SHIFT: set_shift(v, text[0] == '-' ? -(int32_t)n : (int32_t)n); break;
	case F_TG: set_tg(v, n); break;
#if CONFIG_DMR
	case F_CC:
		if (!ui_svc_dmr_color_code((uint8_t)(n > 15 ? 16 : n)))
			ui_toast("0 TO 15");
		break;
#endif
#if CONFIG_M17
	case F_CAN:
		if (n > 15)
			ui_toast("0 TO 15");
		else
			set_m17(v, (int)n, NULL);
		break;
#endif
	case F_RAN:
	case F_DGID:
	case F_NAC:
		if (!ui_svc_air_code(n))
			ui_toast("NOT POSSIBLE");
		changed();
		break;
	case F_TXTONE:
	case F_RXTONE: {
		subtone_t t = { .type = n == 0 ? TONE_NONE : TONE_CTCSS, .value = (uint16_t)n };
		if (!tones_valid(&t))
			ui_toast("NOT A CTCSS TONE");
		else
			radio_req_tone(f == F_TXTONE ? RADIO_TONE_TX : RADIO_TONE_RX, t);
		break;
	}
	case F_DEST:
#if CONFIG_M17
		if (v->ch.mode == RADIO_MODE_M17) {
			set_m17(v, -1, text[0] ? text : "ALL");
			break;
		}
#endif
		ui_svc_ysf_destination(text);
		break;
#if CONFIG_DSTAR
	case F_UR:
	case F_RPT1:
	case F_RPT2: set_route(v, f - F_UR, text); break;
#endif
	case F_CALL:
		if (!empty && !ui_svc_name_set(UI_NAME_RADIO, text))
			ui_toast("BUSY: TRY AGAIN");
		break;
	case F_DMRID:
		if (n > CODEPLUG_DMR_ID_MAX)
			ui_toast("NOT A DMR ID");
		else
			ui_svc_setting_set(UI_SET_DMR_ID, (int32_t)n);
		break;
	case F_NXDNID:
	case F_P25ID:
		if (!ui_svc_mode_id_set(f == F_P25ID ? CODEPLUG_KIND_P25 : CODEPLUG_KIND_NXDN, n))
			ui_toast("NOT POSSIBLE");
		break;
	default: break;
	}
}

// --- lists over the fields ---

static uint16_t list_count(const radio_view_t *v)
{
	(void)v;
	if (sd.list == LIST_SAVE)
		return 3;
#if SIDE_AUT
	if (sd.list == LIST_ASK)
		return 2;
	if (sd.list == LIST_AUT)
		return AUT_MENU_ROWS;
#endif
	if (sd.list == LIST_ZONE)
		return (uint16_t)(codeplug_zone_count() + 1u);
	switch (field()) {
	case F_SHIFT: return sizeof shifts / sizeof shifts[0];
	case F_TS: case F_LISTEN: case F_WIDTH: case F_STEP: case F_RATE: case F_STATION: return 2;
	case F_POWER: return board.power_count;
	case F_TYPE: return 3;
	case F_VSTEP: return VSTEPS;
	default: return 0;
	}
}

static void list_text(const radio_view_t *v, uint16_t i, char *out, size_t len)
{
	sbuf_t b;
	sb_init(&b, out, len);
	if (sd.list == LIST_SAVE) {
		sb_str(&b, i == 0 ? "SAVE AS NEW" : i == 1 ? "OVERWRITE" : "UNDO EDITS");
		return;
	}
#if SIDE_AUT
	if (sd.list == LIST_AUT) {
		if (i < 2) {
			sb_str(&b, i == 0 ? "AUTO SWITCH" : "CONFIRM FIRST");	// draw_list: a dot on the one in use
		} else {
			sb_str(&b, "HANG TIME: ");
			if (aut_hang() == 0) {
				sb_str(&b, "STAY");
			} else {
				sb_u32(&b, aut_hang(), 1);
				sb_str(&b, " S");
			}
		}
		return;
	}
	if (sd.list == LIST_ASK) {
		if (i == 0) {
			sb_str(&b, "SWITCH TO ");
			sb_str(&b, aut_name(sd.aut_ask));
		} else {
			sb_str(&b, "STAY IN AUTO");
		}
		return;
	}
#endif
	if (sd.list == LIST_ZONE) {
		char name[CODEPLUG_NAME_LEN + 1] = "";
		if (i >= codeplug_zone_count())
			sb_str(&b, "+ NEW ZONE");
		else if (codeplug_zone_name(i, name))
			sb_str(&b, name);
		ui_side_upper(out);
		return;
	}
	switch (field()) {
	case F_SHIFT: sb_shift(&b, shifts[i]); break;
	case F_STATION: sb_str(&b, i ? "DELETE" : "TUNE"); break;
	case F_TS: sb_str(&b, i ? "TS 2" : "TS 1"); break;
	case F_LISTEN: sb_str(&b, i ? "TG ONLY" : "ALL TGS"); break;
	case F_WIDTH: sb_str(&b, i ? "25 KHZ" : "12.5 KHZ"); break;
	case F_STEP: sb_str(&b, i ? "25 KHZ" : "8.33 KHZ"); break;
	case F_VSTEP:
		if (i == 0)
			sb_str(&b, "AUTO");
		else
			sb_step(&b, (uint32_t)vstep[i] * 10u);
		break;
	case F_RATE: sb_str(&b, i ? "NXDN96" : "NXDN48"); break;
	case F_TYPE: sb_str(&b, i == 0 ? "DN" : i == 1 ? "VW" : "V/D-1"); break;
	case F_POWER: sb_str(&b, ui_power_name((uint8_t)i, v->ch.tx_hz)); break;
	default: break;
	}
	ui_side_upper(out);
}

static void list_open(const radio_view_t *v)
{
	sd.list = LIST_FIELD;
	char now[20], row[20];
	field_text(v, field(), now, sizeof now);
	sd.pick = 0;
	for (uint16_t i = 0; i < list_count(v); i++) {
		list_text(v, i, row, sizeof row);
		if (strcmp(now, row) == 0)
			sd.pick = (uint8_t)i;
	}
}

static void save_now(const radio_view_t *v, uint16_t number, uint16_t zone)
{
	static channel_t ch;	// too big for the UI task's stack
	ch = v->ch;
	ch.power = v->power;
	if (v->am)
		ch.rx_only = true;
	uint32_t tg = talk_id(v);
	sbuf_t b;
	sb_init(&b, ch.name, sizeof ch.name);
	sb_str(&b, v->am ? "AM" : nav_name[radio_nav(v)]);
	sb_chr(&b, ' ');
	if (tg != 0) {
		sb_u32(&b, tg, 1);
	} else {
		sb_u32(&b, v->ch.rx_hz / 1000000u, 3);
		sb_chr(&b, '.');
		sb_u32(&b, v->ch.rx_hz % 1000000u / 1000u, 3);
	}
	ui_toast(ui_svc_side_save(&ch, number, zone, tg) ? "SAVING" : "BUSY: TRY AGAIN");
}

static void undo(const radio_view_t *v)
{
	if (v->vfo) {
		radio_req_vfo(false);
	} else {
		radio_req_clear_temporary();
		ui_svc_talk_to(0, false, UI_TALK_DEFAULT);
	}
	sd.src = 0;
	ui_toast("EDITS UNDONE");
}

static void list_take(const radio_view_t *v)
{
	uint8_t i = sd.pick, list = sd.list;
	field_t f = field();
	sd.list = LIST_NONE;
	if (list == LIST_SAVE) {
		if (i == 0) {
			if (!to_vfo(v))
				return;
			sd.list = LIST_ZONE;
			sd.pick = (uint8_t)v->zone_index;
		} else if (i == 1) {
			uint16_t num = v->vfo ? sd.src : v->channel_number;
			if (v->vfo)
				save_now(v, num, 0);
			else
				ui_try_save_channel();
		} else {
			undo(v);
		}
		return;
	}
	if (list == LIST_ZONE) {
		save_now(v, 0, i >= codeplug_zone_count() ? SIDE_ZONE_NEW : i);
		return;
	}
#if SIDE_AUT
	if (list == LIST_ASK) {
		if (i == 0)
			aut_go(v, sd.aut_ask);
		return;
	}
	if (list == LIST_AUT) {		// OK picks the switch, or the next hang time: STAY, 10, 30, 60 s; Back closes it
		if (i == 0)
			sd.fm[2] &= (uint8_t)~SIDE_FM_AUT_ASK;
		else if (i == 1)
			sd.fm[2] |= SIDE_FM_AUT_ASK;
		else {
			static const uint8_t next[4] = { 1, 2, 3, 0 };	// 30 > 60 > STAY > 10 > 30
			uint8_t k = (uint8_t)((sd.fm[2] & SIDE_FM_AUT_HANG) >> 6);
			sd.fm[2] = (uint8_t)((sd.fm[2] & ~SIDE_FM_AUT_HANG) | (next[k] << 6));
		}
		fm_store();
		sd.list = LIST_AUT;
		return;
	}
#endif
	switch (f) {
	case F_SHIFT: set_shift(v, shifts[i]); break;
	case F_STATION:
		if (i != 0)
			fm_delete((uint8_t)(sd.cur - 1u));
		else
			fm_tune((uint8_t)(sd.cur - 1u));
		break;
#if CONFIG_DMR
	case F_TS: ui_svc_dmr_timeslot((uint8_t)(i + 1u)); break;
#endif
	case F_LISTEN: set_listen(v, i == 0); break;
	case F_STEP: am_step(i != 0); break;
	case F_VSTEP: vstep_set((uint8_t)i); break;
	case F_WIDTH: radio_req_bandwidth(i ? RADIO_BW_25K : RADIO_BW_12K5); break;
	case F_POWER:
		for (int n = i - v->power; n != 0; n += n > 0 ? -1 : 1)
			radio_req_power(n > 0 ? 1 : -1);
		break;
#if CONFIG_NXDN
	case F_RATE:
		if (to_vfo(v)) {
			ui_svc_vfo_mode(RADIO_MODE_NXDN, i ? VFO_VARIANT_SECOND : VFO_VARIANT_FIRST);
			changed();
		}
		break;
#endif
#if CONFIG_YSF
	case F_TYPE:
		if (ysf_type_set(v, i == 0 ? YSF_DT_VD_MODE2 : i == 1 ? YSF_DT_VOICE_FR : YSF_DT_VD_MODE1))
			changed();
		break;
#endif
	default: break;
	}
}

#if CONFIG_P25
static int p25_heard(const radio_view_t *v);

// OK on NAC: the NAC heard with ANY, for receiving and sending
static void take_nac(const radio_view_t *v)
{
	uint32_t nac = (uint32_t)p25_heard(v);
	char t[16];
	sbuf_t b;
	if (!ui_svc_air_code(nac)) {
		ui_toast("NOT POSSIBLE");
		return;
	}
	changed();
	static char toast[16];
	sb_init(&b, t, sizeof t);
	sb_str(&b, "NAC ");
	sb_hex(&b, nac, 3);
	sb_str(&b, " SET");
	memcpy(toast, t, sizeof toast);
	ui_toast(toast);
}
#endif

// --- keys ---

static void select_key(const radio_view_t *v)
{
	if (sd.typing) {
		commit(v);
		return;
	}
	if (sd.list != LIST_NONE) {
		list_take(v);
		return;
	}
	if (sd.nav == NAV_ZONES) {
		if (v->vfo)
			radio_req_vfo(false);
		zone_enter(sd.cur);
		sd.cur = 0;
		sd.src = 0;
		sd.nav = NAV_CHAN;
		return;
	}
	if (sd.nav == NAV_CHAN) {
		if (list_zone(v) && sd.cur < zone_work.count && chan_go(v, zone_work.channels[sd.cur]))
			sd.seen_ch = 0;		// the menu follows to the channel's mode (tick)
		return;
	}
	if (sd.nav == NAV_AUTO && sd.cur == 0 && !radio_page(v)) {	// AUT's own menu; its frequency is typed
		sd.list = LIST_AUT;
		sd.pick = 0;
		return;
	}
	if (sd.keys) {
		step(v, 1);
		return;
	}
	if (sd.page == 1) {
		if (can_test())
			test_set(!sd.test);
		return;
	}
	if (sd.page == 2) {
		if (sd.cur < station_count())
			station_remove((uint8_t)sd.cur);
		if (sd.cur != 0 && sd.cur >= station_count())
			sd.cur--;
		return;
	}
	field_t f = field();
	if (f == F_MIC || f == F_VOL) {
		sd.page = f == F_MIC ? 1 : 2;
		sd.cur = f == F_MIC && mode_nav(v->ch.mode) < SIDE_MODES ? mode_nav(v->ch.mode) : 0;
	} else if (f == F_IDS) {
		sd.page = PAGE_IDS;
		sd.cur = 0;
#if CONFIG_VOX
	} else if (f == F_VOXM) {
		sd.page = PAGE_VOX;
		sd.cur = sd.nav == NAV_SETUP ? 0 : 1;	// VOX on or off (in FM under the frequency)
#endif
	} else if (f == F_KEYS) {
		sd.keys = true;
		sd.cur = 0;
	} else if (f == F_MENU) {
		ui_push(SCR_HUB, 0);
	} else if (f == F_MORE) {
		ui_push(SCR_SETTINGS, 0);
	} else if (f == F_TG && v->ch.mode == RADIO_MODE_DMR && CONFIG_DMR) {
		ui_push(SCR_PICKER, 0);		// the contacts and the calls heard
	} else if (f == F_HINTS) {
		hints_toggle();
#if CONFIG_VOX
	} else if (f == F_VOX) {
		ui_svc_vox(!vox_set_on());
#endif
#if MDC_LISTEN
	} else if (f == F_MDC) {
		mdc_toggle();
#endif
	} else if (f == F_STATION) {
		fm_tune((uint8_t)(sd.cur - 1u));
#if CONFIG_P25
	} else if (f == F_NAC && p25_heard(v) >= 0) {
		take_nac(v);
#endif
	} else if (list_count(v) != 0) {
		list_open(v);
	} else if (entry_max(v, f) != 0) {
		entry_start();
	}
}

static void hold_select(const radio_view_t *v)
{
	if (sd.nav >= NAV_MODES || sd.pending)
		return;
	if (sd.nav == NAV_AUTO) {
		ui_toast("NOTHING TO SAVE IN AUTO");
		return;
	}
	if (sd.typing)
		commit(v);
	if (radio_page(v)) {
		if (sd.cur == 0) {
			fm_save(v);
		} else {
			sd.list = LIST_FIELD;
			sd.pick = 0;
		}
		return;
	}
	if (!v->vfo && !v->temporary) {
		ui_toast("NOTHING CHANGED");
		return;
	}
	sd.pick = 0;
	if (!v->vfo || sd.src != 0) {
		sd.list = LIST_SAVE;
	} else {
		sd.list = LIST_ZONE;
		sd.pick = (uint8_t)v->zone_index;
	}
}

static void back_key(const radio_view_t *v)
{
	if (sd.typing) {
		sd.tap = 0;
		if (sd.len > 0)
			sd.text[--sd.len] = 0;
		if (sd.len == 0 || (field() == F_SHIFT && sd.len == 1))
			close_all();
	} else if (sd.list != LIST_NONE) {
		sd.list = LIST_NONE;
	} else if (ui_st.banner.kind != UI_BANNER_NONE) {
		ui_st.banner.kind = UI_BANNER_NONE;
	} else if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
		ui_toast("SCAN STOPPED");
#if CONFIG_DMR
	} else if (v->ch.mode == RADIO_MODE_DMR && v->dmr.reply_active) {
		radio_req_reply_cancel();
#endif
	} else if (sd.keys) {
		sd.keys = false;
		sd.cur = setup_row(F_KEYS);
#if CONFIG_VOX
	} else if (sd.page == PAGE_VOX) {
		sd.page = 0;	// to VOX > on FM's or SET's page
		const uint8_t *pf = page_fields(v);
		sd.cur = 0;
		while (sd.cur < FIELDS_MAX - 1u && pf[sd.cur] != F_VOXM)
			sd.cur++;
#endif
	} else if (sd.page != 0) {
		sd.cur = setup_row(sd.page == 1 ? F_MIC : sd.page == 2 ? F_VOL : F_IDS);
		sd.page = 0;
	} else if (sd.nav >= NAV_MODES) {
		sd.nav = radio_nav(v);
		sd.cur = 0;
	} else if (radio_page(v)) {
		fm_off(v);
	} else {
		sd.cur = 0;
	}
}

static void move(const radio_view_t *v, int dir)
{
	if (sd.list != LIST_NONE) {
		uint16_t n = list_count(v);
		sd.pick = (uint8_t)((sd.pick + n + dir) % n);
		return;
	}
	if (sd.typing)
		commit(v);
	uint16_t n = rows(v);
	if (n != 0)
		sd.cur = (uint16_t)((sd.cur + n + dir) % n);
}

// Holding #: the talk target is the DMR page's
bool ui_side_talk_page(void)
{
	return sd.nav < NAV_MODES && nav_mode[sd.nav] == RADIO_MODE_DMR;
}

// Holding # in FM: the repeater's input is heard, and the output again. The next channel or frequency ends it too
bool ui_side_reverse(const radio_view_t *v)
{
	if (v->ch.mode != RADIO_MODE_FM || sd.nav >= NAV_MODES || nav_mode[sd.nav] != RADIO_MODE_FM || radio_page(v) || v->am ||
	    v->state == RS_TX)
		return false;
	if (ui_st.scanning)
		return false;
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		return false;
#endif
	close_all();
	if (v->reverse) {
		radio_req_reverse(false);
		ui_toast("REVERSE OFF");
	} else if (v->ch.rx_only || v->ch.tx_hz == 0 || v->ch.tx_hz == v->ch.rx_hz) {
		ui_toast("NO SHIFT TO REVERSE");
	} else {
		radio_req_reverse(true);
		ui_toast("REVERSE ON");
	}
	ui_dirty();
	return true;
}

bool ui_side_editing(void)
{
	return sd.typing || sd.list != LIST_NONE || sd.nav >= NAV_MODES;
}

#if CONFIG_DUAL_WATCH
// The held keys mean the same while dual watch runs
bool ui_side_dual_key(const radio_view_t *v, const input_event_t *ev)
{
	if (ui_st.entry)
		return false;
	if (ev->action == ACT_BACK && ev->gesture == GESTURE_PRESS && ui_st.banner.kind == UI_BANNER_NONE) {
#if CONFIG_DMR
		if (v->ch.mode == RADIO_MODE_DMR && v->dmr.reply_active) {
			radio_req_reply_cancel();
			return true;
		}
#endif
		ui_dual_back();
		return true;
	}
	if (ev->gesture != GESTURE_LONG)
		return false;
	switch (ev->action) {
	case ACT_DIGIT_0:
		ui_push(SCR_RECENT, 0);
		return true;
	case ACT_DIGIT_2:
		if (v->state == RS_TX)
			return true;
		if (radio_bcast_capable()) {
			ui_dual_stop();
			sd.fm_dual = true;
		}
		fm_key(v);
		return true;
	case ACT_DIGIT_5:
		ui_push(SCR_HELD_KEYS, 0);
		return true;
	case ACT_DIGIT_9:
#if CONFIG_MONITOR_SCAN
	case ACT_DIGIT_3:
#endif
	case ACT_DIGIT_6:
		ui_toast("NOT IN DUAL WATCH");
		return true;
	case ACT_DIGIT_7:
		power_key(v);
		return true;
	case ACT_DIGIT_8:
		ui_dual_select(!ui_st.dual.sel);
		return true;
	default:
		return false;
	}
}
#endif

bool ui_side_key(const radio_view_t *v, const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	ui_dirty();
	if (sd.pending && ev->action != ACT_MENU_UP && ev->action != ACT_MENU_DOWN)
		settle(v);
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		int d = ev->action - ACT_DIGIT_0;
		if (ev->gesture == GESTURE_LONG && d == 1 && !sd.typing)
			zones_key(v);
		if (ev->gesture == GESTURE_LONG && d == 2 && !sd.typing)
			fm_key(v);
#if CONFIG_MONITOR_SCAN
		if (ev->gesture == GESTURE_LONG && d == 3 && !sd.typing)
			sweep_key(v);
#endif
		if (ev->gesture == GESTURE_LONG && d == 5 && !sd.typing) {
			close_all();
			ui_push(SCR_HELD_KEYS, 0);
		}
		if (ev->gesture == GESTURE_LONG && d == 6 && !sd.typing)
			meter_key(v);
		if (ev->gesture == GESTURE_LONG && d == 7 && !sd.typing)
			power_key(v);
		if (ev->gesture == GESTURE_LONG && d == 8 && !sd.typing)
			ab_key(v);
		if (ev->gesture == GESTURE_LONG && d == 9 && !sd.typing)
			tools_key(v);
		if (ev->gesture == GESTURE_LONG && d == 0 && !sd.typing) {
			close_all();
			ui_push(SCR_RECENT, 0);		// the stations heard
		}
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sd.list != LIST_NONE) {
			if (sd.list != LIST_FIELD)
				return true;
			sd.list = LIST_NONE;	// typed over the list
		}
		if (sd.nav == NAV_CHAN || sd.nav == NAV_ZONES) {
			if (d > 0 && d <= rows(v))
				sd.cur = (uint8_t)(d - 1);
			return true;
		}
		type_digit(v, d);
		return true;
	}
	switch (ev->action) {
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		if (press || ev->gesture == GESTURE_LONG)
			move(v, ev->action == ACT_NAV_UP ? -1 : 1);
		return true;
	case ACT_NAV_LEFT:
	case ACT_NAV_RIGHT:
	case ACT_ENC_STEP: {
		int dir = ev->action == ACT_NAV_LEFT ? -1 : ev->action == ACT_NAV_RIGHT ? 1 : ev->value < 0 ? -1 : 1;
		if (ui_st.scanning) {
			radio_req_scan(dir < 0 ? RSCAN_DOWN : RSCAN_UP);	// the knob's way is the scan's, and on at once
			return true;
		}
		if (sd.list != LIST_NONE || sd.nav == NAV_CHAN || sd.nav == NAV_ZONES) {
			move(v, dir);
			return true;
		}
		if (sd.typing)
			commit(v);
		for (int n = ev->action == ACT_ENC_STEP ? (ev->value < 0 ? -ev->value : ev->value) : 1; n > 0; n--)
			step(v, dir);
		return true;
	}
	case ACT_USER_1:	// P1 and P2 held
	case ACT_USER_4:
		if (ev->gesture == GESTURE_LONG)
			zone_go(v, ev->action == ACT_USER_1 ? -1 : 1);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_LONG)
			hold_select(v);
		else if (ev->gesture == GESTURE_PRESS)
			select_key(v);
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS)
			back_key(v);
		return true;
	case ACT_CONTEXT:
		if (ev->gesture != GESTURE_PRESS)
			return false;
		if (sd.air && sd.nav < NAV_MODES) {
			if (!sd.typing && sd.list == LIST_NONE) {
				am_step(!air_wide());
				ui_toast(air_wide() ? "STEP 25 KHZ" : "STEP 8.33 KHZ");
			}
		} else if (field() == F_SHIFT && sd.typing) {
			sd.text[0] = sd.text[0] == '-' ? '+' : '-';
		} else if (field() == F_SHIFT) {
			set_shift(v, -shift_khz(v));
		} else {
			return false;	// the last caller's actions
		}
		return true;
	case ACT_QUICK:
		if (field() == F_NAC && ev->gesture == GESTURE_PRESS) {
			if (!sd.typing)
				entry_start();
			char *c = sd.len > 0 ? &sd.text[sd.len - 1] : NULL;
			if (c != NULL && *c >= 'A' && *c <= 'F')
				*c = *c == 'F' ? 'A' : (char)(*c + 1);
			else
				entry_add('A', 3);
			return true;
		}
		close_all();
		return false;
	default:
		return false;
	}
}

// --- every UI pass ---

#if SIDE_AUT
#define AUT_CODE_MS	4000u	// the mode change AUTO asked for has this long to come about

// The code AUTO heard with the mode, set on the VFO once the radio is in that mode: a repeater that opens only on its
// NAC, RAN, DG-ID or CAN takes the transmissions too. A DMR talkgroup, P25 or NXDN group is never taken: a call heard
// in passing would decide where one talks
static void aut_codes(const radio_view_t *v)
{
	if (sd.aut_code_mode == RADIO_MODE_AUTO)
		return;
	if (sd.now - sd.aut_code_ms > AUT_CODE_MS) {
		sd.aut_code_mode = RADIO_MODE_AUTO;
		return;
	}
	if (!v->vfo || v->ch.mode != sd.aut_code_mode || v->state == RS_TX)
		return;
	uint8_t m = sd.aut_code_mode;
	sd.aut_code_mode = RADIO_MODE_AUTO;
	switch (m) {
#if CONFIG_P25 || CONFIG_NXDN
	case RADIO_MODE_P25:
	case RADIO_MODE_NXDN:
		ui_svc_air_code(sd.aut_code);
		break;
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF:
		ui_svc_air_code(sd.aut_code);
		if (sd.aut_code_dt == YSF_DT_VD_MODE2 || sd.aut_code_dt == YSF_DT_VOICE_FR || sd.aut_code_dt == YSF_DT_VD_MODE1)
			ysf_type_set(v, sd.aut_code_dt);
		break;
#endif
#if CONFIG_M17
	case RADIO_MODE_M17:
		if (sd.aut_code < 16u)
			set_m17(v, sd.aut_code, NULL);
		break;
#endif
	default:
		break;
	}
	ui_dirty();
}
#endif

void ui_side_init(void)
{
	memset(&sd, 0, sizeof sd);
	sd.nav = NONE;
	sd.want = NONE;
#if SIDE_AUT
	sd.aut_went = NONE;
	sd.aut_code_mode = RADIO_MODE_AUTO;
#endif
}

static void goto_saved(void)
{
	radio_req_vfo(false);		// overwritten: back on the channel the VFO was a copy of
	sd.src = 0;
	sd.hold_ms = sd.now + HOLD_MS;
	if (sd.goto_zone == SIDE_ZONE_NEW || !codeplug_zone(sd.goto_zone, &zone_work))
		return;
	radio_req_zone(sd.goto_zone);
	for (uint16_t i = 0; i < zone_work.count; i++) {
		if (zone_work.channels[i] == sd.goto_ch) {
			radio_req_zone_pos(i);
			return;
		}
	}
}

#if CONFIG_DMR
// The color code and timeslot of the call heard, kept after it: with ALL TGS they can be others than the channel's
static void dmr_note(const radio_view_t *v)
{
	bool rx = v->ch.mode == RADIO_MODE_DMR && v->state == RS_RX && v->dmr.state == RDMR_RX;
	uint8_t cc = sd.dmr_cc, ts = sd.dmr_ts;
	if (rx && (!sd.dmr_rx || sd.dmr_hz != v->ch.rx_hz))
		cc = ts = 0;
	if (rx && v->dmr.rx_cc_known)
		cc = (uint8_t)(v->dmr.rx_cc + 1u);
	if (rx && v->dmr.rx_ts != 0)
		ts = v->dmr.rx_ts;
	if (rx)
		sd.dmr_hz = v->ch.rx_hz;
	if (cc != sd.dmr_cc || ts != sd.dmr_ts || rx != sd.dmr_rx)
		ui_dirty();
	sd.dmr_rx = rx;
	sd.dmr_cc = cc;
	sd.dmr_ts = ts;
}

#if CONFIG_P25
// The NAC of the call heard, kept after it
static void p25_note(const radio_view_t *v)
{
	if (v->ch.mode != RADIO_MODE_P25 || v->state != RS_RX || (v->p25.flags & RADIO_P25_RX) == 0 || v->p25.nac >= P25_NAC_ANY)
		return;
	if (sd.p25_nac != v->p25.nac + 1u || sd.p25_hz != v->ch.rx_hz)
		ui_dirty();
	sd.p25_nac = (uint16_t)(v->p25.nac + 1u);
	sd.p25_hz = v->ch.rx_hz;
}

// The NAC heard here while the radio takes every NAC, -1 none
static int p25_heard(const radio_view_t *v)
{
	if (v->ch.mode != RADIO_MODE_P25 || v->p25.rx_nac != P25_NAC_ANY || sd.p25_nac == 0 || sd.p25_hz != v->ch.rx_hz)
		return -1;
	return sd.p25_nac - 1;
}
#endif

#if CONFIG_YSF
static const char *ysf_dt_name(uint8_t dt)
{
	return dt == YSF_DT_VD_MODE1 ? "V/D-1" : dt == YSF_DT_VOICE_FR ? "VW" : dt == YSF_DT_DATA_FR ? "DATA" : "DN";
}

// The data type of the call heard: the radio receives every one, whatever it sends. Another one than it sends is said
// once a call
static void ysf_note(const radio_view_t *v)
{
	bool rx = v->ch.mode == RADIO_MODE_YSF && v->state == RS_RX && (v->ysf.flags & RADIO_YSF_RX) != 0;
	uint8_t dt = (uint8_t)(v->ysf.dt + 1u);
	if (rx && (!sd.ysf_rx || sd.ysf_dt != dt) && v->ysf.dt != v->ysf.tx_dt && v->ysf.dt != YSF_DT_DATA_FR) {
		sbuf_t b;
		sb_init(&b, msg, sizeof msg);
		sb_str(&b, ysf_dt_name(v->ysf.dt));
		sb_str(&b, " HEARD, YOU SEND ");
		sb_str(&b, ysf_dt_name(v->ysf.tx_dt));
		ui_toast(msg);
	}
	if (rx && (dt != sd.ysf_dt || sd.ysf_hz != v->ch.rx_hz || !sd.ysf_rx))
		ui_dirty();
	if (rx) {
		sd.ysf_dt = dt;
		sd.ysf_hz = v->ch.rx_hz;
	}
	sd.ysf_rx = rx;
}
#endif

// "CC 3 TS 2", YSF's "VW" or P25's "NAC 293"; false: not listening to all, or nothing received here
static bool sb_dmr_note(sbuf_t *b, const radio_view_t *v)
{
#if CONFIG_P25
	if (v->ch.mode == RADIO_MODE_P25) {
		int nac = p25_heard(v);
		if (nac < 0)
			return false;
		sb_str(b, "NAC ");
		sb_hex(b, (uint32_t)nac, 3);
		return true;
	}
#endif
#if CONFIG_YSF
	if (v->ch.mode == RADIO_MODE_YSF) {
		if (sd.ysf_dt == 0 || sd.ysf_hz != v->ch.rx_hz)
			return false;
		sb_str(b, ysf_dt_name((uint8_t)(sd.ysf_dt - 1u)));
		return true;
	}
#endif
	if (v->ch.mode != RADIO_MODE_DMR || !listen_all(v) || sd.dmr_hz != v->ch.rx_hz || (sd.dmr_cc == 0 && sd.dmr_ts == 0))
		return false;
	if (sd.dmr_cc != 0) {
		sb_str(b, "CC ");
		sb_u32(b, sd.dmr_cc - 1u, 1);
	}
	if (sd.dmr_ts != 0) {
		sb_str(b, sd.dmr_cc != 0 ? " TS " : "TS ");
		sb_u32(b, sd.dmr_ts, 1);
	}
	return true;
}
#endif

#if UI_SCOPE
static uint32_t tune_hz;	// ui_side_tune's frequency, until the radio is back on its own channel or VFO

void ui_side_tune(uint32_t hz)
{
	tune_hz = hz;
}
#endif

void ui_side_tick(const radio_view_t *v, uint32_t now_ms)
{
	sd.now = now_ms;
	if (v->ch.rx_hz == 0)
		return;			// the radio core hasn't published yet
	if (!sd.loaded) {
		load(v);
		sd.nav = radio_nav(v);
		ui_dirty();
	}
#if UI_SCOPE
	if (tune_hz != 0 && v->monitor_scan.state == MC_OFF && v->state != RS_TX) {	// the bandscope's OK
		uint32_t hz = tune_hz;
		tune_hz = 0;
		if (board_in_band(hz, false))
			set_freq(v, hz);
	}
#endif
	if (sd.open_ms != 0 && v->zone_index == sd.open_zone) {	// the zone is open: CHAN on the channel the radio took
		sd.open_ms = 0;
		if (sd.nav == NAV_CHAN)
			sd.cur = v->zone_pos;
		ui_dirty();
	}
	if (sd.fm_changed && v->state != RS_TX)
		fm_store();
	if (sd.am_changed && v->state != RS_TX)
		am_store();
	if (sd.air && !(v->vfo && v->am) && (int32_t)(now_ms - sd.hold_ms) >= 0) {	// ended elsewhere
		sd.air = false;
		sd.cur = 0;
		close_all();
		ui_dirty();
	}
	meter_tick(v, now_ms);
	level_tick(v, now_ms);
	{
		bool was = station_heard();
		station_tick(v, now_ms);
		if (was != station_heard())
			ui_dirty();
	}
#if CONFIG_SATELLITE_TLE
	if (ui_frame()->scr == SCR_SATELLITE || (sd.sat && v->state == RS_TX)) {
		sd.sat = true;
		sd.pending = false;
		sd.hold_ms = now_ms + 2u * HOLD_MS;	// until the radio is back on its own
	} else {
		sd.sat = false;
	}
#endif
#if CONFIG_MONITOR_SCAN
	if (v->monitor_scan.state != MC_OFF) {	// the view is on what it listens to, not on the mode's own frequency
		if (!aut_on(v))		// AUTO: a mode picked in the menu is gone to (settle), as from any other
			sd.pending = false;
		sd.hold_ms = now_ms + 2u * HOLD_MS;
	}
#endif
#if CONFIG_DMR
	dmr_note(v);
#endif
#if CONFIG_YSF
	ysf_note(v);
#endif
#if CONFIG_P25
	p25_note(v);
#endif
#if SIDE_AUT
	aut_tick(v, now_ms);
	aut_codes(v);
#endif
	uint8_t at = radio_nav(v);
	bool dual = false;
#if CONFIG_DUAL_WATCH
	dual = ui_st.dual.on;
	if (dual) {
		sd.pending = false;
		close_all();
		sd.keys = false;
		sd.page = 0;
		sd.src = 0;
		sd.cur = 0;
		sd.nav = at;
	} else if (sd.dual_again && !radio_page(v) && (int32_t)(now_ms - sd.hold_ms) >= 0) {
		sd.dual_again = false;
		ui_dual_key();
		return;
	}
#endif
	if (sd.want != NONE) {
		// The radio did not come to the mode asked: once more, a few times, then the menu follows the radio again
		if (at == sd.want || sd.nav != sd.want || radio_page(v) || v->state == RS_TX) {
			sd.want = NONE;
		} else if (now_ms - sd.want_ms >= WANT_RETRY_MS) {
			if (++sd.want_tries > WANT_TRIES) {
				sd.want = NONE;
				ui_toast("MODE CHANGE FAILED");
			} else {
				mode_on_chan = sd.src;	// a copy of a channel stays one
				enter_vfo(v, VFO_VARIANT_DEFAULT);
				mode_on_chan = 0;
			}
		}
		if (sd.want != NONE)
			sd.hold_ms = now_ms + HOLD_MS;	// the menu stays where it was asked to be
	}
	if (sd.pending) {
		if (now_ms - sd.nav_ms >= SETTLE_MS) {
			settle(v);
			ui_dirty();
		}
	} else if ((int32_t)(now_ms - sd.hold_ms) >= 0) {
		if (!dual && v->vfo && (v->vfo_index & 1u) != sd.ab) {	// dual watch left the other one in use
			pack();
			sd.ab = v->vfo_index & 1u;
			unpack();
			sd.hold_ms = now_ms + HOLD_MS;
			return;
		}
		if (!dual && !radio_page(v))
			mem_note(v);
		if (v->vfo && !radio_page(v) && at == NAV_AUTO) {
			sd.rx[at] = v->ch.rx_hz;	// its shift is its own: the radio sends nothing there
		} else if (v->vfo && !radio_page(v)) {
			if (sd.rx[at] != v->ch.rx_hz || sd.tx[at] != v->ch.tx_hz) {
				sd.rx[at] = v->ch.rx_hz;
				sd.tx[at] = v->ch.tx_hz;
				changed();
			}
		}
		if (sd.nav < NAV_MODES && sd.cur >= rows(v)) {	// AM has fewer fields
			sd.cur = 0;
			close_all();
			ui_dirty();
		}
		// A mode changed elsewhere (a channel step, quick settings): the menu follows
		if (sd.nav < NAV_MODES && sd.nav != at) {
			sd.nav = at;
			sd.cur = 0;
			close_all();
			ui_dirty();
		}
	}
	if (!v->vfo) {
		if (v->channel_number != sd.seen_ch) {
			bool loaded_here = sd.seen_ch == 0 && sd.nav == NAV_CHAN;
			sd.seen_ch = v->channel_number;
			if (loaded_here) {
				sd.nav = at;
				sd.cur = 0;
			}
			ui_dirty();
		}
		if ((int32_t)(now_ms - sd.hold_ms) >= 0)
			sd.src = 0;
	}
	uint16_t zone, num = ui_svc_side_saved(&zone);
	if (num != 0) {
		sbuf_t b;
		sb_init(&b, msg, sizeof msg);
		sb_str(&b, "SAVED AS CH ");
		sb_u32(&b, num, 1);
		ui_toast(msg);
		sd.goto_ch = num;
		sd.goto_zone = zone;
		sd.goto_ms = now_ms + GOTO_MS;
	}
	if (sd.goto_ch != 0 && (int32_t)(now_ms - sd.goto_ms) >= 0 && v->state != RS_TX) {
		// Not from the save itself: the radio core first has to follow what the edit did to the zone indexes
		goto_saved();
		sd.goto_ch = 0;
		ui_dirty();
	}
	if (sd.changed && now_ms - sd.change_ms >= STORE_MS && v->state != RS_TX)
		store();
}

bool ui_side_on(const radio_view_t *v)
{
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		return false;
#endif
	return ui_side_look(v);
}

bool ui_side_look(const radio_view_t *v)
{
	return !v->hotspot && gfx_bpp() != 1 && gfx_width() >= 220 && gfx_height() >= 300;
}

// --- drawing ---

static const side_colors_t themes[2] = {
	{ RGB565(0, 0, 0), SIDE_WHITE, SIDE_PANEL, SIDE_GRAY, SIDE_ORANGE, SIDE_AMBER, RGB565(0xFF, 0x60, 0x50),
	  RGB565(0x50, 0xE0, 0x70) },
	{ RGB565(255, 255, 255), RGB565(0, 0, 0), RGB565(0xE0, 0xE0, 0xE0), RGB565(0x50, 0x50, 0x50), RGB565(0, 0, 0),
	  RGB565(0xB8, 0xB8, 0xB8), RGB565(0xC0, 0, 0), RGB565(0, 0x80, 0x20) },
};
// CUSTOM: white on black until the codeplug editor gave it colors of its own
static const side_colors_t custom_default = {
	RGB565(0, 0, 0), RGB565(255, 255, 255), SIDE_PANEL, SIDE_GRAY, RGB565(255, 255, 255), RGB565(0x50, 0x50, 0x50),
	RGB565(0xFF, 0x60, 0x50), RGB565(0x50, 0xE0, 0x70)
};
static side_colors_t custom;
const side_colors_t *side_colors = &themes[0];
static uint8_t theme_now = UI_THEME_DARK;

// Read again at every start and whenever the theme is set: the codeplug editor writes it while the radio is on
static void custom_load(void)
{
	uint8_t b[SIDE_THEME_LEN];
	custom = custom_default;
	if (codeplug_kv_get(SIDE_THEME_KEY, b, SIDE_THEME_LEN) < (int)SIDE_THEME_LEN || b[0] != 1u)
		return;
	color_t c[8];
	_Static_assert(sizeof(side_colors_t) == sizeof c, "the stored colors are side_colors_t's, in its order");
	for (unsigned i = 0; i < 8u; i++)
		c[i] = (color_t)(b[1u + 2u * i] | b[2u + 2u * i] << 8);
	memcpy(&custom, c, sizeof custom);
}

void ui_side_theme(uint8_t theme)
{
	theme_now = theme;
	if (theme == UI_THEME_HIGH_CONTRAST) {
		custom_load();
		side_colors = &custom;
	} else {
		side_colors = &themes[theme == UI_THEME_LIGHT ? 1 : 0];
	}
}

static void theme_reload(void)
{
	if (theme_now == UI_THEME_HIGH_CONTRAST)
		ui_side_theme(theme_now);
}

#define C_OR	(side_colors->accent)
#define C_AM	(side_colors->soft)
#define C_PN	(side_colors->panel)
#define C_WH	(side_colors->text)
#define C_GR	(side_colors->gray)
#define C_BK	(side_colors->bg)
#define C_RED	(side_colors->red)
#define C_GRN	(side_colors->green)
#define SIDE_W	40
#define BOX_X	43

// After gfx_clear: the side menu's own colors first in the screen's 16 (gfx_reserve). Without it a busy frame (the
// status bar's icons, the big frequency's shades) has used them all before a selected row asks for the dimmed accent
// and the accent, which became the nearest gray: the selection vanished on the radio (0.14.2)
static void reserve_colors(void)
{
	gfx_reserve(C_PN);
	gfx_reserve(C_WH);
	gfx_reserve(C_GR);
	gfx_reserve(C_OR);
	gfx_reserve(C_AM);
}

static int mid(int y, int h, const font_t *f) { return y + (h - f->h) / 2; }

static void text_right(const font_t *f, int x1, int y, const char *s, color_t c)
{
	gfx_text(f, x1 - gfx_text_width(f, s), y, s, c);
}

void ui_side_strip(const radio_view_t *v, radio_state_t st, const char *mode, int h)
{
	const font_t *f = ui_layout.small;
	int w = gfx_width();
	bool wait = sd.pending && sd.nav < NAV_MODES && radio_nav(v) != sd.nav;
	const char *pill = st == RS_TX ? "TX" : st == RS_TX_DENIED ? "NO" : wait ? ".." : "RX";
	color_t pc = st == RS_TX || st == RS_TX_DENIED ? C_RED : st == RS_RX ? C_GRN : C_WH;
	gfx_fill(0, 0, w, h, C_PN);
	gfx_fill(0, 0, 26, h, pc);
	gfx_text(f, (26 - gfx_text_width(f, pill)) / 2, mid(0, h, f), pill, C_BK);
	char t[24];
	sbuf_t b;
	sb_init(&b, t, sizeof t);
	sb_str(&b, mode != NULL ? mode : sd.air ? "AIR" : v->am ? "AM" : nav_name[radio_nav(v)]);
	if (mode != NULL) {
		// the hotspot's: no channel of its own
#if CONFIG_DUAL_WATCH
	} else if (ui_st.dual.on) {
		sb_str(&b, " DUAL");
#endif
	} else if (sd.air) {
		sb_str(&b, !ui_st.scanning ? " BAND" : v->scan_down ? " SCAN DOWN" : " SCAN UP");
	} else if (v->bcast) {
		sb_str(&b, " RADIO");
	} else if (ui_st.scanning) {
		sb_str(&b, v->scan_down ? " SCAN DOWN" : " SCAN UP");	// the way the knob turned it
	} else if (v->reverse) {
		sb_str(&b, " REVERSE");
	} else if (v->vfo && sd.src == 0) {
		sb_str(&b, v->vfo_index ? " VFO B" : " VFO A");
	} else {
		sb_str(&b, " CH");
		sb_u32(&b, v->vfo ? sd.src : v->channel_number, 1);
		if (v->vfo || v->temporary)
			sb_chr(&b, '*');
		sb_str(&b, sd.ab ? " B" : " A");
	}
	int x = w - 2;
	if (!ui_st.no_battery) {
		const font_t *pf = ui_layout.tiny;
		color_t c = ui_st.battery_pct <= 15 ? C_RED : C_WH;
		char pct[6];
		sb_init(&b, pct, sizeof pct);
		sb_u32(&b, ui_st.battery_pct, 1);
		sb_chr(&b, '%');
		x -= gfx_text_width(pf, pct);
		gfx_text(pf, x, mid(0, h, pf), pct, c);
		x -= 25;
		gfx_icon_battery(x, (h - 11) / 2, 22, 11, ui_st.battery_pct, C_WH, c);
		x -= 5;
	}
	if (ui_st.locked) {
		x -= 9;
		gfx_fill(x, h / 2 - 1, 9, 7, C_OR);
		gfx_rect(x + 2, h / 2 - 6, 5, 6, C_OR);
		x -= 4;
	}
	if (ui_st.unread) {	// an envelope
		x -= 15;
		gfx_rect(x, h / 2 - 5, 15, 10, C_OR);
		for (int i = 1; i < 8; i++) {
			gfx_pixel(x + i, h / 2 - 5 + i * 5 / 8, C_OR);
			gfx_pixel(x + 14 - i, h / 2 - 5 + i * 5 / 8, C_OR);
		}
		x -= 4;
	}
	if (st == RS_RX) {
		int bars = v->rssi_dbm >= -70 ? 4 : v->rssi_dbm >= -90 ? 3 : v->rssi_dbm >= -105 ? 2 : 1;
		x -= 16;
		gfx_icon_bars(x, (h - 12) / 2, 16, 12, 4, (uint8_t)bars, C_WH, C_GR);
	}
	// The mode and the channel take what is left, in the smaller font when the icons need the room
	char fit[24];
	int room = x - 4 - 31;
	if (gfx_text_width(f, t) > room)
		f = ui_layout.tiny;
	gfx_text_fit(f, t, room, fit, sizeof fit);
	gfx_text(f, 31, mid(0, h, f), fit, C_WH);
	ui_strip_draws++;
}

static void draw_menu(const radio_view_t *v, int y, int h)
{
	const font_t *f = ui_layout.small;
	int n = NAV_COUNT, rh = (h - 2) / n;
	uint8_t at = radio_nav(v), heard = NONE;
#if SIDE_AUT
	// AUTO: the mode received is green, as RX is; also where AUTO went, while it receives there
	uint8_t variant;
	if (sd.aut_heard != MC_UNKNOWN && !aut_target(sd.aut_heard, &heard, &variant))
		heard = NONE;
	if (sd.aut_went != NONE && sd.aut_went == at && v->state == RS_RX)
		heard = at;
#endif
	for (int r = 0; r < n; r++) {
		int i = nav_order[r];
		int ry = y + r * rh + (r >= NAV_MODES ? 2 : 0);
		bool sel = i == sd.nav, on = i == at, rx = i == heard;
		gfx_fill(0, ry, SIDE_W, rh - 1, rx ? C_GRN : sel ? C_OR : on ? C_AM : C_PN);
		gfx_text(f, 3, mid(ry, rh - 1, f), v->am && i == mode_nav(RADIO_MODE_FM) ? "AM" : menu_name[i],
			 rx || sel ? C_BK : on ? C_OR : C_WH);
#if SIDE_AUT
		// AUTO went to the mode heard and comes back when it is quiet there (HANG TIME): it is still at work
		if (i == NAV_AUTO && sd.aut_went != NONE && !sel) {
			gfx_rect(0, ry, SIDE_W, rh - 1, C_OR);
			gfx_rect(1, ry + 1, SIDE_W - 2, rh - 3, C_OR);
		}
#endif
	}
}

static bool row_heard;	// draw_row: the value is what is heard (the talk group of a call), green

static void draw_row(int y, int h, const char *l, const char *val, bool sel, bool lock)
{
	const font_t *lf = ui_layout.tiny, *vf = ui_layout.small;
	int w = gfx_width();
	if (sel)
		gfx_fill(BOX_X, y, w - BOX_X, h, C_AM);
	gfx_text(lf, BOX_X + 4, mid(y, h, lf), l, sel ? C_WH : C_GR);
	int x1 = w - 4;
	if (lock) {
		x1 -= 9;
		gfx_fill(x1, y + h / 2 - 1, 9, 7, C_GR);
		gfx_rect(x1 + 2, y + h / 2 - 6, 5, 6, C_GR);
		x1 -= 4;
	}
	int room = x1 - (BOX_X + 4 + gfx_text_width(lf, l) + 6);
	const font_t *f = gfx_text_width(vf, val) <= room ? vf : lf;
	char out[24];
	gfx_text_fit(f, val, room, out, sizeof out);
	text_right(f, x1, mid(y, h, f), out, lock ? C_GR : row_heard ? C_GRN : sel ? C_OR : C_WH);
}

static void draw_freq(const radio_view_t *v, int y, int h)
{
	const font_t *f = ui_layout.large, *s = ui_layout.tiny;
	bool sel = sd.cur == 0 && sd.list == LIST_NONE, tx = v->state == RS_TX;
	char t[16];
	sbuf_t b;
	if (sel)
		gfx_fill(BOX_X, y, gfx_width() - BOX_X, h, C_AM);
	sb_init(&b, t, sizeof t);
	if (sel && sd.typing) {
		for (int i = 0; i < (sd.air ? 6 : 8); i++) {
			if (i == 3)
				sb_chr(&b, '.');
			sb_chr(&b, i < sd.len ? sd.text[i] : '-');
		}
	} else if (sd.air) {
		sb_air(&b, air_channel(v));
	} else {
		sb_freq5(&b, tx ? freq_tx(v) : freq_rx(v));
	}
	gfx_text(f, BOX_X + 5, y + 3, t, tx ? C_RED : sel ? C_OR : C_WH);
	sb_init(&b, t, sizeof t);
	if (sd.air) {
		sb_str(&b, air_wide() ? "# STEP 25 KHZ" : "# STEP 8.33 KHZ");
	} else if (v->bcast) {
		sb_str(&b, v->rds_ps[0] ? v->rds_ps : "RECEIVE ONLY");
	} else if (v->am) {
		sb_str(&b, "RECEIVE ONLY");
	} else {
		sb_str(&b, tx ? "RX " : "TX ");
		sb_freq5(&b, tx ? freq_rx(v) : freq_tx(v));
	}
	gfx_text(s, BOX_X + 5, y + h - s->h - 1, t, sel ? C_WH : C_GR);
}

// A name on a bar beside the menu: the channel's under the frequency, its zone's beside ZONE
static void draw_name(int y, int h, const char *name, color_t c)
{
	char t[24], o[24];
	gfx_fill(BOX_X, y, gfx_width() - BOX_X, h, C_PN);
	str_copy(t, sizeof t, name);
	ui_side_upper(t);
	gfx_text_fit(ui_layout.small, t, gfx_width() - BOX_X - 9, o, sizeof o);
	gfx_text(ui_layout.small, BOX_X + 5, mid(y, h, ui_layout.small), o, c);
}

static void draw_channel_name(const radio_view_t *v, int y, int h)
{
	channel_t ch;
	if (!v->vfo)
		draw_name(y, h, v->ch.name, C_WH);
	else if (sd.src != 0 && codeplug_channel(sd.src, &ch))	// edited and not saved yet
		draw_name(y, h, ch.name, C_WH);
	else
		draw_name(y, h, v->vfo_index ? "VFO B" : "VFO A", C_GR);
}

// Who talks now or talked last
// "CALL Name" (the ID database's text, a talker alias): the call sign onto call, the rest onto name. A text whose first
// word is not the call sign it is said to be for (with is set) is all name
static void split_call(const char *text, const char *with, char *call, size_t clen, char *name, size_t nlen)
{
	size_t n = 0;
	while (text[n] != '\0' && text[n] != ' ')
		n++;
	if (with != NULL) {
		size_t w = strlen(with);
		while (w > 0 && with[w - 1] == ' ')
			w--;
		bool same = n == w;
		for (size_t i = 0; same && i < n; i++)
			same = (text[i] | 0x20) == (with[i] | 0x20);
		str_copy(call, clen, with);
		for (size_t i = strlen(call); i > 0 && call[i - 1] == ' '; i--)
			call[i - 1] = '\0';
		str_copy(name, nlen, same ? (text[n] == ' ' ? text + n + 1 : "") : "");
		return;
	}
	str_copy(call, clen, text);
	if (n < clen)
		call[n] = '\0';
	str_copy(name, nlen, text[n] == ' ' ? text + n + 1 : "");
}

// Who is heard, or was last: the call sign (or the ID without one) and the name. False: nobody yet
static bool caller(const radio_view_t *v, char *call, size_t clen, char *name, size_t nlen)
{
	const char *text = "", *sent = NULL;
	uint32_t src = 0;
	bool rx = false;
	call[0] = name[0] = '\0';
	switch (v->ch.mode) {
#if CONFIG_DMR
	case RADIO_MODE_DMR: {
		rx = v->state == RS_RX && v->dmr.state != RDMR_IDLE;
		const radio_dmr_call_t *c = rx ? &v->dmr.call : &v->dmr.last;
		if (!rx && v->dmr.last_ms == 0)
			return false;
		text = rx && v->dmr.alias[0] ? v->dmr.alias : c->src_name;
		src = c->src;
		break;
	}
#endif
#if CONFIG_P25
	case RADIO_MODE_P25:
		rx = (v->p25.flags & RADIO_P25_RX) != 0;
		text = rx ? v->air_src_name : "";
		src = rx ? v->p25.src : 0;
		break;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
		rx = (v->nxdn.flags & RADIO_NXDN_RX) != 0;
		text = rx ? v->air_src_name : "";
		src = rx ? v->nxdn.src : 0;
		break;
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF: rx = (v->ysf.flags & RADIO_YSF_RX) != 0; sent = v->ysf.src; break;
#endif
#if CONFIG_M17
	case RADIO_MODE_M17: rx = (v->m17.flags & RADIO_M17_RX) != 0; sent = v->m17.src; break;
#endif
#if CONFIG_DSTAR
	case RADIO_MODE_DSTAR: rx = v->dstar.rx; sent = v->dstar.source; break;
#endif
	default: return false;
	}
	// The view forgets the station when its call ends: Recent has it
	for (uint8_t i = 0; !rx && text[0] == 0 && (sent == NULL || sent[0] == 0) && src == 0 && i < ui_recent_count(); i++) {
		const ui_recent_t *r = ui_recent_get(i);
		if (r->mode == v->ch.mode && !r->out) {
			if (sent != NULL)
				sent = r->name;
			else
				text = r->name;
			src = r->src;
		}
	}
	// A call sign saved in Recent after the call
	for (uint8_t i = 0; text[0] == 0 && sent == NULL && src != 0 && i < ui_recent_count(); i++)
		if (ui_recent_get(i)->src == src && !ui_recent_get(i)->out)
			text = ui_recent_get(i)->name;
	if (sent != NULL && sent[0] != 0) {
		// D-STAR, M17, YSF: the call sign as sent, the name from the ID database's call sign index (radio core)
		split_call(v->air_src_name, sent, call, clen, name, nlen);
	} else if (text[0]) {
		split_call(text, NULL, call, clen, name, nlen);
	} else if (src != 0) {
		sbuf_t b;
		sb_init(&b, call, clen);
		sb_u32(&b, src, 1);
	} else if (!rx) {
		return false;
	} else {
		str_copy(call, clen, "-");
	}
	ui_side_upper(call);
	ui_side_upper(name);
	return true;
}

// The talk group of the call heard (DMR, NXDN, P25), for the TALKGROUP row in green. False: none heard now
static bool heard_tg(const radio_view_t *v, uint32_t *tg)
{
	switch (v->ch.mode) {
#if CONFIG_DMR
	case RADIO_MODE_DMR:
		*tg = v->dmr.call.dst;
		return v->state == RS_RX && v->dmr.state != RDMR_IDLE && *tg != 0;
#endif
#if CONFIG_P25
	case RADIO_MODE_P25:
		*tg = v->p25.dst;
		return (v->p25.flags & RADIO_P25_RX) != 0 && *tg != 0;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
		*tg = v->nxdn.dst;
		return (v->nxdn.flags & RADIO_NXDN_RX) != 0 && *tg != 0;
#endif
	default:
		(void)tg;
		return false;
	}
}

// AUT's row under the frequency: what it does
static void draw_aut_state(const radio_view_t *v, int y, int h)
{
#if SIDE_AUT
	char t[24];
	sbuf_t b;
	sb_init(&b, t, sizeof t);
	if (v->monitor_scan.restore_fault) {
		sb_str(&b, "RADIO DID NOT RETUNE");
	} else if (!aut_on(v)) {
		sb_str(&b, "STARTING");
	} else if (sd.aut_heard != MC_UNKNOWN) {
		sb_str(&b, "HEARING ");
		sb_str(&b, aut_name(sd.aut_heard));
	} else {
		sb_str(&b, aut_asks() ? "LISTENING - CONFIRM" : "LISTENING - SWITCH");
	}
	draw_name(y, h, t, sd.aut_heard != MC_UNKNOWN ? C_OR : C_GR);
#else
	(void)v;
	(void)y;
	(void)h;
#endif
}

// AUTO while nothing is held: the mode it tries now, whether that mode's decoder has its sync, and the signal. What
// it shows on the radio tells why a mode is not found: no signal, never tried, tried but no sync
#if SIDE_AUT
static void draw_aut_wait(const radio_view_t *v, int y)
{
	const font_t *f = ui_layout.tiny;
	char t[28];
	sbuf_t b;
	bool sync = false;
	sb_init(&b, t, sizeof t);
	if (v->monitor_scan.state == MC_OFF) {
		sb_str(&b, "SEARCH STOPPED");
	} else if (v->monitor_scan.state == MC_LISTEN || v->monitor_scan.state == MC_SETTLE ||
		   v->ch.kind != CODEPLUG_KIND_AUTO) {
		sb_str(&b, "WAITING FOR A SIGNAL");
	} else {
		sb_str(&b, "TRYING ");
		sb_str(&b, nav_name[mode_nav(v->ch.mode)]);
		switch (v->ch.mode) {
#if CONFIG_DSTAR
		case RADIO_MODE_DSTAR: sync = v->dstar.rx; break;
#endif
#if CONFIG_M17
		case RADIO_MODE_M17: sync = (v->m17.flags & RADIO_M17_RX) != 0; break;
#endif
#if CONFIG_NXDN
		case RADIO_MODE_NXDN: sync = (v->nxdn.flags & RADIO_NXDN_RX) != 0; break;
#endif
#if CONFIG_P25
		case RADIO_MODE_P25: sync = (v->p25.flags & RADIO_P25_RX) != 0; break;
#endif
#if CONFIG_YSF
		case RADIO_MODE_YSF: sync = (v->ysf.flags & RADIO_YSF_RX) != 0; break;
#endif
		default: break;
		}
		if (sync)
			sb_str(&b, " - SYNC");
	}
	gfx_text(f, BOX_X + 4, y, t, sync ? C_OR : C_GR);
	sb_init(&b, t, sizeof t);
	if (v->rssi_dbm < 0 && v->rssi_dbm > -150) {
		sb_i32(&b, v->rssi_dbm);
		sb_str(&b, " dBm");
	} else {
		sb_chr(&b, '-');
	}
	gfx_text(f, BOX_X + 4, y + f->h, t, C_WH);
}
#endif

static void draw_heard(const radio_view_t *v, int y)
{
	const font_t *f = ui_layout.tiny;
	char t[48], fit[24];
	int w = gfx_width() - BOX_X - 8;
	bool rx = v->state == RS_RX;
	if (v->state == RS_TX_DENIED) {
		gfx_text(f, BOX_X + 4, y, "TX NOT POSSIBLE", C_RED);
		ui_deny_text(v, t, sizeof t);
		ui_side_upper(t);
		gfx_text_fit(f, t, w, fit, sizeof fit);
		gfx_text(f, BOX_X + 4, y + f->h, fit, C_WH);
		return;
	}
#if CONFIG_M17
	// Codec 2 is computed by the CPU: when it can't keep up, the radio core turns voice off (RADIO_M17_SLOW). The
	// longest decode and encode of a 20 ms block, the budget 18 ms
	if (v->ch.mode == RADIO_MODE_M17 && (v->m17.flags & RADIO_M17_SLOW) != 0) {
		sbuf_t b;
		gfx_text(f, BOX_X + 4, y, "CODEC 2 TOO SLOW", C_RED);
		sb_init(&b, t, sizeof t);
		sb_str(&b, "DEC ");
		sb_u32(&b, v->m17.dec_t10 / 10u, 1);
		sb_chr(&b, '.');
		sb_u32(&b, v->m17.dec_t10 % 10u, 1);
		sb_str(&b, " ENC ");
		sb_u32(&b, v->m17.enc_t10 / 10u, 1);
		sb_chr(&b, '.');
		sb_u32(&b, v->m17.enc_t10 % 10u, 1);
		sb_str(&b, " MS");
		gfx_text(f, BOX_X + 4, y + f->h, t, C_WH);
		return;
	}
#endif
	if (v->ch.mode == RADIO_MODE_FM) {
		sbuf_t b;
		gfx_text(f, BOX_X + 4, y, v->monitor ? "SQUELCH OPEN" : "SIGNAL", C_GR);
		sb_init(&b, t, sizeof t);
#if CONFIG_MDC1200
		// The MDC-1200 unit ID that is heard, afterwards the last one. As it is written: 4 hex digits
		if (!radio_page(v) && (rx ? v->mdc.source != 0 : !v->monitor && v->mdc.last_ms != 0)) {
			gfx_fill(BOX_X, y, gfx_width() - BOX_X, f->h, C_BK);
			gfx_text(f, BOX_X + 4, y, rx ? "HEARING MDC ID" : "LAST MDC ID", C_GR);
			sb_hex(&b, rx ? v->mdc.source : v->mdc.last_source, 4);
			if (rx) {
				sb_str(&b, "  ");
				sb_i32(&b, v->rssi_dbm);
				sb_str(&b, " dBm");
			}
			gfx_text(f, BOX_X + 4, y + f->h, t, rx ? C_GRN : C_WH);
			return;
		}
#endif
		if (rx || v->monitor) {
			sb_i32(&b, v->rssi_dbm);
			sb_str(&b, " dBm");
		} else {
			sb_str(&b, "-");
		}
		gfx_text(f, BOX_X + 4, y + f->h, t, rx ? C_GRN : C_WH);
		return;
	}
	int vol = 0;
	if (station_heard_db() != 0 || (sd.vol_ms != 0 && station_heard() && (int32_t)(sd.now - sd.vol_ms) < 1500)) {		// its own volume
		sbuf_t b;
		sb_init(&b, t, sizeof t);
		sb_db(&b, station_heard_db());
		vol = gfx_text_width(f, t) + 6;
		text_right(f, gfx_width() - 4, y, t, C_OR);
	}
	const char *head = rx ? "HEARING" : "LAST HEARD";
#if CONFIG_DMR
	char cc[16], both[28];
	sbuf_t h;
	sb_init(&h, cc, sizeof cc);
	if (sb_dmr_note(&h, v)) {
		sb_init(&h, both, sizeof both);
		sb_str(&h, rx ? "HEARING " : "HEARD ");
		sb_str(&h, cc);
		head = gfx_text_width(f, both) <= w - vol ? both : cc;	// beside its volume there is room for the numbers only
	}
#endif
	gfx_text(f, BOX_X + 4, y, head, C_GR);
	// the call sign large, the name beside it (the talk group is in its row)
	const font_t *cf = ui_layout.medium;
	char call[16], name[20];
	if (!caller(v, call, sizeof call, name, sizeof name))
		strcpy(call, "-");
	int cy = y + f->h;
	gfx_text_fit(cf, call, w, fit, sizeof fit);
	int cw = gfx_text(cf, BOX_X + 4, cy, fit, rx ? C_GRN : C_WH) - (BOX_X + 4);
	if (name[0] != '\0' && cw + 8 < w) {
		gfx_text_fit(f, name, w - cw - 8, fit, sizeof fit);
		gfx_text(f, BOX_X + 4 + cw + 8, cy + cf->h - f->h - 1, fit, rx ? C_WH : C_GR);
	}
}

static void draw_list(const radio_view_t *v, const char *title, int y, int y1)
{
	const font_t *f = ui_layout.small, *s = ui_layout.tiny;
	int w = gfx_width(), rh = f->h + 10;
	gfx_text(s, BOX_X + 4, y + 4, title, C_GR);
	y += s->h + 8;
	int n = list_count(v), fit = (y1 - y) / (rh + 2);
	int top = n <= fit || sd.pick < fit / 2 ? 0 : sd.pick - fit / 2 > n - fit ? n - fit : sd.pick - fit / 2;
	for (int i = top; i < n && i < top + fit; i++, y += rh + 2) {
		char t[20], o[20];
		int x = BOX_X + 10;
		color_t ink = i == sd.pick ? C_BK : C_WH;
		list_text(v, (uint16_t)i, t, sizeof t);
		gfx_fill(BOX_X + 4, y, w - BOX_X - 8, rh, i == sd.pick ? C_OR : C_PN);
#if SIDE_AUT
		if (sd.list == LIST_AUT && i < 2) {	// the switch in use: a dot before it
			int d = 8;
			if ((i == 1) == aut_asks())
				gfx_fill(x, y + (rh - d) / 2, d, d, ink);
			x += d + 6;
		}
#endif
		gfx_text_fit(f, t, w - 10 - x, o, sizeof o);
		gfx_text(f, x, mid(y, rh, f), o, ink);
	}
}

static void draw_channels(const radio_view_t *v, int y, int y1)
{
	static channel_t ch;	// too big for the stack
	const font_t *f = ui_layout.small, *s = ui_layout.tiny;
	int w = gfx_width(), rh = f->h + s->h + 8;
	char t[28], o[20];
	int n = rows(v);	// the zone's, of every mode
	sbuf_t b;
	str_copy(t, sizeof t, zone_work.name);
	ui_side_upper(t);
	gfx_text_fit(s, t, w - BOX_X - 30, o, sizeof o);
	gfx_text(s, BOX_X + 4, y + 4, o, C_GR);
	sb_init(&b, t, sizeof t);
	sb_u32(&b, (uint32_t)n, 1);
	text_right(s, w - 4, y + 4, t, C_GR);
	y += s->h + 8;
	if (n == 0) {
		gfx_text(s, BOX_X + 4, y + 4, "NONE STORED", C_WH);
		return;
	}
	int fit = (y1 - y) / rh;
	if (sd.cur >= n)
		sd.cur = (uint16_t)(n - 1);
	int top = sd.cur < fit ? 0 : sd.cur - fit + 1;
	for (int i = top; i < n && i < top + fit; i++, y += rh) {
		bool sel = i == sd.cur;
		if (sel)
			gfx_fill(BOX_X, y, w - BOX_X, rh, C_AM);
		uint16_t num = zone_work.channels[i];
		if (!codeplug_channel(num, &ch))
			continue;
		sb_init(&b, t, sizeof t);
		sb_u32(&b, num, 1);
		sb_chr(&b, ' ');
		sb_str(&b, ch.name);
		ui_side_upper(t);
		gfx_text_fit(f, t, w - BOX_X - 8, o, sizeof o);
		gfx_text(f, BOX_X + 4, y + 3, o, sel ? C_OR : C_WH);
		sb_init(&b, t, sizeof t);
		sb_freq5(&b, ch.rx_hz);
		const char *mode = mode_name(&ch);
		text_right(s, w - 4, y + 4 + f->h, mode, sel ? C_WH : C_GR);
		gfx_text_fit(s, t, w - BOX_X - 8, o, sizeof o);
		gfx_text(s, BOX_X + 4, y + 4 + f->h, o, sel ? C_WH : C_GR);
	}
}

static void draw_zones(const radio_view_t *v, int y, int y1)
{
	const font_t *f = ui_layout.small, *s = ui_layout.tiny;
	int w = gfx_width(), rh = f->h + 10, n = codeplug_zone_count();
	gfx_text(s, BOX_X + 4, y + 4, "SELECT ZONE", C_GR);
	y += s->h + 8;
	int fit = (y1 - y) / rh, top = sd.cur < fit ? 0 : sd.cur - fit + 1;
	for (int i = top; i < n && i < top + fit; i++, y += rh) {
		char t[CODEPLUG_NAME_LEN + 1] = "", o[20];
		bool sel = i == sd.cur, on = i == v->zone_index;
		if (sel)
			gfx_fill(BOX_X, y, w - BOX_X, rh, C_AM);
		codeplug_zone_name((uint16_t)i, t);
		ui_side_upper(t);
		gfx_text_fit(f, t, w - BOX_X - 18, o, sizeof o);
		gfx_text(f, BOX_X + 4, mid(y, rh, f), o, sel ? C_OR : C_WH);
		if (on)
			gfx_fill(w - 10, y + rh / 2 - 3, 6, 6, C_OR);
	}
}

static const char *key_fn_text(uint8_t row)
{
	static const char *const n[KEYFN_COUNT] = {
		[KEYFN_NONE] = "NOTHING", [KEYFN_MONITOR] = "MONITOR", [KEYFN_TALK_TARGET] = "TALK TO",
		[KEYFN_POWER] = "POWER", [KEYFN_ZONE_UP] = "NEXT ZONE", [KEYFN_ZONE_DOWN] = "PREV ZONE",
		[KEYFN_SCAN] = "SCAN", [KEYFN_EMERGENCY] = "EMERGENCY", [KEYFN_KEY_LOCK] = "KEY LOCK",
		[KEYFN_CALL_BACK] = "CALL BACK", [KEYFN_HOME_ZONE] = "HOME ZONE", [KEYFN_COPY_VFO] = "COPY VFO",
		[KEYFN_DUAL_WATCH] = "DUAL WATCH", [KEYFN_AB] = "A/B", [KEYFN_VFO_TOGGLE] = "VFO/CHAN",
		[KEYFN_TONE_BURST] = "1750 HZ", [KEYFN_TALK_LABEL] = "TG NAME", [KEYFN_DMR_REPLAY] = "REPLAY",
		[KEYFN_SCAN_SKIP] = "SCAN SKIP", [KEYFN_MONITOR_TOGGLE] = "MONITOR", [KEYFN_DGID_UP] = "DG-ID +",
		[KEYFN_DGID_DOWN] = "DG-ID -", [KEYFN_TALKAROUND] = "TALKAROUND", [KEYFN_BCAST_FM] = "FM RADIO",
	};
	static const char *const def[] = { "UP", "MONITOR", "DOWN", "SCAN", "VALUE -", "PREV ZONE", "VALUE +",
					   "NEXT ZONE" };
	int32_t fn = ui_svc_setting_get((uint8_t)(UI_SET_KEY_FIRST + row));
	if (key_fixed(row) || fn == KEYFN_DEFAULT)
		return row < sizeof def / sizeof def[0] ? def[row] : "DEFAULT";
	return fn > 0 && fn < KEYFN_COUNT && n[fn] != NULL ? n[fn] : "?";
}

// --- holding 5: what every key does when it is held ---

static const struct { const char *key, *what; } held[] = {
	{ "0", "RECENT CALLS" }, { "1", "ZONES" }, { "2", "FM RADIO / AIR BAND" },
#if CONFIG_MONITOR_SCAN
	{ "3", "SIGNAL FINDER" },
#endif
	{ "6", AUDIO_FALL ? "S METER / WATERFALL" : "S METER" }, { "7", "NEXT POWER" }, { "8", "A / B" },
	{ "9", "TOOLS" },
	{ "*", "LOCK KEYS" }, { "#", "DMR TG / FM REVERSE" }, { "MENU", "SAVE CHANNEL" }, { "BACK", "VFO / MEMORY" },
};
#define HELD_ROWS	(sizeof held / sizeof held[0])

static void held_draw(void)
{
	const font_t *f = ui_layout.tiny;
	const radio_view_t *v = ui_view();
	int w = gfx_width(), n = (int)HELD_ROWS + key_rows() / 2;
	gfx_clear(C_BK);
	reserve_colors();
	ui_side_strip(v, v->state, NULL, ui_layout.strip_h);
	int y = ui_layout.strip_h + 3;
	int rh = (ui_layout.hint_y - y - f->h - 2) / n;
	if (rh > f->h) {		// the title only where the rows still fit under it
		gfx_text(f, 4, y, "HOLD KEY", C_OR);
		y += f->h + 2;
	} else {
		rh = (ui_layout.hint_y - y) / n;
	}
	for (int i = 0; i < n; i++, y += rh) {
		const char *key, *what;
		if (i < (int)HELD_ROWS) {
			key = held[i].key;
			what = held[i].what;
		} else {		// the keys that SETUP > KEYS sets: as they are set
			uint8_t k = (uint8_t)(i - (int)HELD_ROWS);
			key = k < board.side_key_count ? board.side_key_names[k] :
				board.home_key_names[k - board.side_key_count];
			what = key_fn_text((uint8_t)(2u * k + 1u));
		}
		gfx_fill(0, y, w, rh - 1, C_PN);
		gfx_text(f, 6, mid(y, rh - 1, f), key, C_OR);
		gfx_text(f, 56, mid(y, rh - 1, f), what, C_WH);
	}
	ui_draw_bottom(&ui_st, "BACK");
}

// A digit held here does what the list says; any other key closes the list
static bool held_key(const input_event_t *ev)
{
	if (ev->gesture == GESTURE_REPEAT)
		return true;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		ui_go_home();
		if (ev->gesture == GESTURE_LONG && ev->action != ACT_DIGIT_5)
			(void)ui_home_key(ev);
		return true;
	}
	if (ev->gesture == GESTURE_PRESS)
		ui_go_home();
	return true;
}

const ui_scr_def_t ui_side_held_screen = {
	.name = "held-keys", .prefix = TR_NONE, .hint = TR_NONE, .key = held_key, .draw = held_draw,
};

static void draw_stations(const radio_view_t *v, int y, int y1)
{
	const font_t *s = ui_layout.tiny, *f = ui_layout.small;
	int n = fm_table()[1], w = gfx_width(), rh = 26, fit = (y1 - y) / rh;
	if (n == 0) {
		gfx_text(s, BOX_X + 4, y + 8, "HOLD MENU SAVES", C_GR);
		gfx_text(s, BOX_X + 4, y + 8 + s->h, "THE STATION", C_GR);
		return;
	}
	int top = sd.cur > fit ? sd.cur - fit : 0;
	for (int i = top; i < n && i < top + fit; i++, y += rh) {
		bool sel = i + 1 == sd.cur, on = fm_freq((uint8_t)i) == fm_now(v);
		char t[16];
		sbuf_t b;
		if (sel)
			gfx_fill(BOX_X, y, w - BOX_X, rh, C_AM);
		sb_init(&b, t, sizeof t);
		if (sd.air) {
			sb_air(&b, fm_freq((uint8_t)i));
		} else {
			sb_u32(&b, fm_freq((uint8_t)i) / 100u, 1);
			sb_chr(&b, '.');
			sb_u32(&b, fm_freq((uint8_t)i) % 100u, 2);
		}
		text_right(f, BOX_X + (sd.air ? 67 : 62), mid(y, rh, f), t, on ? C_OR : C_WH);
		if (sel && sd.typing) {
			str_copy(t, sizeof t - 1, sd.text);
			strcat(t, "_");
		} else {
			fm_name((uint8_t)i, t);
		}
		gfx_text(f, BOX_X + 72, mid(y, rh, f), t, sel || on ? C_OR : C_WH);
	}
}

// sin and cos of 0 to 48 degrees in steps of 4, times 1024
static const uint16_t sin4[13] = { 0, 71, 143, 213, 282, 350, 416, 481, 543, 602, 658, 711, 761 };
static const uint16_t cos4[13] = { 1024, 1022, 1014, 1002, 984, 962, 935, 904, 868, 828, 784, 737, 685 };

// r from the pivot, at pos 0 (left) to 1000 (right) of the scale
static void meter_at(int cx, int cy, int r, int pos, int *x, int *y)
{
	int a = (pos - 500) * 84 * 16 / 1000;		// 1/16 degree, 42 to each side
	int u = a < 0 ? -a : a, i = u / 64, k = u % 64;
	int s = sin4[i] + (sin4[i + 1] - sin4[i]) * k / 64, c = cos4[i] + (cos4[i + 1] - cos4[i]) * k / 64;
	*x = cx + (a < 0 ? -r : r) * s / 1024;
	*y = cy - r * c / 1024;
}

// S0 to S9 are the left 58 percent, 60 dB more the rest. d: 1/8 dB
static int meter_pos(int d)
{
	d -= METER_MIN * 8;
	int p = d <= 54 * 8 ? d * 580 / (54 * 8) : 580 + (d - 54 * 8) * 420 / (60 * 8);
	return p < 0 ? 0 : p > 1000 ? 1000 : p;
}

static void __attribute__((noinline)) draw_meter(const radio_view_t *v, int y, int h)
{
	static const struct { char t[4]; int16_t dbm; } marks[] = {
		{ "1", -141 }, { "3", -129 }, { "5", -117 }, { "7", -105 }, { "9", -93 }, { "20", -73 }, { "40", -53 }, { "60", -33 },
	};
	const font_t *f = ui_layout.tiny;
	int w = gfx_width() - BOX_X, cx = BOX_X + w / 2, cy = y + 120, x0, y0, x1, y1;
	gfx_fill(BOX_X, y, w, h, C_PN);
	for (int p = 0; p <= 1000; p += 3) {
		meter_at(cx, cy, 90, p, &x0, &y0);
		gfx_fill(x0, y0, 2, 2, p > 580 ? C_RED : C_WH);
	}
	for (int i = 0; i < 8; i++) {
		int p = meter_pos(marks[i].dbm * 8);
		color_t c = i > 4 ? C_RED : C_WH;
		for (int r = 84; r < 94; r++) {
			meter_at(cx, cy, r, p, &x0, &y0);
			gfx_fill(x0, y0, 2, 2, c);
		}
		meter_at(cx, cy, 104, p, &x0, &y0);
		gfx_text(f, x0 - gfx_text_width(f, marks[i].t) / 2, y0 - f->h / 2, marks[i].t, c);
	}
	// What it shows, in figures
	char t[12];
	sbuf_t b;
	bool none = v->state == RS_TX || v->rssi_dbm >= 0 || v->rssi_dbm < METER_MIN;
	int dbm = meter_dbm(v), over = dbm + 93;
	sb_init(&b, t, sizeof t);
	sb_chr(&b, 'S');
	if (none) {
		sb_chr(&b, '-');
	} else {
		sb_u32(&b, over >= 0 ? 9u : (uint32_t)((dbm - METER_MIN) / 6), 1);
		if (over >= 3) {
			sb_chr(&b, '+');
			sb_u32(&b, (uint32_t)over, 1);
		}
	}
	gfx_text(f, BOX_X + 4, y + h - f->h - 1, t, C_WH);
	if (!none) {
		sb_init(&b, t, sizeof t);
		sb_i32(&b, v->rssi_dbm);
		text_right(f, gfx_width() - 4, y + h - f->h - 1, t, C_GR);
	}
	// The needle, from the pivot below the panel
	int p = meter_pos(sd.needle);
	meter_at(cx, cy, 30, p, &x0, &y0);
	meter_at(cx, cy, 88, p, &x1, &y1);
	int n = y0 - y1;
	for (int i = 0; i <= n; i++)
		if (y0 - i < y + h)
			gfx_fill(x0 + (x1 - x0) * i / n - 1, y0 - i, 3, 1, C_OR);
}

#if AUDIO_FALL
static void sb_khz(sbuf_t *b, uint32_t hz)
{
	sb_u32(b, (hz + 50u) / 1000u, 1);
	sb_chr(b, '.');
	sb_u32(b, (hz + 50u) / 100u % 10u, 1);
}

// The audio from 0 to 4 kHz, the newest row at the top, and the band it takes
static void __attribute__((noinline)) draw_fall(int y, int h)
{
	const font_t *f = ui_layout.tiny;
	const int cw = 2, x0 = BOX_X + 4, fy = y + f->h + 1, ay = fy + (int)AUDIO_FALL_ROWS, cols = (int)AUDIO_FALL_COLS;
	// The colors every waterfall has, weak to strong: the same in every theme, on black
	const color_t pal[AUDIO_FALL_LEVELS] = {
		RGB565(0, 0, 0), RGB565(0, 0, 0x70), RGB565(0x10, 0x30, 0xD0), RGB565(0, 0x90, 0xFF), RGB565(0, 0xE0, 0xD0), C_GRN,
		RGB565(0xC8, 0xF0, 0), RGB565(0xFF, 0xD0, 0), RGB565(0xFF, 0x70, 0), C_RED
	};
	uint16_t lo, hi;
	char t[24];
	sbuf_t b;
	gfx_fill(BOX_X, y, gfx_width() - BOX_X, h, C_PN);
	gfx_fill(x0, fy, cols * cw, (int)AUDIO_FALL_ROWS, pal[0]);
	for (int r = 0; r < (int)AUDIO_FALL_ROWS; r++) {
		for (int c = 0, from; c < cols;) {
			color_t p = pal[audio_fall_at((uint8_t)r, (uint8_t)c)];
			for (from = c++; c < cols && pal[audio_fall_at((uint8_t)r, (uint8_t)c)] == p; c++)
				;
			if (p != pal[0])
				gfx_fill(x0 + from * cw, fy + r, (c - from) * cw, 1, p);
		}
	}
	for (int k = 1; k < 4; k++) {	// the scale, kHz
		int x = x0 + k * 1000 * 8 / 375 * cw;
		sb_init(&b, t, sizeof t);
		sb_u32(&b, (uint32_t)k, 1);
		if (k == 3)
			sb_str(&b, " KHZ");
		gfx_fill(x, ay, 1, 4, C_WH);
		gfx_text(f, x - gfx_text_width(f, "1") / 2, ay + 2, t, C_GR);
	}
	sb_init(&b, t, sizeof t);
	if (!audio_fall_running()) {
		sb_str(&b, "NO AUDIO HERE");
	} else if (!audio_fall_band(&lo, &hi)) {
		sb_str(&b, "AUDIO: NO SIGNAL");
	} else {
		sb_str(&b, "AUDIO ");
		sb_khz(&b, lo);
		sb_chr(&b, '-');
		sb_khz(&b, hi);
		sb_str(&b, " KHZ");
		gfx_fill(x0 + lo * 8 / 375 * cw, ay, (hi - lo) * 8 / 375 * cw, 2, C_GRN);
	}
	gfx_text(f, BOX_X + 4, y + 1, t, C_WH);
}
#endif

// Setup > Mic gain: every mode's step as a bar, the microphone's level below it
static void draw_levels(int y)
{
	const font_t *s = ui_layout.tiny, *f = ui_layout.small;
	const int w = gfx_width(), rh = 29, x0 = BOX_X + 62, bw = 8, pitch = 10;
	gfx_text(s, BOX_X + 4, y + 4, "MIC GAIN", C_OR);
	text_right(s, w - 4, y + 4, "5 NORMAL", C_GR);
	y += s->h + 8;
	for (uint8_t i = 0; i < SIDE_MODES; i++, y += rh) {
		bool sel = i == sd.cur;
		uint8_t n = *level_of(i);
		if (sel)
			gfx_fill(BOX_X, y, w - BOX_X, rh, C_AM);
		gfx_text(f, BOX_X + 4, mid(y, rh, f), nav_name[i], sel ? C_WH : C_GR);
		for (uint8_t k = 0; k < MODE_LEVEL_MAX; k++)
			gfx_fill(x0 + k * pitch, y + (rh - 14) / 2, bw, 14, k < n ? sel ? C_OR : C_WH : sel ? C_BK : C_PN);
		const char t[2] = { (char)('0' + n), 0 };
		text_right(f, w - 4, mid(y, rh, f), t, sel ? C_OR : C_WH);
	}
	y += 4;
	if (!sd.test) {
		gfx_text(s, BOX_X + 4, y + 6, can_test() ? "OK: MIC TEST" : "", C_GR);
		return;
	}
	bool loud = sd.loud_ms != 0 && (int32_t)(sd.now - sd.loud_ms) < 1000;
	gfx_text(s, BOX_X + 4, y, "LEVEL", C_WH);
	text_right(s, w - 4, y, sd.test_level < 0 ? "NOT NOW" : loud ? "TOO LOUD" : "", sd.test_level < 0 ? C_GR : C_RED);
	int n = sd.test_level <= 0 ? 0 : (test_db() + 48) / 2;		// 2 dB each, full scale at the right
	for (int k = 0; k < 24; k++)
		gfx_fill(BOX_X + 4 + k * 7, y + s->h + 2, 6, 10, k < n ? k >= 22 ? C_RED : C_GRN : C_PN);
}

// Setup > Station vol: the stations with a volume of their own, the one heard last first
static void draw_stations_vol(int y)
{
	const font_t *s = ui_layout.tiny, *f = ui_layout.small;
	const int w = gfx_width(), rh = 24;
	char t[16];
	sbuf_t b;
	gfx_text(s, BOX_X + 4, y + 4, "STATION VOL", C_OR);
	sb_init(&b, t, sizeof t);
	sb_u32(&b, station_count(), 1);
	sb_chr(&b, '/');
	sb_u32(&b, STATION_MAX, 1);
	text_right(s, w - 4, y + 4, t, C_GR);
	y += s->h + 8;
	if (station_count() == 0) {
		static const char *const how[] = { "NO STATION YET.", "P1 / P2 WHILE ONE", "IS HEARD MAKES IT", "QUIETER OR LOUDER" };
		for (int i = 0; i < 4; i++)
			gfx_text(s, BOX_X + 4, y + 6 + i * (s->h + 6), how[i], C_GR);
		return;
	}
	for (uint8_t i = 0; i < station_count(); i++, y += rh) {
		const station_t *st = station_at(i);
		bool sel = i == sd.cur;
		if (sel)
			gfx_fill(BOX_X, y, w - BOX_X, rh, C_AM);
		sb_init(&b, t, sizeof t);
		sb_station(&b, st);
		const font_t *cf = gfx_text_width(f, t) > 82 ? s : f;
		gfx_text(cf, BOX_X + 4, mid(y, rh, cf), t, C_WH);
		gfx_text(s, BOX_X + 92, mid(y, rh, s), menu_name[mode_nav(st->mode)], C_GR);
		sb_init(&b, t, sizeof t);
		if (st->db > 0)
			sb_chr(&b, '+');
		sb_i32(&b, st->db);
		text_right(f, w - 4, mid(y, rh, f), t, sel ? C_OR : C_WH);
	}
}

static void draw_fields(const radio_view_t *v, int y, int y1)
{
	if (sd.page == 1) {
		draw_levels(y);
		return;
	}
	if (sd.page == 2) {
		draw_stations_vol(y);
		return;
	}
	const font_t *s = ui_layout.tiny;
	bool mode = sd.nav < NAV_MODES;
	int n = rows(v), first = mode ? 1 : 0, rh = mode ? ROW_H : 27;
	char t[24];
	if (!mode) {
		sbuf_t b;
		sb_init(&b, t, sizeof t);
		sb_str(&b, sd.keys ? "KEYS " : sd.page == PAGE_IDS ? "RADIO IDS " : sd.page == PAGE_VOX ? "VOX " : "SET ");
		sb_u32(&b, sd.cur + 1u, 1);
		sb_chr(&b, '/');
		sb_u32(&b, (uint32_t)n, 1);
		gfx_text(s, BOX_X + 4, y + 4, t, C_GR);
		y += s->h + 8;
	}
	int fit = (y1 - y) / rh, top = first;
	if (sd.cur >= fit + first)
		top = sd.cur - fit + 1;
	for (int i = top; i < n && i < top + fit; i++, y += rh) {
		bool sel = i == sd.cur;
		// In a register now: the C-SKY compiler (0.14.2) kept this compare's flag across the calls below and handed
		// draw_row what a call left there, so no row was selected (tools/check_flags.py finds that in an image)
		__asm__ volatile("" : "+r"(sel));
		if (sd.keys) {
			char l[16];
			sbuf_t b;
			uint8_t role = (uint8_t)(i / 2);
			sb_init(&b, l, sizeof l);
			sb_str(&b, role < board.side_key_count ? board.side_key_names[role] :
				board.home_key_names[role - board.side_key_count]);
			sb_str(&b, (i & 1) ? " HOLD" : " SHORT");
			draw_row(y, rh, l, key_fn_text((uint8_t)i), sel, key_fixed((uint8_t)i));
			continue;
		}
		field_t f = (field_t)page_fields(v)[i];
		uint32_t tg;
		row_heard = false;
		if (sel && sd.typing) {
			str_copy(t, sizeof t - 1, sd.text);
			strcat(t, "_");
		} else if (f == F_TG && mode && heard_tg(v, &tg)) {
			sbuf_t b;	// the talk group heard, in green
			sb_init(&b, t, sizeof t);
			sb_u32(&b, tg, 1);
			row_heard = true;
		} else {
			field_text(v, f, t, sizeof t);
		}
		draw_row(y, rh, label[f], t, sel, false);
		row_heard = false;
	}
}

static void draw_hint(const radio_view_t *v, int y, int h)
{
	const font_t *f = ui_layout.tiny;
	const char *l = "OK SELECT", *r = "HOLD: SAVE";
	field_t fl = field();
	if (v->state == RS_TX) {
		// FM: SK1 under the PTT is the 1750 Hz tone (input_engine.c)
		l = v->tone_burst ? "1750 HZ" : v->ch.mode == RADIO_MODE_FM && !v->hotspot ? "SK1 1750" : "ON AIR";
		r = mode_nav(v->ch.mode) < SIDE_MODES ? "P1/P2 MIC GAIN" : "";
	} else if (ui_st.locked) {
		l = "LOCKED";
		r = "HOLD * OPENS";
	} else if (sd.typing) {
		l = "OK DONE";
		r = fl == F_NAC ? "* A-F" : fl == F_SHIFT ? "# +/-" : "BACK DELETES";
	} else if (sd.list == LIST_ZONE) {
		l = "OK SAVE HERE";
		r = "BACK";
	} else if (sd.list == LIST_AUT) {
		l = "OK CHANGES";
		r = "BACK";
	} else if (sd.list != LIST_NONE) {
		r = "BACK CANCELS";
	} else if (ui_st.scanning) {
		l = "SCANNING";
		r = "BACK STOPS";
	} else if (sd.nav == NAV_CHAN) {
		l = "OK LOADS";
		r = "BACK";
	} else if (sd.nav == NAV_ZONES) {
		l = "OK OPENS";
		r = "BACK";
	} else if (own_page()) {
		l = sd.page == 2 ? station_count() != 0 ? "OK DELETES" : "" : sd.test ? "SPEAK NOW" : "1-9 OR P1/P2";
		r = sd.test ? "OK STOPS" : "BACK";
	} else if (sd.keys) {
		l = key_fixed(sd.cur) ? "FIXED" : "P1/P2 CHANGE";
		r = "BACK";
	} else if (sd.page == PAGE_VOX && fl != F_FREQ) {
		l = fl == F_VOX ? "OK OR P1/P2" : fl == F_VOXGAIN ? "1-9 OR P1/P2" : "P1/P2";
		r = "BACK";
	} else if (sd.nav == NAV_SETUP) {
		l = fl == F_IDS || fl == F_KEYS || fl == F_MIC || fl == F_VOL || fl == F_MENU || fl == F_MORE || fl == F_VOXM ? "OK OPENS" : fl == F_HINTS || fl == F_MDC || fl == F_VOX ? "OK OR P1/P2" : "TYPE OR P1/P2";
		r = "BACK";
	} else if (fl == F_STATION) {
		l = "OK TUNES";
		r = "HOLD: MORE";
#if CONFIG_P25
	} else if (fl == F_NAC && p25_heard(v) >= 0) {
		static char take[16];
		sbuf_t b;
		sb_init(&b, take, sizeof take);
		sb_str(&b, "OK TAKES ");
		sb_hex(&b, (uint32_t)p25_heard(v), 3);
		l = take;
#endif
	} else if (radio_page(v)) {
		l = "TYPE FREQ";
		r = "HOLD: SAVE";
	} else if (station_keys(v)) {
		l = "P1/P2 VOLUME";
		r = "* QUICK";
	} else if (sd.cur == 0 && sd.nav == NAV_AUTO) {
		l = "OK AUTO MENU";
		r = "TYPE FREQ";
	} else if (sd.cur == 0) {
		l = v->vfo ? "TYPE FREQ" : "P1/P2 CHAN";
		r = "* QUICK";
	}
	int w = gfx_width();
	gfx_fill(0, y, w, h, C_WH);
	gfx_text(f, 4, mid(y, h, f), l, C_BK);
	text_right(f, w - 4, mid(y, h, f), r, C_BK);
	ui_hint_draws++;
}

static void draw_toast(int y1, int foot)
{
	if (ui_st.toast == NULL)
		return;
	const font_t *f = ui_layout.tiny;
	int w = gfx_width();
	char t[32], o[32];
	bool more;
	gfx_text_alt(ui_st.toast, 2, t, sizeof t, &more);
	ui_side_upper(t);
	gfx_text_fit(f, t, w - 8, o, sizeof o);
	gfx_fill(0, y1 - 10, w, foot + 10, C_OR);
	gfx_text(f, (w - gfx_text_width(f, o)) / 2, mid(y1 - 10, foot + 10, f), o, C_BK);
}

void __attribute__((noinline)) ui_side_draw(const radio_view_t *v)
{
	int h = gfx_height();
	int top = ui_layout.small->h + 4, foot = ui_layout.tiny->h + 2, y1 = h - foot;
	gfx_clear(C_BK);
	reserve_colors();
	if (sd.nav == NONE)
		sd.nav = radio_nav(v);
	int heard = y1 - ui_layout.tiny->h - ui_layout.medium->h - 3;	// the call sign is large (draw_heard)
#if AUDIO_FALL
	// First: the screen has 16 colors, and the waterfall needs its own
	bool fall = sd.nav < NAV_MODES && sd.list == LIST_NONE && ui_side_meter() && fall_shown(v);
	if (fall)
		draw_fall(heard - METER_H, METER_H - 3);
#endif
	ui_side_strip(v, v->state, NULL, top - 2);
	draw_menu(v, top, y1 - top);
	if (sd.nav < NAV_MODES) {
		int fh = ui_layout.large->h + ui_layout.tiny->h + 6;
		draw_freq(v, top, fh);
		if (sd.list != LIST_NONE) {
			draw_list(v, sd.list == LIST_SAVE ? "CHANNEL WAS EDITED" : sd.list == LIST_ZONE ? "SAVE IN ZONE" :
#if SIDE_AUT
				  sd.list == LIST_ASK ? aut_question() : sd.list == LIST_AUT ? "AUTO SETTINGS" :
#endif
				  label[field()], top + fh, y1);
		} else {
			int end = ui_side_meter() ? heard - METER_H : heard;
			if (radio_page(v)) {
				draw_stations(v, top + fh, end);
			} else {
				// A VFO says so in the strip: its row goes to the fields, which have the STEP there
				bool name = !v->vfo || sd.src != 0 || sd.nav == NAV_AUTO;
				if (sd.nav == NAV_AUTO)
					draw_aut_state(v, top + fh + 1, ROW_H - 1);
				else if (name)
					draw_channel_name(v, top + fh + 1, ROW_H - 1);
				draw_fields(v, top + fh + (name ? ROW_H : 0), end);
				if (end == heard && !v->vfo && v->zone_name[0] != 0) {
					// beside ZONE, up to the heard lines at most: with AUT the rows are lower
					int rh = (y1 - top - 2) / NAV_COUNT, zy = top + NAV_ZONES * rh + 2;
					if (zy + rh - 1 > heard)
						zy = heard - (rh - 1);
					draw_name(zy, rh - 1, v->zone_name, C_GR);
				}
			}
			if (end != heard) {
#if AUDIO_FALL
				if (!fall)
#endif
					draw_meter(v, end, METER_H - 3);
			}
#if SIDE_AUT
			if (sd.nav == NAV_AUTO && aut_on(v) && sd.aut_heard == MC_UNKNOWN)
				draw_aut_wait(v, heard);
			else
#endif
				draw_heard(v, heard);
		}
	} else if (sd.nav == NAV_CHAN) {
		draw_channels(v, top, y1);
	} else if (sd.nav == NAV_ZONES) {
		draw_zones(v, top, y1);
	} else {
		draw_fields(v, top, y1);
	}
	draw_hint(v, y1, foot);
	draw_toast(y1, foot);
	ui_draw_banner(&ui_st);
}

// --- quick settings: the tiles in this look ---

// The arrows walk the 3 by 3 tiles; each edge leads to the other side
void ui_side_quick_move(uint8_t *focus, int dx, int dy)
{
	int x = (*focus % 3 + 3 + dx) % 3, y = (*focus / 3 + 3 + dy) % 3;
	*focus = (uint8_t)(3 * y + x);
}

void __attribute__((noinline)) ui_side_quick_draw(const radio_view_t *v)
{
	const font_t *lf = ui_layout.tiny;
	int w = gfx_width(), h = gfx_height();
	int top = ui_layout.small->h + 4, foot = lf->h + 2, y1 = h - foot;
	char name[24], value[12], t[24];
	gfx_clear(C_BK);
	reserve_colors();
	ui_side_strip(v, v->state, NULL, top - 2);
	gfx_text(lf, 4, mid(top, 20, lf), "QUICK", C_OR);
	str_copy(t, sizeof t, v->vfo ? (v->vfo_index ? "VFO B" : "VFO A") : v->ch.name);
	ui_side_upper(t);
	text_right(lf, w - 4, mid(top, 20, lf), t, C_GR);
	top += 20;
	int tw = (w - 4) / 3, th = (y1 - 2 - top - 4) / 3;
	for (int i = 0; i < UI_QUICK_TILES; i++) {
		int x = i % 3 * (tw + 2), y = top + i / 3 * (th + 2);
		bool sel = i == ui_st.quick_focus, edit = sel && ui_st.quick_edit;
		bool ok = ui_quick_tile(i, v, &ui_st, name, sizeof name, value, sizeof value);
		ui_side_upper(value);
		gfx_fill(x, y, tw, th, edit ? C_AM : sel ? C_OR : C_PN);
		if (edit) {
			gfx_rect(x, y, tw, th, C_OR);
			gfx_rect(x + 1, y + 1, tw - 2, th - 2, C_OR);
		}
		color_t dark = sel && !edit ? C_BK : C_GR;
		char num[2] = { name[0], 0 };
		gfx_text(lf, x + 4, y + 4, num, sel && !edit ? C_BK : C_OR);
		gfx_text_fit(lf, name + 1, tw - 16, t, sizeof t);
		ui_side_upper(t);
		gfx_text(lf, x + 14, y + 4, t, dark);
		const font_t *vf = gfx_text_width(ui_layout.medium, value) <= tw - 6 ? ui_layout.medium :
			gfx_text_width(ui_layout.small, value) <= tw - 6 ? ui_layout.small : lf;
		gfx_text_fit(vf, value, tw - 4, t, sizeof t);
		gfx_text(vf, x + (tw - gfx_text_width(vf, t)) / 2, y + 4 + lf->h + (th - 4 - lf->h - vf->h) / 2, t,
			 edit ? C_OR : sel ? C_BK : ok ? C_WH : C_GR);
	}
	char split[32];
	const char *l = ui_st.quick_edit ? "ARROWS CHANGE" : "OK CHANGES", *r = ui_st.quick_edit ? "OK SETS" : "0 ALL";
	const char *typed = ui_st.entry_len > 0 ? ui_quick_split_hint(v, &ui_st, split, sizeof split) : NULL;
	if (v->state == RS_TX) {
		// FM: SK1 under the PTT is the 1750 Hz tone (input_engine.c)
		l = v->tone_burst ? "1750 HZ" : v->ch.mode == RADIO_MODE_FM && !v->hotspot ? "SK1 1750" : "ON AIR";
		r = "";
	} else if (typed != NULL) {
		ui_side_upper(split);
		l = typed;
		r = "";
	}
	gfx_fill(0, y1, w, foot, C_WH);
	gfx_text(lf, 4, mid(y1, foot, lf), l, C_BK);
	text_right(lf, w - 4, mid(y1, foot, lf), r, C_BK);
	draw_toast(y1, foot);
	ui_draw_banner(&ui_st);
}

// --- the start screen ---
// In its own colors whatever the theme: the picture is orange

#undef C_OR
#undef C_AM
#undef C_WH
#undef C_GR
#undef C_BK
#define C_OR	SIDE_ORANGE
#define C_AM	SIDE_AMBER
#define C_WH	SIDE_WHITE
#define C_GR	SIDE_GRAY
#define C_BK	RGB565(0, 0, 0)
#define SIDE_BAR	RGB565(0xFF, 0xF4, 0xF0)	// the start screen's bar, as the lists' bottom line
#define SIDE_BAR_GONE	RGB565(0x40, 0x40, 0x40)	// the time that has run out
#define SIDE_HINT_ROW	RGB565(0x24, 0x24, 0x24)
#define SIDE_VERSION_DARK	RGB565(0xC0, 0x60, 0x08)

// A mountain with a mast on its summit that sends: the color at x, y of a 220 x 140 picture, or -1 for none
static int alpine(int x, int y)
{
	static const struct { uint8_t x, y, left, right; } peak[] = {	// the slopes: pixels across for 64 down
		{ 110, 58, 62, 66 }, { 44, 92, 58, 70 }, { 178, 84, 70, 60 } };
	static const int8_t jag[8] = { 0, 4, 9, 4, 1, 6, 10, 5 };
	for (int i = 0; i < 3; i++) {
		int dy = y - peak[i].y, dx = x - peak[i].x;
		if (dy < 0 || (dx < 0 ? -dx * 64 > dy * peak[i].left : dx * 64 > dy * peak[i].right))
			continue;
		int snow = (i == 0 ? 26 : 14) + jag[(x >> 1) & 7];
		if (dy < snow)
			return dx * 3 < dy ? C_WH : C_GR;	// light from the left
		return i != 0 ? C_AM : dx * 4 < dy - 20 ? C_OR : RGB565(0xC0, 0x60, 0x08);
	}
	if (y >= 34 && y < 60 && x >= 109 && x <= 111)
		return C_WH;
	int dx = x - 110, dy = y - 34, d = dx * dx + dy * dy;
	if (d <= 12)
		return C_OR;
	if (dy * 10 < (dx < 0 ? -dx : dx) * 6 && dx != 0 && -dy * 10 < (dx < 0 ? -dx : dx) * 12)
		for (int r = 12; r <= 36; r += 12)
			if (d >= r * r && d < (r + 3) * (r + 3))
				return C_OR;
	return -1;
}

static bool splash_hints;	// the next start screen gets the hints and the bar (at power on)
static bool splash_drawn;	// ui_side_splash drew it with them (not the owner's own picture)
static char splash_version[20];	// at the right of the bar

bool ui_side_boot_hints(void)
{
	fm_load();
	splash_hints = (sd.fm[2] & SIDE_FM_NO_HINTS) == 0;
	splash_drawn = false;
	return splash_hints;
}

bool ui_side_boot_drawn(void) { return splash_drawn; }

void ui_side_boot_end(void) { splash_hints = splash_drawn = false; }

// The bar at the bottom of the start screen: its light part runs out to the left as the time does (left of total ms)
void ui_side_boot_bar(uint32_t left, uint32_t total)
{
	const font_t *f = ui_layout.small;
	static const char text[] = "ANY KEY: START";
	int w = gfx_width(), h = gfx_height(), by = h - f->h - 4;
	int x = total != 0 ? (int)((uint64_t)w * left / total) : 0;
	gfx_fill(0, by, x, h - by, SIDE_BAR);
	gfx_fill(x, by, w - x, h - by, SIDE_BAR_GONE);
	const font_t *s = ui_layout.tiny;
	int vy = by + 2 + (f->h - s->h) / 2;
	gfx_clip(0, by, x, h - by);
	gfx_text(f, 4, by + 2, text, C_BK);
	text_right(s, w - 4, vy, splash_version, SIDE_VERSION_DARK);
	gfx_clip(x, by, w - x, h - by);
	gfx_text(f, 4, by + 2, text, C_WH);
	text_right(s, w - 4, vy, splash_version, C_OR);
	gfx_clip_off();
}

void __attribute__((noinline)) ui_side_splash(const char *board_name, const char *version, const char *line1, const char *line2)
{
	const font_t *f = ui_layout.small, *s = ui_layout.tiny;
	static const uint16_t orange[4] = { C_BK, RGB565(0x55, 0x33, 0x0A), RGB565(0xAA, 0x67, 0x15), C_OR };
	static const uint16_t white[4] = { C_BK, RGB565(0x53, 0x51, 0x50), RGB565(0xA5, 0xA3, 0xA0), C_WH };
	int w = gfx_width(), h = gfx_height(), x0 = (w - 220) / 2;
	bool hints = splash_hints;
	gfx_clear(C_BK);
	for (int y = 0; y < 140; y++) {
		for (int x = 0; x < 220; x++) {
			int c = alpine(x, y);
			if (c >= 0)
				gfx_pixel(x0 + x, y, (color_t)c);
		}
	}
	gfx_fill(0, 140, w, 2, C_OR);
	int lx = (w - LOGO_W) / 2, y = hints ? 145 : 150;
	for (int j = 0; j < LOGO_H; j++) {
		for (int i = 0; i < LOGO_W; i++) {
			unsigned c = logo_bits[j * ((LOGO_W * 2 + 7) / 8) + i / 4] >> (6 - 2 * (i % 4)) & 3u;
			if (c != 0)
				gfx_pixel(lx + i, y + j, i < LOGO_SPLIT ? orange[c] : white[c]);
		}
	}
	// Who it is for, under the name in both forms
	static const char ham[] = "FOR AMATEUR RADIO";
	y += LOGO_H + 2;
	gfx_text(s, (w - gfx_text_width(s, ham)) / 2, y, ham, C_OR);
	y += s->h;
	if (hints) {
		// What to know before the first key: in place of the modes, as rows of the lists
		static const char *const hint[2][2] = { { "SK1 / SK2", "UP / DOWN" }, { "HOLD 5", "KEY LIST" } };
		int rh = f->h + 2, vx = 8 + gfx_text_width(f, hint[0][0]) + 10;	// tight: FOR AMATEUR RADIO took the room
		y += 3;
		for (int i = 0; i < 2; i++, y += rh + 1) {
			gfx_fill(4, y, w - 8, rh, SIDE_HINT_ROW);
			gfx_text(f, 8, y + 1, hint[i][0], C_OR);
			gfx_text(f, vx, y + 1, hint[i][1], C_WH);
		}
	} else {
		y += 6;
		static const char *const modes[2] = { "DMR DSTAR FM M17", "NXDN P25 YSF" };
		for (int i = 0; i < 2; i++, y += s->h)
			gfx_text(s, (w - gfx_text_width(s, modes[i])) / 2, y, modes[i], C_GR);
	}
	// The owner's lines (the CPS boot text); with the hints smaller, above the bar
	const font_t *of = hints ? s : f;
	int y1 = hints ? h - f->h - 4 : h - s->h - 2;
	const char *own[2] = { line1 != NULL ? line1 : "", line2 != NULL ? line2 : "" };
	int n = (own[0][0] != 0) + (own[1][0] != 0);
	y += (y1 - y - n * of->h) / 2;
	for (int i = 0; i < 2; i++) {
		if (own[i][0] == 0)
			continue;
		char t[32];
		gfx_text_fit(of, own[i], w - 4, t, sizeof t);
		gfx_text(of, (w - gfx_text_width(of, t)) / 2, y, t, C_WH);
		y += of->h;
	}
	if (strncmp(version, "easydv-", 7) == 0)
		version += 7;
	(void)board_name;
	char t[20];
	gfx_text_fit(s, version, 100, t, sizeof t);
	if (hints) {
		memcpy(splash_version, t, sizeof splash_version);
		ui_side_boot_bar(1, 1);
		splash_drawn = true;
		return;
	}
	gfx_text(s, 4, y1, "BY OE4JHW", C_GR);
	text_right(s, w - 4, y1, t, C_OR);
}
#endif
