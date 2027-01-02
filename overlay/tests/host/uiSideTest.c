// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 OE4JHW (EasyDV)
// The side menu Home (core/ui/ui_side.c) on the DM-32UV's display: the mode follows the menu after the pause, every
// value is typed or stepped without a codeplug, a stored channel changes only when asked, and a new channel asks
// for its zone. Ends with the layout check on every page.
#include <stdio.h>
#include <string.h>
#include "radio/mode_level.h"
#include "ui/ui_side_station.h"
#include "sim/ui_sim.h"
#include "input/keyassign.h"
#include "ui/ui_app.h"
#include "ui/ui_side.h"
#include "ui/ui_nav.h"

#define GEOM "240x320i10x5"
static int fails, runs;

static void fail(const char *name, const char *why)
{
	printf("FAIL %s: %s\n", name, why);
	fails++;
}

static const struct { const char *name, *script; } flows[] = {
	{ "with ALL TGS: the color code and slot heard", "wait:900 rx:2320001,91,g,Q0AAA_Joe rxmeta:2,3 wait:200 "
	  "expect:shows=HEARING_CC_3_TS_2 rxend wait:3000 expect:shows=HEARD_CC_3_TS_2" },
	{ "beside a station's volume: the numbers alone", "wait:900 rx:2320001,91,g,Q0AAA_Joe rxmeta:2,3 left left wait:200 "
	  "expect:shows=CC_3_TS_2 expect:shows=-6_dB" },
	{ "with TG ONLY: not shown", "wait:900 down down down down down ok wait:100 down ok wait:100 rx:2320001,91,g,Q0AAA_Joe "
	  "rxmeta:2,3 wait:200 expect:hides=CC_3_TS_2 expect:shows=HEARING" },
	{ "another frequency: not shown", "wait:900 rx:2320001,91,g,Q0AAA_Joe rxmeta:2,3 wait:200 rxend wait:3000 4 3 8 9 5 ok "
	  "wait:300 expect:hides=CC_3_TS_2" },
	{ "YSF: the data type heard, and said when it isn't the one sent", "menu- menu- menu- menu- menu- wait:1500 ysfrxdt:3 "
	  "ysfrx:Q0AAA wait:100 expect:shows=HEARING_VW expect:toast=VW_HEARD,_YOU_SEND_DN ysfrxend wait:3000 "
	  "expect:shows=HEARD_VW" },
	{ "YSF: the one sent is heard without a word", "menu- menu- menu- menu- menu- wait:1500 ysfrx:Q0AAA wait:100 "
	  "expect:shows=HEARING_DN expect:hides=YOU_SEND" },
	{ "M17 never on the air band FM was on: where the radio was", "menu+ menu+ wait:900 1 4 5 0 0 0 ok wait:1500 menu+ "
	  "wait:1500 menu- wait:1500 1 2 3 0 0 0 ok wait:1500 menu+ wait:1500 expect:shows=M17_VFO_A expect:freq=145000000" },
	{ "M17 first from the air band: a band it can send on", "menu+ menu+ wait:900 1 2 3 0 0 0 ok wait:1500 menu+ "
	  "wait:1500 expect:shows=M17_VFO_A expect:freq=136000000" },
	{ "MDC-1200: the ID heard", "wait:900 mdc:rx wait:200 expect:shows=HEARING_MDC_ID expect:shows=0644 expect:shows=-82_dBm" },
	{ "MDC-1200: the last ID after the call", "wait:900 mdc:last wait:200 expect:shows=LAST_MDC_ID expect:shows=0644" },
	{ "MDC-1200: none heard yet", "wait:900 mdc:quiet wait:200 expect:shows=SIGNAL expect:hides=MDC_ID" },
	{ "SET > RADIO IDS: the three IDs on a page of their own", "menu- menu- wait:300 expect:hides=DMR_ID down expect:shows=RADIO_IDS ok "
	  "expect:shows=RADIO_IDS_1/3 expect:shows=DMR_ID expect:shows=NXDN_ID expect:shows=P25_ID 2 3 2 ok expect:shows=232 down 7 7 ok "
	  "expect:shows=77 back expect:shows=SET_2/9 expect:hides=NXDN_ID" },
	{ "RADIO IDS: left with SK1", "menu- menu- wait:300 down ok menu+ menu+ wait:900 expect:shows=TIMESLOT menu- menu- wait:300 expect:shows=SET_1/9" },
	{ "holding 3: the frequency scan", "wait:900 long:3 wait:200 expect:screen=monitor-scan expect:shows=START_SWEEP" },
	{ "holding 3 in the held keys", "wait:900 long:5 wait:200 expect:shows=SIGNAL_FINDER long:3 wait:200 "
	  "expect:screen=monitor-scan" },
	{ "holding 3 in dual watch", "wait:900 quick 7 wait:900 long:3 expect:toast=NOT_IN_DUAL_WATCH" },
	{ "a sweep leaves the VFO's frequency alone", "4 3 8 9 5 ok wait:900 long:3 wait:200 ok wait:300 monhit:108000000 "
	  "wait:2000 back wait:900 menu+ menu+ wait:1500 menu- menu- wait:1500 expect:mode=dmr expect:freq=438950000" },
	{ "found: back from the zones", "wait:900 long:3 wait:200 ok wait:300 monhit:108000000 wait:200 down down ok wait:200 "
	  "expect:shows=Save_in_zone back wait:200 expect:shows=SAVE_RX_ONLY expect:writes=0" },
	{ "SK2 goes down, SK1 up, both ends meet", "menu- menu- expect:shows=SET_1/9 menu+ menu+ wait:600 expect:mode=dmr" },
	{ "no retune while the menu moves on", "menu+ wait:100 menu+ wait:100 expect:mode=dmr expect:vfo=0 wait:600 "
	  "expect:mode=fm expect:vfo=1" },
	{ "not before 400 ms", "menu+ menu+ wait:150 expect:mode=dmr wait:400 expect:mode=fm" },
	{ "type a frequency", "menu+ menu+ wait:600 4 3 3 5 ok expect:freq=433500000 expect:txfreq=433500000 "
	  "expect:writes=0" },
	{ "repeater output sets the shift", "menu+ menu+ wait:600 4 3 8 9 5 ok expect:freq=438950000 "
	  "expect:txfreq=431350000 expect:writes=0" },
	{ "2 m repeater", "menu+ menu+ wait:600 1 4 5 6 5 ok expect:txfreq=145050000" },
	{ "out of band is refused", "menu+ menu+ wait:600 4 3 3 5 ok 9 9 9 ok expect:freq=433500000" },
	{ "type a shift", "menu+ menu+ wait:600 4 3 8 3 ok down 7 6 0 0 ok expect:txfreq=430700000" },
	{ "5 MHz from the list, both ways", "menu+ menu+ wait:600 4 4 2 1 ok down ok down down ok wait:100 expect:txfreq=437100000 "
	  "expect:shows=-5.000 ctx wait:100 expect:txfreq=447100000 expect:shows=+5.000 expect:freq=442100000" },
	{ "5 MHz with P1 and P2", "menu+ menu+ wait:600 4 4 7 1 ok down right right expect:txfreq=442100000 left left left left "
	  "expect:txfreq=452100000" },
	{ "shift sign with #", "menu+ menu+ wait:600 4 3 3 5 ok down 6 0 0 ctx ok expect:txfreq=434100000" },
	{ "in the VFO a new mode stays on the frequency", "menu+ menu+ wait:600 4 3 3 5 ok menu+ wait:600 "
	  "expect:freq=433500000 4 3 3 4 7 5 ok expect:freq=433475000 menu- wait:600 expect:mode=fm expect:freq=433475000 "
	  "menu+ wait:600 expect:freq=433475000" },
	{ "timeslot, talkgroup and color code", "down down 2 expect:ts=2 down 2 3 2 ok expect:talk=232 down 7 ok "
	  "expect:cc=7 expect:writes=0" },
	{ "NXDN talkgroup", "menu+ menu+ menu+ menu+ wait:600 down down down down down 9 0 ok expect:airtalk=90" },
	{ "P25 NAC in hex, * for A to F", "menu- menu- menu- menu- menu- menu- wait:600 expect:mode=p25 down down down 2 9 "
	  "quick quick quick ok expect:aircode=29C" },
	{ "a channel edited is a copy", "4 3 8 9 5 ok expect:vfo=1 expect:shows=DMR_CH3* expect:writes=0" },
	{ "undo edits", "4 3 8 9 5 ok long:ok up ok wait:200 expect:vfo=0 expect:pos=3 expect:writes=0" },
	{ "nothing to save", "long:ok expect:toast=NOTHING_CHANGED expect:writes=0" },
	{ "save as new asks for the zone", "4 3 8 9 5 ok long:ok expect:shows=SAVE_AS_NEW ok "
	  "expect:shows=SAVE_IN_ZONE expect:shows=+_NEW_ZONE expect:writes=0" },
	{ "a VFO save asks for the zone at once", "wait:900 long:back wait:900 menu+ menu+ wait:600 4 3 3 5 ok long:ok expect:shows=SAVE_IN_ZONE "
	  "expect:writes=0 back expect:writes=0 expect:freq=433500000" },
	{ "holding # on DMR opens the talk target", "long:ctx wait:200 expect:shows=TALK_TO" },
	{ "holding # on FM simplex", "menu+ menu+ wait:700 4 3 3 5 ok long:ctx expect:toast=NO_SHIFT_TO_REVERSE" },
	{ "holding # on FM: the repeater's input", "menu+ menu+ wait:700 4 3 8 9 5 ok wait:100 long:ctx expect:toast=REVERSE_ON wait:100 "
	  "expect:shows=431.35000 expect:shows=TX_438.95000 expect:shows=REVERSE expect:freq=438950000 expect:txfreq=431350000 "
	  "long:ctx expect:toast=REVERSE_OFF wait:100 expect:shows=438.95000 expect:shows=TX_431.35000 expect:shows=-7.600 expect:writes=0" },
	{ "a new frequency ends the reverse", "menu+ menu+ wait:700 4 3 8 9 5 ok long:ctx wait:100 4 3 8 7 ok wait:100 "
	  "expect:shows=438.70000 expect:shows=TX_431.10000 expect:hides=431.35000" },
	{ "holding # on M17", "menu+ menu+ menu+ wait:700 long:ctx expect:toast=NOT_IN_USE" },
	{ "holding # in the list of held keys", "long:5 wait:100 expect:shows=DMR_TG_/_FM_REVERSE" },
	{ "holding # on SETUP", "menu- menu- wait:300 long:ctx expect:toast=NOT_IN_USE" },
	{ "holding # on ZONES", "menu- menu- menu- wait:700 long:ctx expect:toast=NOT_IN_USE" },
	{ "holding # on CHAN", "menu- menu- menu- menu- wait:700 long:ctx expect:toast=NOT_IN_USE" },
	{ "holding 7 walks the powers", "expect:power=1 long:7 expect:power=2 expect:toast=POWER_M long:7 long:7 expect:power=4 "
	  "long:7 expect:power=0 expect:toast=POWER_L- expect:writes=0" },
	{ "holding 8: A and B keep their own mode and frequency", "wait:900 long:back wait:900 menu+ menu+ wait:900 4 3 3 5 ok wait:900 "
	  "expect:shows=FM_VFO_A long:8 wait:200 expect:toast=VFO_B wait:900 expect:shows=VFO_B menu+ "
	  "wait:900 1 4 5 5 ok wait:900 expect:shows=M17_VFO_B expect:freq=145500000 long:8 wait:900 expect:shows=FM_VFO_A "
	  "expect:freq=433500000 long:8 wait:900 expect:shows=M17_VFO_B expect:freq=145500000 expect:writes=0" },
		{ "a mode change on a channel stays on it: its frequency, its copy (CH3*) in the new mode, nothing stored",
	  "wait:900 expect:vfo=0 expect:freq=453625000 menu+ menu+ wait:900 expect:mode=fm expect:freq=453625000 "
	  "expect:shows=FM_CH3* menu+ wait:900 expect:freq=453625000 expect:shows=CH3* menu- menu- menu- wait:900 "
	  "expect:mode=dmr expect:freq=453625000 expect:shows=CH3* expect:writes=0" },
{ "each VFO keeps its frequency", "menu+ menu+ wait:900 4 3 3 5 ok wait:900 menu+ wait:900 1 4 5 2 ok wait:900 "
	  "long:8 wait:900 4 3 1 ok wait:900 long:8 wait:900 expect:freq=145200000 menu- wait:900 expect:freq=145200000" },
	{ "holding 8 on a channel: the other one's VFO, and back to the channel", "wait:900 expect:shows=DMR_CH3_A long:8 "
	  "wait:900 expect:vfo=1 expect:shows=VFO_B long:8 wait:200 expect:toast=MEMORY_A wait:900 expect:vfo=0 expect:pos=3 "
	  "expect:shows=DMR_CH3_A expect:writes=0" },
	{ "A and B each on their own channel", "wait:900 long:8 wait:900 long:back wait:900 expect:vfo=0 expect:shows=_B right "
	  "wait:900 expect:pos=4 long:8 wait:900 expect:pos=3 expect:shows=CH3_A long:8 wait:900 expect:vfo=0 expect:pos=4 "
	  "expect:writes=0" },
	{ "holding 8 on SETUP", "wait:900 menu- menu- wait:300 long:8 wait:900 expect:vfo=1 expect:shows=VFO_B" },
	{ "holding 8 in the edited copy of a channel", "wait:900 4 3 8 9 5 ok wait:900 long:8 wait:900 expect:shows=VFO_B long:8 "
	  "wait:900 expect:vfo=1 expect:freq=438950000 long:back wait:900 expect:pos=3 expect:writes=0" },
	// dual watch takes A and B as they are, and gives them back
	{ "dual watch: A's channel and B's VFO", "wait:900 quick 7 wait:900 expect:toast=Dual_watch_on expect:shows=DMR_DUAL expect:shows=CH3 "
	  "expect:shows=VFO_B expect:shows=LAST_HEARD back back wait:900 expect:vfo=0 expect:pos=3 expect:shows=CH3_A" },
	{ "dual watch: both VFOs with their frequencies, B selected", "menu+ menu+ wait:900 4 3 3 5 ok wait:900 long:8 wait:900 "
	  "menu+ menu+ wait:900 1 4 5 5 ok wait:900 quick 7 wait:900 expect:shows=433.50000 expect:shows=145.50000 back back "
	  "wait:900 expect:shows=VFO_B expect:freq=145500000 long:8 wait:900 expect:freq=433500000 expect:shows=VFO_A" },
	{ "dual watch: holding Back, both ways", "wait:900 quick 7 wait:900 expect:shows=CH3 long:back wait:200 "
	  "expect:toast=A:_VFO expect:shows=VFO_A wait:900 long:back wait:200 expect:toast=A:_MEMORY expect:shows=CH3 "
	  "expect:writes=0" },
	{ "dual watch: holding Back on B, kept afterwards", "wait:900 quick 7 wait:900 long:8 wait:900 long:back wait:900 back back "
	  "wait:900 expect:vfo=0 expect:shows=_B long:8 wait:900 expect:shows=CH3_A" },
	{ "dual watch: SK2 is B, SK1 is A", "wait:900 quick 7 wait:900 menu- expect:shows=DMR_DUAL menu+ wait:200 "
	  "expect:toast=Talking_on_B menu- wait:200 expect:toast=Talking_on_A" },
	{ "dual watch: holding 7 and 0", "wait:900 quick 7 wait:900 long:7 expect:toast=POWER_M long:0 wait:200 expect:shows=RECENT" },
	{ "dual watch: QUICK in the same look", "wait:900 quick 7 wait:900 quick down down expect:shows=QUICK expect:shows=TALK_TO" },
	{ "TOOLS: no Roaming or RX past bands (they are settings), in alphabetical order", "wait:900 long:9 wait:200 "
	  "expect:screen=tools expect:hides=ROAMING expect:hides=RX_PAST_BANDS expect:shows=APRS" },
	{ "ALL SETTINGS in alphabetical order, no Privacy; Roaming last in Talk & listen", "quick 0 wait:200 "
	  "expect:hides=PRIVACY 1 wait:200 expect:shows=ABOUT back wait:200 0 wait:200 expect:shows=TALK_&_LISTEN up "
	  "expect:shows=ROAMING ok wait:200 expect:screen=roaming" },
	{ "FM: VOX > opens VOX, its delay and its gain; Back goes to it", "menu+ menu+ wait:900 down down down down down down "
	  "down expect:shows=OFF_> ok wait:200 expect:shows=VOX_GAIN expect:shows=VOX_DELAY ok wait:200 expect:shows=ON "
	  "down right expect:shows=1600_MS down 8 expect:shows=8 back wait:200 expect:shows=ON_> expect:hides=VOX_GAIN" },
	{ "holding 5: 9 is TOOLS", "wait:900 long:5 wait:200 expect:shows=TOOLS" },
		{ "TOOLS > BANDSCOPE: the sweep, the cursor, OK goes there in the VFO", "wait:900 long:9 down down ok wait:300 "
	  "expect:screen=bandscope wait:2500 down down ok wait:600 expect:screen=home expect:vfo=1 expect:freq=453675000 "
	  "expect:mode=dmr" },
	{ "MESSENGER: a DMR message on Home sounds NM and says who wrote it; OK reads it, a reply goes to its ID",
	  "wait:900 msg:2320002,QRV_tonight? wait:300 expect:beep=2 expect:screen=new_message expect:shows=Q0ABC "
	  "expect:shows=QRV_tonight? ok wait:200 expect:screen=chat expect:shows=Q0ABC_MAX expect:shows=DMR "
	  "4 4 wait:1100 4 4 4 wait:1100 expect:shows=Hi ok wait:200 expect:sent=1 expect:text=Hi expect:txid=2320002 "
	  "msgsent:ok wait:200 back wait:200 expect:screen=messenger expect:shows=YOU:_Hi back" },
	{ "MESSENGER: not delivered says so; Back deletes what is typed, then leaves",
	  "wait:900 msg:2320001,Hello wait:300 ok wait:200 2 2 2 wait:1100 ok wait:200 msgsent:fail wait:100 "
	  "expect:toast=NOT_DELIVERED 6 wait:1100 back wait:100 expect:screen=chat back wait:200 expect:screen=messenger" },
	{ "MESSENGER: an APRS message: the chat goes by APRS to the call sign heard; # the quick texts",
	  "wait:900 aprsmsg:Q0XYZ-7,Arrived_at_the_hut wait:300 expect:screen=new_message expect:shows=APRS ok wait:200 "
	  "expect:shows=Q0XYZ-7_LISA expect:shows=APRS ctx wait:200 expect:screen=quick_texts expect:shows=Where_are_you? "
	  "2 wait:200 expect:screen=chat expect:shows=73 ok wait:200 expect:aprs_to=Q0XYZ-7 expect:text=73 aprsack:ok "
	  "wait:300 expect:hides=73_..." },
	{ "MESSENGER: * changes DMR / APRS; the same station by both is one chat",
	  "wait:900 msg:2320002,By_DMR wait:300 back wait:200 aprsmsg:Q0ABC-7,By_APRS wait:300 ok wait:200 "
	  "expect:shows=By_DMR expect:shows=By_APRS expect:shows=APRS quick wait:200 expect:toast=SENDS_BY_DMR "
	  "6 wait:1100 ok wait:200 expect:txid=2320002 expect:text=M back wait:200 expect:hides=Q0ABC-7 "
	  "expect:shows=Q0ABC" },
	{ "MESSENGER > *: a call sign in the ID database by DMR, one not there by APRS",
	  "wait:900 long:9 6 wait:300 expect:screen=messenger expect:shows=NO_MESSAGES_YET quick wait:200 "
	  "expect:screen=chat_to 7 7 wait:1100 long:0 wait:100 2 wait:1100 2 2 wait:1100 2 2 2 wait:1100 ok wait:200 "
	  "expect:screen=chat expect:shows=Q0ABC_MAX 1 1 1 1 wait:1100 ok wait:200 expect:txid=2320002 "
	  "back wait:200 expect:screen=messenger quick wait:200 7 7 wait:1100 long:0 wait:100 9 9 wait:1100 ok wait:200 "
	  "expect:toast=NOT_IN_THE_ID expect:screen=chat_to quick wait:100 expect:shows=A_CALL_SIGN,_WITH_ITS ok wait:200 "
	  "expect:screen=chat expect:shows=APRS ctx 1 ok wait:200 expect:aprs_to=Q0X" },
	{ "MESSENGER: # twice deletes a chat", "wait:900 msg:2320001,One wait:300 back wait:200 msg:2320003,Two wait:300 "
	  "back wait:200 long:9 6 wait:300 expect:shows=Q0XYZ expect:shows=Q0AAA ctx wait:100 expect:shows=AGAIN_DELETES "
	  "ctx wait:200 expect:hides=Q0XYZ expect:shows=Q0AAA" },
	{ "MESSENGER: a message in a menu is a toast, the list counts it", "wait:900 long:9 wait:200 msg:2320003,Hi wait:300 "
	  "expect:screen=tools expect:toast=MESSAGE:_Q0XYZ expect:shows=1_NEW 6 wait:300 expect:shows=1_NEW" },
	{ "TOOLS > SSTV: waiting, a picture comes in row by row, then stays", "wait:900 long:9 up ok wait:300 expect:screen=sstv "
	  "expect:shows=WAITING_FOR_A expect:shows=SCOTTIE sstvrx:2,50 wait:200 expect:shows=MARTIN_M1 expect:shows=LINE "
	  "expect:shows=VIS_44 expect:hides=WAITING_FOR_A sstvrx:2,100 wait:300 expect:shows=DONE expect:shows=OK_CLEAR ok wait:200 "
	  "expect:shows=WAITING_FOR_A expect:shows=LAST" },
	{ "SSTV: * the mode, # sending: the test card, * its mode", "wait:900 long:9 up ok wait:300 quick wait:100 "
	  "expect:shows=ROBOT_36 expect:hides=SCOTTIE ctx wait:300 expect:screen=sstv_send expect:shows=SEND:_ROBOT_36 "
	  "expect:shows=TEST_CARD quick wait:100 expect:shows=SEND:_MARTIN_M1 expect:shows=1:55 back wait:300 expect:screen=sstv" },
	{ "TOOLS > APRS RADAR: the station heard, * the range, OK its details", "wait:900 long:9 down ok wait:300 "
	  "expect:screen=aprs_radar expect:shows=RANGE_25_KM expect:shows=Q4WABC expect:shows=14.4_KM_NE quick wait:200 "
	  "expect:shows=RANGE_50_KM ok wait:300 expect:screen=aprs_radar_station expect:shows=DISTANCE expect:shows=VIA "
	  "expect:shows=DIRECT ok wait:200 expect:screen=aprs_radar" },
	{ "APRS RADAR: # a chat with the station by APRS", "wait:900 long:9 down ok wait:300 ok wait:300 ctx wait:300 "
	  "expect:screen=chat expect:shows=Q4WABC expect:shows=APRS" },
	{ "APRS RADAR: out of range it counts, not shows (the range kept: 50, 100, 2, 5 km)", "wait:900 long:9 down ok wait:300 quick quick quick wait:200 "
	  "expect:shows=RANGE_5_KM expect:shows=0_OF_1 expect:shows=NONE_IN_RANGE" },
	{ "BANDSCOPE: Back leaves the radio as it was", "wait:900 long:9 down down ok wait:1500 back wait:300 expect:screen=tools "
	  "expect:vfo=0 expect:freq=453625000 back" },
	{ "BANDSCOPE: 3 wider, 1 narrower, around the cursor's frequency (on the new step)", "wait:900 long:9 down down ok wait:300 3 wait:200 "
	  "expect:shows=3.200_MHZ 1 1 wait:200 expect:shows=0.800_MHZ ok wait:600 expect:freq=453650000 " },
	{ "TOOLS: Signal Finder after Scan, and the footer says what each does", "wait:900 long:9 up up expect:shows=SIGNAL_FINDER expect:shows=LISTS_SIGNALS_+_MODE up expect:shows=STOPS_ON_A_SIGNAL ok wait:200 expect:screen=scan back back " },
{ "holding 9: the tools, in alphabetical order (Satellite before Scan): nothing is there yet", "wait:900 long:9 up up up up ok wait:200 expect:screen=satellite-passes expect:shows=NO_ORBITS_STORED back expect:screen=tools back "
	  "expect:screen=home expect:mode=dmr expect:writes=0" },
	{ "satellites: the place and the time are asked for", "sats:3 wait:900 long:9 up up up up ok wait:200 expect:shows=NO_GPS,_NO_POSITION ok "
	  "expect:screen=satellite-position 5 6 6 wait:1200 6 7 2 wait:1100 2 2 2 back 2 2 ok expect:shows=JN67AB back wait:100 expect:shows=NO_GPS,_NO_TIME "
	  "down ok expect:screen=satellite-utc down 1 2 0 0 ok expect:toast=THE_DATE_FIRST up 2 0 1 2 2 6 ok expect:shows=20.12.2026 "
	  "expect:shows=HH:MM:SS 0 9 3 0 1 5 ok expect:shows=09:30:15 right expect:shows=09:30:16 back wait:1000 wait:1000 wait:1000 "
	  "expect:shows=ISS_(ZARYA) expect:shows=NOW expect:shows=0:47" },
	{ "a place in decimal degrees, and its other forms", "wait:900 long:9 up up up up ok ok down 4 7 1 2 3 4 ok expect:shows=47.1234_N down "
	  "0 1 3 5 6 7 8 ok expect:shows=13.5678_E expect:shows=47_07_24_N expect:shows=13_34_04_E expect:shows=JN67SC ctx "
	  "expect:shows=13.5678_W expect:shows=IN37FC down down down 5 6 0 ok expect:shows=560_M" },
	{ "a place in degrees, minutes and seconds", "wait:900 long:9 up up up up ok ok down down down 3 3 5 2 1 0 ctx ok expect:shows=33_52_10_S "
	  "expect:shows=33.8694_S down 1 5 1 1 2 3 0 ok expect:shows=151.2083_E expect:shows=QF56OD" },
	{ "a place that isn't one", "wait:900 long:9 up up up up ok ok 9 9 6 7 ok expect:toast=LOCATOR_LIKE_JN67_OR_JN67AB down 9 1 ok "
	  "expect:toast=NOT_A_VALID_VALUE down down 4 7 6 1 ok expect:toast=NOT_A_VALID_VALUE expect:shows=--" },
	{ "a time that isn't one", "wait:900 long:9 up up up up ok down ok 3 0 0 2 2 6 ok expect:toast=NO_SUCH_DATE down 2 5 0 0 ok expect:toast=NO_SUCH_TIME" },
	{ "a satellite is FM whatever the mode, and all comes back", "sats:3 satgps satpass wait:900 long:9 up up up up ok wait:1000 expect:shows=GPS_JN67SC ok "
	  "expect:screen=satellite expect:mode=fm expect:shows=437.80723 expect:shows=145.988 expect:shows=67.0 expect:shows=SETS_5:47 "
	  "expect:shows=NW_326 expect:shows=41 expect:shows=TURN_RIGHT expect:shows=RAISE expect:shows=SE_113 back expect:screen=satellite-passes expect:mode=dmr back wait:3000 expect:pos=3 expect:shows=DMR_CH3_A expect:writes=0" },
	{ "a satellite before it rises, and past its highest point", "sats:3 satgps wait:900 long:9 up up up up ok wait:1000 ok wait:200 expect:shows=START_HERE "
	  "expect:shows=0\x83_LEVEL expect:shows=HORIZON satpass:2 wait:1200 expect:shows=TURN_LEFT expect:shows=LOWER" },
	{ "a satellite leaves FM's own frequency alone", "sats:3 satgps menu+ menu+ wait:900 4 3 3 5 ok wait:900 long:9 up up up up ok wait:1000 down ok wait:3000 "
	  "expect:freq=436802230 expect:shows=RISES_1:23:45 long:ok expect:toast=SENDING_THE_74.4_TONE back back wait:3000 expect:freq=433500000 "
	  "menu+ wait:1500 menu- wait:1500 expect:freq=433500000" },
	{ "a satellite leaves M17 alone, by holding Back too", "sats:3 satgps wait:900 long:back wait:900 menu+ menu+ menu+ wait:900 4 3 3 4 7 5 ok wait:900 long:9 up up up up ok wait:1000 ok "
	  "expect:mode=fm wait:200 long:back wait:3000 expect:screen=home expect:shows=M17_VFO_A expect:freq=433475000" },
	{ "satellites from the broadcast radio and in dual watch", "bcast sats:3 satgps wait:900 long:2 wait:900 long:9 up up up up ok wait:1000 "
	  "expect:screen=satellite-passes back wait:1500 expect:shows=DMR_CH3 quick 7 wait:900 long:9 expect:toast=NOT_IN_DUAL_WATCH" },
	{ "holding 2: the broadcast radio and back", "bcast wait:900 long:2 wait:200 expect:toast=FM_RADIO_ON wait:900 "
	  "expect:shows=FM_RADIO expect:shows=RECEIVE_ONLY expect:freq=88100000 long:2 wait:900 expect:vfo=0 expect:pos=3 "
	  "expect:shows=DMR_CH3 expect:writes=0" },
	{ "the broadcast radio leaves FM's frequency alone", "bcast menu+ menu+ wait:900 4 3 3 5 ok wait:900 long:2 wait:900 right "
	  "wait:900 long:2 wait:900 expect:freq=433500000 expect:mode=fm menu+ wait:900 menu- wait:900 expect:freq=433500000" },
	{ "holding Back or 8 ends the broadcast radio", "bcast wait:900 long:2 wait:900 long:back wait:900 expect:vfo=0 expect:pos=3 "
	  "long:2 wait:900 long:8 wait:900 expect:vfo=0 expect:pos=3" },
	{ "a mode picked ends the broadcast radio", "bcast wait:900 long:2 wait:900 menu+ wait:1500 expect:shows=M17_VFO_A "
	  "expect:freq=453625000" },
	{ "holding 2 in dual watch, which goes on after", "bcast wait:900 quick 7 wait:900 long:2 wait:900 expect:shows=FM_RADIO "
	  "long:2 wait:1800 expect:shows=DMR_DUAL expect:shows=CH3 expect:writes=0" },
	{ "holding 2 on SETUP", "bcast wait:900 menu- menu- wait:300 long:2 wait:900 expect:shows=FM_RADIO expect:shows=RECEIVE_ONLY long:2 "
	  "wait:900 expect:shows=DMR_CH3 expect:shows=TIMESLOT" },
	{ "holding 2 while a value is typed", "bcast wait:900 4 3 long:2 wait:900 expect:vfo=0 expect:freq=453625000" },
	{ "holding 5 lists the held keys, Back closes it", "wait:900 long:5 wait:200 expect:screen=held-keys expect:screen=held-keys "
	  "expect:shows=FM_RADIO expect:shows=NEXT_POWER expect:shows=VFO_/_MEMORY expect:shows=SK1 expect:shows=P2 back "
	  "expect:screen=home expect:shows=DMR_CH3 long:5 long:5 expect:screen=home expect:writes=0" },
	{ "a key held in that list does what it says", "wait:900 long:5 long:7 expect:screen=home expect:power=2 long:5 long:8 "
	  "wait:900 expect:shows=VFO_B" },
	{ "holding 5 in dual watch", "wait:900 quick 7 wait:900 long:5 expect:screen=held-keys back expect:shows=VFO_B" },
	{ "holding 5 while a value is typed", "4 3 long:5 expect:screen=home" },
	{ "holding Up only scrolls", "bcast wait:900 long:up wait:900 expect:vfo=0 expect:freq=453625000" },
	{ "broadcast: 0.1 MHz steps, and 9 9 9 is 99.9", "bcast wait:900 long:2 wait:900 right expect:freq=88200000 left left "
	  "expect:freq=88000000 9 9 9 ok expect:freq=99900000 1 0 3 8 ok expect:freq=103800000 expect:vfo=1" },
	{ "stations: saved by frequency, with the name sent", "bcast wait:900 long:2 wait:900 expect:shows=HOLD_MENU_SAVES 9 9 9 ok "
	  "long:ok expect:toast=SAVED:_STATION_1 8 8 6 ok rds:Kronehit expect:shows=Kronehit long:ok expect:toast=SAVED:_STATION_1 "
	  "expect:shows=88.60 expect:shows=KRONEHIT expect:shows=99.90 long:ok expect:toast=ALREADY_STATION_1 expect:writes=0" },
	{ "stations: OK tunes, P1 and P2 go on, letters name", "bcast wait:900 long:2 wait:900 9 9 9 ok long:ok 8 8 6 ok long:ok 1 0 3 8 "
	  "ok long:ok down ok expect:freq=88600000 right expect:freq=99900000 right right expect:freq=88600000 "
	  "6 6 6 wait:1200 3 3 wait:1200 3 ok expect:shows=OED expect:freq=88600000" },
	{ "stations: deleted", "bcast wait:900 long:2 wait:900 9 9 9 ok long:ok 8 8 6 ok long:ok down long:ok expect:shows=DELETE down ok "
	  "expect:toast=STATION_DELETED expect:shows=99.90 long:ok down ok expect:shows=HOLD_MENU_SAVES expect:freq=88600000" },
	{ "stations are there after power on", "bcast wait:900 long:2 wait:900 9 9 9 ok rds:OE3 long:ok sidereload expect:shows=99.90 "
	  "expect:shows=OE3" },
	{ "holding 6: the meter on and off, also after power on", "wait:900 long:6 expect:toast=S_METER_ON level:-93 expect:shows=S9 "
	  "level:-73 expect:shows=S9+20 expect:shows=-73 level:-100 expect:shows=S7 expect:shows=TIMESLOT sidereload "
	  "expect:shows=S7 long:6 expect:toast=S_METER_OFF expect:writes=0" },
	{ "the start screen has the hints and the bar", "splash:boot expect:shows=SK1_/_SK2 expect:shows=KEY_LIST "
	  "expect:shows=ANY_KEY:_START expect:hides=BY_OE4JHW" },
	{ "Settings > Display > Start hints off: the short start screen, also after power on, the meter stays",
	  "wait:900 long:6 quick 0 3 wait:200 down down down expect:shows=START_HINTS ok wait:200 back back wait:300 "
	  "sidereload splash:boot expect:hides=KEY_LIST expect:shows=BY_OE4JHW expect:shows=NXDN_P25_YSF" },
	{ "Start hints on again", "quick 0 3 wait:200 down down down ok wait:200 ok wait:200 back back wait:300 "
	  "sidereload splash:boot expect:shows=KEY_LIST" },
	{ "SET > VOX >: on and off with OK and P1/P2, its delay and gain; Back goes to it", "menu- menu- wait:300 down down wait:200 "
	  "down down wait:200 expect:shows=VOX ok wait:200 expect:shows=VOX_1/3 expect:shows=VOX_DELAY expect:shows=VOX_GAIN ok "
	  "wait:200 right wait:200 down left down 3 wait:200 "
	  "back wait:200 expect:shows=SET_5/9" },
	{ "SET has no KEYS and no START HINTS: they are in Settings", "menu- menu- wait:300 expect:hides=KEYS expect:hides=START_HINTS "
	  "expect:shows=LIGHT" },
	{ "the meter: noise is S0, a signal over it stands", "wait:900 long:6 noise:-104 wait:6000 expect:shows=S0 expect:shows=-104 "
	  "noise:-101 expect:shows=S0 level:-91 expect:shows=S9 level:-70 expect:shows=S9+23 noise:-104 expect:shows=S0" },
	{ "the meter: a signal there from the start is no noise", "wait:900 long:6 level:-100 wait:3000 expect:shows=S7" },
	{ "the meter: a strong carrier no mode receives", "wait:900 long:6 noise:-120 wait:8000 noise:-80 wait:60000 expect:shows=S9+13" },
	{ "holding 6 on FM: the meter, the waterfall, off", "menu+ menu+ wait:900 4 3 3 5 ok long:6 expect:toast=S_METER_ON noise:-120 expect:shows=S0 "
	  "long:6 expect:toast=WATERFALL_ON wait:200 expect:shows=AUDIO:_NO_SIGNAL level:-70 wait:3000 expect:shows=2.8_KHZ noise:-120 "
	  "wait:500 expect:shows=2.8_KHZ long:6 expect:toast=WATERFALL_OFF wait:200 expect:hides=2.8_KHZ expect:writes=0" },
	{ "the waterfall is FM's: the needle elsewhere", "menu+ menu+ wait:900 long:6 long:6 wait:200 expect:shows=AUDIO:_NO_SIGNAL "
	  "menu- menu- wait:1500 expect:mode=dmr expect:shows=S0 expect:hides=AUDIO:_NO_SIGNAL menu+ menu+ wait:1500 "
	  "expect:shows=AUDIO:_NO_SIGNAL sidereload wait:500 expect:shows=AUDIO:_NO_SIGNAL" },
	{ "the meter on an empty broadcast frequency", "bcast wait:900 long:2 wait:900 long:6 noise:-72 expect:shows=S0 level:-45 "
	  "expect:shows=S9+48" },
	{ "the fields scroll above the meter", "wait:900 long:6 down down down down down expect:shows=LISTEN" },
	{ "holding 6 on SETUP", "wait:900 menu- menu- wait:300 long:6 expect:shows=TIMESLOT" },
	{ "holding 2 with no broadcast receiver", "long:2 expect:toast=NO_FM_RADIO" },
	{ "no switch while a value is typed", "4 3 long:8 long:7 wait:200 expect:vfo=0 expect:power=1" },
	{ "QUICK 1 walks all five powers", "quick expect:power=1 1 expect:power=2 1 expect:power=3 expect:toast=Power_M+ 1 "
	  "expect:power=4 expect:toast=Power_H 1 expect:power=0 expect:toast=Power_L- 1 expect:power=1 expect:writes=0" },
	{ "QUICK 0 opens the settings", "quick 0 wait:200 expect:shows=SETTINGS expect:shows=TALK_&_LISTEN" },
	{ "holding Back: the VFO and back to the channel", "long:back wait:400 expect:toast=VFO expect:vfo=1 expect:mode=dmr "
	  "wait:900 long:back wait:400 expect:toast=MEMORY expect:vfo=0 expect:pos=3 expect:writes=0" },
	{ "holding Back brings the mode's own frequency", "4 3 8 9 5 ok long:back wait:900 long:back wait:900 expect:vfo=0 "
	  "expect:freq=453625000 long:back wait:900 expect:vfo=1 expect:freq=438950000 expect:writes=0" },
	{ "holding Back on an edited channel keeps the edit", "4 3 8 9 5 ok long:back wait:900 expect:toast=VFO "
	  "expect:vfo=1 expect:freq=438950000" },
	{ "holding Back from another mode's copy of a channel: the VFO, then the channel", "wait:900 menu+ menu+ wait:900 "
	  "expect:mode=fm expect:shows=FM_CH3* long:back wait:900 expect:shows=FM_VFO_A expect:freq=453625000 long:back wait:900 expect:vfo=0 expect:pos=3 expect:mode=dmr expect:shows=TIMESLOT expect:writes=0" },
	{ "holding Back in a mode with no channels: back to the zone", "wait:900 long:back wait:900 menu+ wait:900 expect:vfo=1 long:back wait:900 "
	  "expect:toast=MEMORY_A expect:vfo=0 expect:pos=3 expect:mode=dmr" },
	{ "stepping goes through the zone, whatever the modes", "wait:900 expect:pos=3 expect:mode=dmr right wait:100 expect:pos=4 "
	  "expect:mode=fm expect:shows=TX_TONE expect:shows=COUNTY_FIRE right wait:100 expect:pos=5 expect:mode=dmr "
	  "expect:shows=TIMESLOT left left left wait:100 expect:pos=2 expect:zone=0 expect:writes=0" },
	{ "the channel's and the zone's name", "wait:900 expect:shows=COUNTY_DMR expect:shows=LOCAL_REPEATERS long:back wait:4000 "
	  "expect:shows=VFO_A 4 3 8 9 5 ok wait:100 expect:shows=VFO_A" },
	{ "CHAN lists the zone's channels", "wait:900 menu- menu- menu- menu- wait:200 expect:shows=LOCAL_REPEATERS expect:shows=3_COUNTY_DMR "
	  "expect:shows=4_COUNTY_FIRE down ok wait:900 expect:pos=4 expect:mode=fm expect:shows=CH4 expect:shows=TX_TONE expect:writes=0" },
	{ "CHAN from another mode's VFO", "menu+ menu+ wait:900 menu+ menu+ menu+ menu+ menu+ wait:900 expect:shows=1_BASE_REPEATER "
	  "1 ok wait:900 expect:pos=1 expect:mode=fm expect:vfo=0" },
	{ "a zone opens on its last channel, else its first", "wait:900 menu- menu- menu- wait:200 down down ok wait:900 expect:zone=2 expect:pos=1 "
	  "expect:mode=dmr" },
	{ "dual watch: stepping goes through the zone", "wait:900 quick 7 wait:900 up wait:900 expect:shows=CH4 down wait:300 "
	  "expect:shows=CH3 long:8 wait:500 long:back wait:500 expect:shows=CH1 expect:shows=BASE_REPEATER up wait:300 "
	  "expect:shows=CH2 expect:writes=0" },
	{ "holding Back on SETUP", "menu- menu- wait:300 long:back wait:900 expect:vfo=1 expect:shows=TIMESLOT" },
	{ "holding Back in a menu only closes it", "quick 0 wait:200 long:back wait:900 expect:vfo=0 expect:shows=TIMESLOT" },
	// A theme or a highlight color stored by another firmware doesn't bring the base's look back
	{ "stored light theme: talk target", "theme:light long:ctx wait:200 expect:shows=TALK_TO" },
	{ "stored light theme: main menu", "theme:light menu- menu- wait:300 up up ok wait:200 expect:shows=CONTACTS" },
	{ "stored light theme: settings", "theme:light menu- menu- wait:300 up ok wait:200 expect:shows=SETTINGS" },
	{ "stored night theme: settings", "theme:night quick 0 wait:200 expect:shows=SETTINGS" },
	{ "stored highlight color: settings", "color:teal quick 0 wait:200 expect:shows=SETTINGS" },
	{ "stored highlight color: main menu", "color:pink menu- menu- wait:300 up up ok wait:200 expect:shows=CONTACTS" },
	{ "holding 0 opens Recent", "call:2320001,232,g long:0 wait:200 expect:screen=recent expect:shows=2320001" },
	{ "no Recent while a value is typed", "4 3 long:0 wait:200 expect:screen=home" },
	{ "a call sign for a heard ID", "call:2320001,232,g long:0 ok expect:shows=ID_2320001 expect:shows=ADD ok "
	  "6 wait:1200 3 wait:1200 ok wait:200 expect:toast=CALL_SAVED expect:screen=recent expect:shows=MD "
	  "back wait:4000 expect:screen=home expect:shows=MD expect:hides=MD_232" },
	{ "another call sign for a contact", "call:9991234,91,g long:0 ok ok back back back back back back back back back "
	  "6 wait:1200 ok wait:200 expect:toast=CALL_SAVED expect:shows=M" },
	{ "delete one entry", "call:2320001,232,g call:2320123,91,g long:0 down ok down down ok wait:200 "
	  "expect:shows=2320123 expect:hides=2320001" },
	{ "delete all keeps the other modes", "call:2320001,232,g menu- menu- menu- menu- menu- wait:900 ysfrx:OE4JHW wait:300 "
	  "ysfrxend long:0 wait:200 expect:shows=OE4JHW ok expect:hides=ADD down ok wait:200 expect:hides=OE4JHW back "
	  "menu+ menu+ menu+ menu+ menu+ wait:900 long:0 wait:200 expect:shows=2320001 expect:mode=dmr" },
	{ "a call heard: the call sign large, its name beside it, the talk group green in its row", "wait:900 "
	  "rx:2627004,3100,g,OE4JHW_Johann expect:shows=OE4JHW expect:shows=JOHANN expect:shows=3100 rxend" },
	{ "YSF, M17, D-STAR: the name the radio core found for the call sign", "wait:900 long:back wait:900 menu+ menu+ menu+ "
	  "wait:900 callname:OE4JHW_Johann m17rx:OE4JHW,ALL,0 expect:shows=OE4JHW expect:shows=JOHANN m17rxend "
	  "callname:Q0XX_Other m17rx:OE4JHW,ALL,0 expect:shows=OE4JHW expect:hides=OTHER expect:hides=JOHANN m17rxend" },
	{ "P25 keeps the last station", "menu- menu- menu- menu- menu- menu- wait:900 p25rx:2320001,10 wait:300 p25rxend "
	  "wait:300 expect:shows=2320001 expect:hides=2320001_10" },
	{ "P25 with NAC ANY: the NAC heard is shown, OK on NAC takes it", "menu- menu- menu- menu- menu- menu- wait:900 right down "
	  "down down quick quick quick quick quick quick 7 quick quick quick quick quick ok wait:300 expect:shows=ANY "
	  "p25rx:2320001,10 wait:300 expect:shows=HEARING_NAC_2A7 p25rxend wait:300 expect:shows=OK_TAKES_2A7 ok wait:200 "
	  "expect:shows=NAC_2A7_SET expect:hides=ANY expect:hides=OK_TAKES" },
	{ "P25 with a NAC of its own: no NAC heard is shown", "menu- menu- menu- menu- menu- menu- wait:900 p25rx:2320001,10 "
	  "wait:300 expect:hides=HEARING_NAC p25rxend" },
	{ "three themes to choose from, no languages", "quick 0 3 wait:200 expect:shows=ORANGE expect:hides=LANGUAGE down down "
	  "ok wait:200 expect:shows=CUSTOM ok wait:200 expect:shows=WHITE/BLACK ok wait:200 expect:shows=ORANGE" },
	{ "battery charge in percent", "battery:57 expect:shows=57%" },
	{ "CUSTOM: the colors from the codeplug editor", "themekv:011000FFFF042196B5FF07080200F8E007 quick 0 3 wait:200 down down ok wait:200 expect:shows=CUSTOM "
	  "back back wait:300 expect:accent=07FF expect:bg=0010" },
	{ "CUSTOM without colors of its own: white on black", "quick 0 3 wait:200 down down ok wait:200 expect:shows=CUSTOM back back "
	  "wait:300 expect:accent=FFFF expect:bg=0000" },
	{ "battery charge in percent in a menu", "battery:100 quick 0 wait:200 expect:shows=100%" },
	{ "QUICK: all four arrows walk the tiles", "quick right down expect:shows=DMON ok expect:toast=Digital" },
	{ "QUICK: up from the top row is the bottom row", "quick up right ok expect:screen=picker" },
	{ "QUICK: OK opens a value, right and up are more", "quick right right ok right up ok expect:cc=3 expect:writes=0" },
	{ "QUICK: left and down are less", "quick left ok right right left down ok expect:cc=1" },
	{ "QUICK: * and Back close it", "quick expect:screen=quick quick expect:screen=home quick back expect:screen=home" },
	{ "QUICK: the side keys go on in the menu", "quick menu+ expect:screen=home wait:600 expect:mode=dstar" },
	{ "the air band is AM: its name, its fields, nothing to send", "am wait:900 long:back wait:900 menu+ menu+ wait:900 expect:shows=TX_TONE 1 1 8 7 ok wait:900 "
	  "expect:shows=AM_VFO expect:shows=RECEIVE_ONLY expect:shows=STEP expect:shows=SQUELCH expect:hides=SHIFT expect:hides=TX_TONE "
	  "expect:hides=WIDTH down wait:100 expect:shows=25_KHZ right wait:100 expect:shows=8.33_KHZ right wait:100 expect:shows=25_KHZ down down wait:100 "
	  "up up up 4 3 9 0 ok wait:900 expect:shows=FM_VFO expect:shows=TX_TONE expect:shows=TX_431 expect:writes=0" },
	{ "holding 2 twice: the air band, again: the broadcast radio, Back ends it", "am bcast wait:900 long:2 wait:900 right long:2 "
	  "expect:toast=AIR_BAND_ON wait:900 expect:shows=AIR_BAND expect:freq=118000000 long:2 expect:toast=FM_RADIO_ON wait:900 "
	  "expect:shows=FM_RADIO expect:freq=88200000 long:2 wait:900 back expect:toast=AIR_BAND_OFF wait:3000 expect:vfo=0 "
	  "expect:pos=3 expect:shows=DMR_CH3 expect:hides=AIR expect:writes=0" },
	{ "Back ends the broadcast radio", "bcast wait:900 long:2 wait:900 9 9 back back back expect:shows=FM_RADIO back wait:900 expect:vfo=0 "
	  "expect:shows=DMR_CH3" },
	{ "air band: the channels by their names", "am bcast wait:900 long:2 wait:900 long:2 wait:900 1 1 8 7 0 5 ok expect:freq=118700000 "
	  "expect:shows=118.705 1 1 8 7 1 ok expect:freq=118708333 expect:shows=118.710 1 1 8 7 1 5 ok expect:freq=118716667 "
	  "1 2 1 9 7 ok expect:freq=121975000 1 1 8 7 2 0 ok expect:toast=NO_SUCH_CHANNEL 1 4 5 ok expect:toast=108_TO_137_MHZ "
	  "expect:freq=121975000" },
	{ "air band: the steps", "am bcast wait:900 long:2 wait:900 long:2 wait:900 left expect:freq=117975000 right right "
	  "expect:freq=118025000 ctx expect:toast=STEP_8.33_KHZ expect:shows=STEP_8.33 right expect:freq=118033333 expect:shows=118.035 "
	  "left left expect:shows=118.015 expect:freq=118016667 1 3 6 9 9 0 ok right expect:freq=108000000 expect:shows=108.005" },
	{ "air band: stations saved and named, there after power on", "am bcast wait:900 long:2 wait:900 long:2 wait:900 1 2 1 5 ok long:ok "
	  "expect:toast=SAVED:_TYPE_A_NAME 4 4 4 ok wait:100 up 1 1 8 7 0 5 ok long:ok 9 wait:1200 8 wait:1200 9 wait:1200 7 7 7 ok wait:100 "
	  "expect:shows=118.705 expect:shows=WTWR expect:shows=121.500 right expect:freq=121500000 right expect:freq=118700000 "
	  "back wait:900 long:2 wait:900 expect:hides=WTWR long:2 wait:900 expect:shows=WTWR back wait:900 sidereload long:2 wait:900 long:2 wait:900 "
	  "expect:shows=WTWR down long:ok down ok expect:toast=STATION_DELETED wait:100 expect:hides=TWR expect:shows=121.500" },
	{ "a mode picked ends the air band", "am bcast wait:900 long:2 wait:900 long:2 wait:900 menu+ wait:1500 expect:shows=M17_VFO_A "
	  "expect:freq=453625000" },
	{ "the air band in dual watch, which goes on after", "am bcast wait:900 quick 7 wait:900 long:2 wait:900 long:2 wait:900 "
	  "expect:shows=AIR_BAND back wait:1800 expect:shows=DMR_DUAL expect:shows=CH3 expect:writes=0" },
	{ "holding Back or 8 ends the air band", "am bcast wait:900 long:2 wait:900 long:2 wait:900 long:back wait:900 expect:vfo=0 "
	  "expect:pos=3 long:2 wait:900 long:2 wait:900 long:8 wait:900 expect:vfo=0 expect:pos=3" },
	{ "dual watch: AM can only be heard", "am menu+ menu+ wait:900 1 1 8 7 ok wait:900 quick 7 wait:900 expect:shows=RECEIVE_ONLY" },
	{ "an air band channel is saved as AM", "am menu+ menu+ wait:900 1 1 8 7 ok wait:900 long:ok wait:300 ok wait:300 ok wait:2000 "
	  "expect:vfo=0 expect:shows=AM_118.700 expect:shows=RECEIVE_ONLY" },
	// AUT: every mode on one frequency (the radio core's AUTO)
	{ "AUTO is the first row, SK1 from DMR", "menu- wait:600 expect:mode=auto expect:shows=AUTO_VFO_A expect:shows=WAITING_FOR_A_SIGNAL "
	  "expect:freq=453625000" },
	{ "AUTO: a mode heard for 1.5 s is gone to, on AUTO's frequency", "menu- wait:600 autohear:ysf wait:1000 expect:mode=ysf "
	  "expect:shows=HEARING_YSF wait:800 expect:shows=YSF_VFO_A expect:freq=453625000 expect:toast=YSF_HEARD" },
	{ "AUTO: a repeater keyed up for a moment is not", "menu- wait:600 autohear:dmr wait:700 autoend wait:2000 expect:mode=auto" },
	{ "AUTO: quiet where it went, it listens for all modes again", "menu- wait:600 autohear:m17 wait:2000 expect:mode=m17 "
	  "wait:25000 expect:mode=m17 wait:6000 expect:mode=auto expect:toast=AUTO:_ALL_MODES" },
	{ "AUTO: SK1/SK2 to a mode and OK goes there", "menu- wait:600 autohear:ysf wait:300 menu+ menu+ menu+ ok wait:600 "
	  "expect:mode=fm expect:shows=FM_VFO_A" },
	{ "AUTO: left even when the radio drops the first request", "menu- wait:600 dropmodes:1 menu+ ok wait:600 "
	  "expect:mode=auto wait:1500 expect:mode=dmr expect:shows=DMR_VFO_A" },
	{ "AUTO: a radio that never follows: the menu says so", "menu- wait:600 dropmodes:9 menu+ ok wait:6000 "
	  "expect:mode=auto expect:toast=MODE_CHANGE_FAILED" },
	{ "AUTO: a search that stopped is started again", "menu- wait:600 autostop wait:300 expect:shows=SEARCH_STOPPED "
	  "wait:2500 expect:mode=auto expect:shows=WAITING_FOR_A_SIGNAL autohear:p25 wait:300 expect:shows=HEARING_P25" },
	{ "AUTO takes the P25 NAC heard", "menu- wait:600 autohear:p25,0x2A3 wait:2500 expect:mode=p25 expect:aircode=2A3" },
	{ "AUTO takes the NXDN RAN heard", "menu- wait:600 autohear:nxdn,17 wait:2500 expect:mode=nxdn expect:aircode=17" },
	{ "AUTO takes the YSF DG-ID and type heard", "menu- wait:600 autohear:ysf,42,3 wait:2500 expect:mode=ysf expect:aircode=42 "
	  "expect:ysfdt=3" },
	{ "AUTO takes the M17 CAN heard", "menu- wait:600 autohear:m17,7 wait:2500 expect:mode=m17 expect:aircode=7" },
	{ "AUTO without a code heard leaves the VFO's", "menu- wait:600 autohear:p25 wait:2500 expect:mode=p25 expect:aircode=293" },
	{ "Holding 1: the zone list, on the zone in use", "wait:600 long:1 wait:300 expect:shows=SELECT_ZONE down ok wait:300 "
	  "expect:zone=1" },
	{ "AUTO: framed in orange while it is still at work in the mode it went to", "menu- wait:600 autohear:dmr wait:2000 "
	  "expect:mode=dmr expect:framed=AUTO" },
	{ "AUTO: not framed when it stays (HANG TIME STAY)", "menu- wait:600 ok down down ok ok back autohear:dmr wait:2000 "
	  "expect:mode=dmr expect:unframed=AUTO" },
	{ "AUTO: the mode received is green in the menu", "menu- wait:600 autohear:ysf wait:300 expect:green=YSF" },
	{ "AUTO: DMR with the color code and timeslot heard", "menu- wait:600 autohear:dmr wait:2000 expect:mode=dmr "
	  "expect:shows=COLOR_CODE expect:shows=TS_2" },
	{ "AUTO: OK opens its menu, ASK asks first", "menu- wait:600 ok expect:shows=AUTO_SETTINGS expect:markbefore=AUTO_SWITCH "
	  "expect:nomarkbefore=CONFIRM_FIRST expect:shows=HANG_TIME:_30_S down ok expect:markbefore=CONFIRM_FIRST "
	  "expect:nomarkbefore=AUTO_SWITCH back autohear:ysf wait:2000 expect:mode=ysf expect:shows=YSF_HEARD_-_SWITCH? "
	  "expect:shows=SWITCH_TO_YSF expect:shows=STAY_IN_AUTO ok wait:900 expect:shows=YSF_VFO_A wait:16000 expect:mode=ysf" },
	{ "AUTO: ASK, stay in AUTO", "menu- wait:600 ok down ok back autohear:p25 wait:2000 expect:shows=P25_HEARD_-_SWITCH? down ok "
	  "wait:900 expect:shows=AUTO_VFO_A expect:hides=SWITCH_TO_P25" },
	{ "AUTO: HANG TIME STAY stays in the mode it went to", "menu- wait:600 ok down down ok ok expect:shows=HANG_TIME:_STAY back "
	  "autohear:nxdn wait:2000 expect:mode=nxdn wait:70000 expect:mode=nxdn" },
	{ "AUTO: HANG TIME 10 S", "menu- wait:600 ok down down ok ok ok expect:shows=HANG_TIME:_10_S back "
	  "autohear:dstar wait:2000 expect:mode=dstar wait:11000 expect:mode=auto" },
	{ "AUTO: a frequency typed, its shift kept for the mode it goes to", "menu- wait:600 4 3 8 9 5 ok wait:900 "
	  "expect:freq=438950000 expect:shows=TX_431.35000 autohear:dmr wait:2000 expect:mode=dmr expect:txfreq=431350000" },
	{ "DSTAR, without the hyphen", "menu+ wait:600 expect:shows=DSTAR_CH3*" },
	{ "channels and zones", "menu- menu- menu- expect:shows=LOCAL_REPEATERS down ok wait:900 expect:zone=1 "
	  "down ok wait:900 expect:pos=2 expect:mode=fm expect:vfo=0" },
};

static bool start(const char *name, const char *script)
{
	char err[200] = "";
	sim_reset(sim_geom_find(GEOM), SIM_MAP_M);
	runs++;
	if (sim_run(script, err, sizeof err))
		return true;
	fail(name, err);
	return false;
}

static void layout(const char *name, const char *script)
{
	char out[SIM_LAYOUT_MAX][160];
	if (!start(name, script))
		return;
	int n = sim_layout_issues(out, SIM_LAYOUT_MAX);
	for (int i = 0; i < n; i++)
		fail(name, out[i]);
}

int main(void)
{
	for (size_t i = 0; i < sizeof flows / sizeof flows[0]; i++)
		start(flows[i].name, flows[i].script);

	// The zone asked for is the zone saved to, with the talkgroup
	if (start("save in the second zone", "4 3 8 9 5 ok long:ok ok down ok wait:900 expect:zone=1 expect:vfo=0 "
		  "expect:freq=438950000")) {
		if (sim_rec.side_zone != 1 || sim_rec.side_number == 0 || sim_rec.side_number == 3)
			fail("save in the second zone", "zone or channel number");
		if (sim_rec.side_tg == 0)
			fail("save in the second zone", "no talkgroup");
	}
	if (start("save in a new zone", "4 3 8 9 5 ok long:ok ok up ok wait:300") && sim_rec.side_zone != SIDE_ZONE_NEW)
		fail("save in a new zone", "not a new zone");
	if (start("overwrite", "4 3 8 9 5 ok long:ok down ok wait:900 expect:vfo=0 expect:pos=3") && sim_rec.side_number != 3)
		fail("overwrite", "another channel written");
	if (start("values are kept", "menu+ menu+ wait:600 4 3 3 5 ok wait:6000") && sim_rec.side_stores != 1)
		fail("values are kept", "not stored once");

	// Each mode's microphone gain: the page opens on the mode that is on, the arrows and the digits set it
	#define LV(mode) mode_level(RADIO_MODE_##mode)
	#define SET_MIC "menu- menu- wait:300 down down down ok "
	#define SET_VOL "menu- menu- wait:300 down down down down down ok "
	if (start("mic gain", SET_MIC "down right right down 3 wait:1500")) {
		if (LV(DMR) != 5 || LV(DSTAR) != 7 || LV(FM) != 3 || sim_rec.level_stores != 1)
			fail("mic gain", "steps");
	}
	if (start("the ends", SET_MIC "1 left left down 9 right down 0 wait:100") && (LV(DMR) != 1 || LV(DSTAR) != 9 || LV(FM) != 5))
		fail("the ends", "steps");
	if (start("opens on FM", "menu+ menu+ wait:900 menu- menu- menu- menu- wait:300 down down down ok 2 wait:100") &&
	    LV(FM) != 2)
		fail("opens on FM", "another mode");
	if (start("back goes to its row", SET_MIC "back ok 4 wait:100") && LV(DMR) != 4)
		fail("back goes to its row", "another row");
	// On the air: P1/P2 set the mic gain of the mode that transmits, it is stored once the transmission is over
	if (start("P2 on the air", "wait:900 pttdown wait:300 right right wait:100 expect:shows=MIC_GAIN_DMR_7 "
		  "wait:3000 expect:shows=P1/P2_MIC_GAIN") && (LV(DMR) != 7 || LV(FM) != 5 || sim_rec.level_stores != 0))
		fail("P2 on the air", "steps");
	if (start("P1 on the air, stored after it", "wait:900 pttdown wait:300 left wait:100 pttup wait:1500") &&
	    (LV(DMR) != 4 || sim_rec.level_stores != 1))
		fail("P1 on the air, stored after it", "not stored");
	if (start("P1/P2 off the air: as before", "wait:900 right wait:100") && LV(DMR) != 5)
		fail("P1/P2 off the air: as before", "mic gain changed");
	// After power on each mode has its own gain again, as stored (a user heard of them lost)
	if (start("mic gains after power on", SET_MIC "1 left left down 9 wait:1500 back back wait:300")) {
		char err[200] = "";
		for (int m = 0; m < RADIO_MODE_AUTO; m++)
			mode_level_set((uint8_t)m, MODE_LEVEL_NORMAL);
		if (!sim_run("sidereload wait:300", err, sizeof err) || LV(DMR) != 1 || LV(DSTAR) != 9 || LV(FM) != 5)
			fail("mic gains after power on", "not as stored");
	}
	// STEP in every mode's VFO, beside the shift; a stored channel steps through its zone, it has none
	if (start("STEP from the list", "menu+ menu+ wait:1500 down down ok down down ok wait:200 expect:shows=5_KHZ") &&
	    (ui_view()->vfo_step_hz != 5000u || ui_view()->vfo_step_auto))
		fail("STEP from the list", "not 5 kHz");
	if (start("STEP with P1/P2", "menu+ menu+ wait:1500 down down right right right left wait:200 expect:shows=5_KHZ "
		  "up up right wait:200 expect:freq=453630000") && ui_view()->vfo_step_hz != 5000u)
		fail("STEP with P1/P2", "not 5 kHz");
	if (start("STEP: back to AUTO", "menu+ menu+ wait:1500 down down right left left wait:200 expect:shows=AUTO_25_KHZ") &&
	    !ui_view()->vfo_step_auto)
		fail("STEP: back to AUTO", "not auto");
	(void)start("STEP in DMR's VFO too", "menu- menu- menu+ menu+ wait:1500 long:back wait:300 expect:vfo=1 expect:shows=STEP");
	(void)start("no STEP on a stored channel", "wait:900 expect:vfo=0 expect:hides=STEP");
	if (start("no test on this radio", SET_MIC "ok wait:200") && sim_rec.mic_test)
		fail("no test on this radio", "it runs");
	if (start("mic test", "mic:60 " SET_MIC "ok wait:200") && !sim_rec.mic_test)
		fail("mic test", "not on");
	if (start("too loud", "mic:97 " SET_MIC "ok wait:300 expect:shows=TOO_LOUD") && !sim_rec.mic_test)
		fail("too loud", "not on");
	if (start("mic test off", "mic:60 " SET_MIC "ok wait:200 ok wait:100") && sim_rec.mic_test)
		fail("mic test off", "still on");
	if (start("leaving ends the test", "mic:60 " SET_MIC "ok wait:200 back wait:100") && sim_rec.mic_test)
		fail("leaving ends the test", "still on");
	if (start("the menu ends the test", "mic:60 " SET_MIC "ok wait:200 menu+ wait:100") && sim_rec.mic_test)
		fail("the menu ends the test", "still on");
	if (start("a minute ends the test", "mic:60 " SET_MIC "ok wait:61000") && sim_rec.mic_test)
		fail("a minute ends the test", "still on");

	// SET > MDC ID: off from the start, kept after power on
	#define SET_MDC "menu- menu- wait:300 up up up "
	if (start("MDC ID is off", "wait:900 " SET_MDC "expect:shows=MDC_ID expect:shows=OFF") && mdc_listen())
		fail("MDC ID is off", "on");
	if (start("MDC ID on, after power on too", "wait:900 " SET_MDC "ok wait:1500 sidereload") && !mdc_listen())
		fail("MDC ID on, after power on too", "off");
	if (start("MDC ID off again with P2", "wait:900 " SET_MDC "ok wait:1500 right wait:1500 sidereload") && mdc_listen())
		fail("MDC ID off again with P2", "on");

	// A station's volume: P1 and P2 while it is heard, and it comes back with the station only
	#define JOE "rx:2320001,91,g,OE1AAA_Joe "
	#define ANN "rx:2320002,91,g,OE1BBB_Ann "
	#define GAP "rxend wait:2500 "
	#define VOL(n) (station_level() == (n))
	if (start("louder", JOE "right right expect:shows=+6_dB expect:pos=3") && (!VOL(6) || station_count() != 1))
		fail("louder", "level");
	if (start("gone with the call", JOE "left " GAP) && (!VOL(0) || station_at(0)->db != -3 || station_heard()))
		fail("gone with the call", "level");
	if (start("another one is as it is", JOE "left " GAP ANN) && !VOL(0))
		fail("another one is as it is", "level");
	if (start("it is remembered", JOE "left left " GAP ANN "right " GAP JOE "expect:shows=-6_dB") && (!VOL(-6) || station_count() != 2))
		fail("it is remembered", "level");
	if (start("after power on", JOE "left left " GAP "wait:4000 sidereload " JOE) && (!VOL(-6) || sim_rec.station_stores != 1))
		fail("after power on", "level");
	if (start("just after the call", JOE "rxend right " JOE) && !VOL(3))
		fail("just after the call", "level");
	if (start("normal is not kept", JOE "right left wait:100") && (station_count() != 0 || !VOL(0)))
		fail("normal is not kept", "still in the list");
	if (start("the ends of it", JOE "left left left left left left wait:100") && !VOL(-12))
		fail("the ends of it", "level");
	(void)start("nobody is heard: the channel", "right wait:900 expect:pos=4");
	(void)start("on a field P1 and P2 are the field's", JOE "down down right wait:100");
	if (station_count() != 0)
		fail("on a field P1 and P2 are the field's", "the volume");
	if (start("a call sign with something behind it", "menu- menu- menu- menu- menu- wait:900 ysfrx:OE1ABC-JO right ysfrxend wait:2500 "
		  "ysfrx:OE1ABC/5 ") && !VOL(3))
		fail("a call sign with something behind it", "level");
	if (start("the same one in another mode", JOE "right " GAP "menu- menu- menu- menu- wait:900 ysfrx:OE1AAA ") && !VOL(0))
		fail("the same one in another mode", "level");
	{
		char many[1200], *p = many;
		for (int n = 1; n <= 11; n++)
			p += sprintf(p, "rx:%d,91,g left " GAP, 2320000 + n);
		// The eleventh takes the place of the one not heard for longest: the second, as the first was heard again
		sprintf(strstr(many, "rx:2320011"), "rx:2320001,91,g " GAP "rx:2320011,91,g left " GAP);
		if (start("ten of them", many)) {
			bool one = false, two = false;
			for (uint8_t i = 0; i < station_count(); i++) {
				one |= station_at(i)->id == 2320001;
				two |= station_at(i)->id == 2320002;
			}
			if (station_count() != 10 || !one || two || station_at(0)->id != 2320011)
				fail("ten of them", "another one went");
		}
	}
	if (start("the list", JOE "right " GAP ANN "left " GAP SET_VOL "expect:shows=OE1BBB expect:shows=OE1AAA right down ok wait:100") &&
	    (station_count() != 1 || station_at(0)->id != 2320002 || station_at(0)->db != 3))
		fail("the list", "changed or deleted another one");
	if (start("found: saved in the zone asked for", "wait:900 long:3 wait:200 ok wait:300 monhit:108000000 wait:200 "
		  "down down ok wait:200 down ok wait:3000")) {
		static zone_t z;
		static channel_t ch;
		if (!codeplug_zone(1, &z) || z.count == 0 || !codeplug_channel(z.channels[z.count - 1u], &ch) ||
		    ch.rx_hz != 108000000u || ch.mode != RADIO_MODE_DMR || !ch.rx_only || ch.color_code != 0 || ch.timeslot != 2)
			fail("found: saved in the zone asked for", "not in SIMPLEX, or not as found");
	}
	(void)start("the empty list", SET_VOL "ok left right 5 wait:100 expect:shows=NO_STATION_YET.");

	// A key assignment from a codeplug or the CPS can't take the menu's keys
	static const uint8_t roles[] = { 0, 1 };
	for (size_t i = 0; i < sizeof roles; i++)
		if (roles[i] >= KEYASSIGN_MENU_KEYS)
			fail("menu keys", "not fixed");

	static const char *const pages[] = { "DMR", "D-STAR", "FM", "M17", "NXDN", "P25", "YSF", "CHAN", "ZONES", "SETUP" };
	char s[400];
	for (int worst = 0; worst < 2; worst++) {
		for (int i = 0; i < 10; i++) {
			char *p = s;
			p += sprintf(p, "%s", worst ? "worst " : "");
			for (int k = 0; k < i; k++)
				p += sprintf(p, "menu+ ");
			sprintf(p, "wait:700");
			layout(pages[i], s);
		}
		sprintf(s, "%s4 3 8 9 5 ok wait:4000 long:ok ok", worst ? "worst " : "");
		layout("SAVE IN ZONE", s);
		for (int i = 0; i < 4; i++) {
			static const char *const th[] = { "theme:light", "theme:high_contrast" };
			sprintf(s, "%s%s %s", worst ? "worst " : "", th[i / 2], i % 2 ? "quick 0" : "");
			layout(th[i / 2], s);
		}
		sprintf(s, "%squick 0", worst ? "worst " : "");
		layout("SETTINGS", s);
		sprintf(s, "%slong:ctx", worst ? "worst " : "");
		layout("TALK TO", s);
		sprintf(s, "%slong:5", worst ? "worst " : "");
		layout("HOLD KEY", s);
		sprintf(s, "%swait:900 long:6 level:-60", worst ? "worst " : "");
		layout("METER", s);
		sprintf(s, "%sbcast wait:900 long:2 wait:900 1 0 6 9 ok rds:WWWWWWWW long:ok long:6", worst ? "worst " : "");
		layout("STATIONS", s);
		sprintf(s, "%squick", worst ? "worst " : "");
		layout("QUICK", s);
		sprintf(s, "%smenu+ menu+ wait:700 quick", worst ? "worst " : "");
		layout("QUICK FM", s);
		layout("START", "splash");
		sprintf(s, "%smenu- down down ok", worst ? "worst " : "");
		layout("KEYS", s);
		sprintf(s, "%smenu- down ok", worst ? "worst " : "");
		layout("RADIO IDS", s);
		sprintf(s, "%s" SET_VOL, worst ? "worst " : "");
		layout("STATION VOL", s);
		sprintf(s, "%srx:9999999,91,g,WW9WWW_Joe rxmeta:2,15 left left left left", worst ? "worst " : "");
		layout("HEARING CC", s);
		sprintf(s, "%smenu- menu- menu- menu- wait:1500 ysfdt:0 ysfrxdt:3 ysfrx:WW9WWWWWWW wait:4000", worst ? "worst " : "");
		layout("YSF HEARD", s);
		sprintf(s, "%srx:9999999,91,g,WW9WWWWWWW rxmeta:2,15 rxend wait:3000", worst ? "worst " : "");
		layout("HEARD CC", s);
		sprintf(s, "%srx:9999999,91,g,WW9WWW_Joe left left left left", worst ? "worst " : "");
		layout("HEARING", s);
		sprintf(s, "%srx:9999999,91,g,WW9WWWWWWW left left left left rxend wait:2500 rx:9999998,91,g left " GAP SET_VOL, worst ? "worst " : "");
		layout("STATION VOL", s);
		static const char *const mic[] = { "", "mic:60 ", "mic:95 ", "mic:-1 " };
		for (int i = 0; i < 4; i++) {
			sprintf(s, "%s%s" SET_MIC "9 %s", worst ? "worst " : "", mic[i], i ? "ok wait:300" : "");
			layout("MIC GAIN", s);
		}
	}
	printf("uiSideTest: %d runs, %d failures\n", runs, fails);
	return fails != 0;
}
