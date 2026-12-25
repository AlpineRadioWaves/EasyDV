# EasyDV for the Radioddity DB25-D PRO

EasyDV 0.14.3 for the DB25-D PRO: DMR, D-STAR, FM, M17, NXDN, P25 and YSF without programming, laid out for the radio's
160 × 128 screen and worked with the knob. AUTO finds the digital mode on a frequency by itself. The firmware is
the DM-32UV's EasyDV, with the same version number, built with `patches/db25d.patch`. Some of the DM-32UV's
features are not on this radio (VOX, satellites, the FM radio and air band).

![Home, the menu wheel and a call](images/db25d/home.png) ![](images/db25d/wheel.png) ![](images/db25d/call.png)

> **Before you flash:** only the PRO with two BK4819 chips (from 2024; in the original menu the version starts with
> `909E.DBB`). The older D64, D66 and D6T batches are not supported. Make the first transmission at low power into a
> dummy load. You use this firmware at your own risk and within your license.

## Install and update

1. **First time:** install RadioFoundry with its own web installer, <https://radiofoundry.org/flash/index.html#radio=db25d>.
   Save the backup it offers: it holds the factory calibration. The installer also sets up the AMBE codec, which
   EasyDV leaves as it is. Check that FM and DMR work.
2. **EasyDV:** open the [web flasher](https://alpineradiowaves.github.io/EasyDV/#flasher), choose the DB25-D PRO at the
   left, then **Update**. Channels, calibration and the codec stay.
3. Enter your call sign and DMR ID in SETUP.

Later versions always come through **Update**. A file of your own (an older EasyDV): **Firmware from a file**.
Without the web flasher: `stubtool.py PORT --rfoundry-enter --board db25d --write-app easydv-db25d-0.14.3.bin` from
RadioFoundry's `stub/`.

## Home and the menu

The same in every menu: **turn the knob** to walk, **press the knob** to open or take, **B/E** to go back.

- **P1** turns the menu: AUTO, DMR, DSTAR, FM, M17, NXDN, P25, YSF, then CHANNELS and ZONES. The knob turns it too. Take
  the mode with the knob's press or P1 held, or wait 3 s: the bar at the bottom shows the time left. B/E leaves the
  menu and nothing changes.
- **P2** opens the settings of the mode in use as a list (shift, timeslot, talkgroup, color code, tones, NAC, RAN,
  DG-ID, ...). Turn the knob to one, press to open it, turn to change it, press again to take it. You can also type
  a value on the hand mic. The last row is **SAVE CHANNEL**. P2 again or B/E goes back to Home. In AUTO, P2 opens
  AUTO's menu.
- **P3:** TOOLS (9 held on the hand mic too). Each tool says on the bottom line what it does. **P3 held:** SETUP (call sign, IDs, light, mic gain, station volume, ...); held again: Home.
- **Knob, turning:** on Home the next channel or frequency. While a digital station is heard: its volume (below).
- **Knob, held:** the zones, from anywhere. Turn to one, press to go there; B/E leaves them as they were.
- **Typing:** the hand mic's digits. `4 3 8 9 5` and OK is 438.950 MHz.
- **PTT in a menu** (the wheel, a list, a value, SETUP, TOOLS, QUICK, the volume) is BACK and does not transmit. On Home
  it transmits as always.
- **A dark display:** while the display is off or dimmed, a key only wakes it. The next key does what it does. PTT
  always transmits on Home.

![The mode's settings](images/db25d/modeset.png) ![A value](images/db25d/value.png) ![The zones](images/db25d/zones.png) ![TOOLS](images/db25d/tools.png) ![SETUP](images/db25d/setup.png)

## Keys

| Front | press | hold |
|---|---|---|
| P1 | the menu: next mode, CHANNELS, ZONES | monitor; in the menu: take the mode |
| P2 | the mode's settings | scan |
| P3 | TOOLS | SETUP |
| TONE | QUICK (quick settings) | talkgroup (DMR), reverse (FM), sign of the shift |
| Knob, turn | channel or frequency; in a list the next row; a value open: change it; a station heard: its volume; PTT held: the mic gain | |
| Knob, press | open or take (a row, a value, the menu's mode) | the zones |
| B/E | back | VFO / MEMORY |
| VOL | volume, then turn the knob | FM: squelch · NXDN: 4800 / 9600 · YSF: V/D-1, DN, VW · D-STAR: URCALL to CQCQCQ |

| Hand mic | press | hold |
|---|---|---|
| 0–9 | type a value | 0 RECENT, 5 the held keys, 6 S meter, 7 power, 8 A / B, 9 TOOLS |
| `*` / `#` | next / previous row | QUICK / as TONE held |
| P4 / P5 / P6 | as P1 / P2 / P3 | as P1 / P2 / P3 held |
| P7 | the volume: P4 louder, P5 quieter | scan |
| PTT | in a menu: back (no transmission there) | |

In a menu (P1, P2, P3, SETUP, quick settings, a value) the mic's P5 and P6 are up and down, like turning the knob, and
P7 is enter, like pressing it. P4 stays P1, PTT stays back. Held, P5 to P7 do nothing in a menu.

**MESSENGER** (P3 > TOOLS): chats by DMR and APRS, as on the DM-32UV. The hand mic's digits type (held: the digit), the knob press sends, B/E or PTT deletes and goes back; hold * for DMR / APRS (a new chat in the list) and hold # for the quick texts, since * and # pressed short are down and up.

## VOL held

| Mode | What it does |
|---|---|
| FM | The squelch on a page of its own: the knob or a digit sets 0–9 (0 always open), OK, B/E or VOL closes it, and so do 6 s without a turn. The line under it says whether the squelch is open now. |
| NXDN | 4800 and 9600 in turn |
| YSF | the data type sent: V/D-1, DN, VW in turn. The radio receives every one. |
| D-STAR | URCALL back to CQCQCQ |
| DMR, M17, P25, AUTO | NOT IN USE |

On a stored channel the radio takes the channel into the VFO for the change, as with P2; the stored channel stays as it
is.

![The squelch](images/db25d/squelch.png)

## AUTO: the mode found by itself

AUTO is in the menu (P1) after ZONES. On one frequency it tries the digital modes in turn (DMR, D-STAR, M17, NXDN 4800 and
9600, P25, YSF) and goes to the one it hears. FM is not part of it.

- **Home in AUTO:** the frequency, then what AUTO does: `LISTEN - SWITCH` (or `- CONFIRM`), the mode it tries now and the
  signal. A mode heard shows green.
- **Heard for 1.5 s:** AUTO goes to that mode, on the same frequency and shift with the code it heard (DMR color code and timeslot, P25 NAC, NXDN RAN, YSF DG-ID, M17 CAN). Beside the mode a framed `AUTO` says that AUTO is still at work: once it is quiet there for the HANG TIME, it
  listens for every mode again. A repeater keyed up for a moment is not followed.
- **P2 in AUTO:** its menu. AUTO SWITCH goes there at once, CONFIRM FIRST asks (`P25 HEARD`: switch or stay
  in AUTO, the question goes after 30 s). HANG TIME: 10, 30 or 60 s, or STAY (it stays in the mode it went to).
- **A frequency:** type it on the hand mic in AUTO, or turn the knob.
- **P1** leaves AUTO to any mode as usual.

![AUTO listening](images/db25d/auto.png) ![A mode heard](images/db25d/autoheard.png) ![Gone there](images/db25d/autowent.png) ![AUTO's menu](images/db25d/automenu.png) ![Confirm first](images/db25d/autoask.png)

## Volume of each station, mic gain of each mode

- **A station too loud or too quiet:** while it is heard, turn the knob on Home: quieter or louder in 3 dB steps up to
  12 dB. It stays like that every time it is heard again: by its ID in DMR, NXDN and P25, by its call sign in D-STAR,
  M17 and YSF. The call screen shows `VOL +6 dB`. The radio keeps 10 stations; SETUP > STATION VOL lists them, press
  and turn to change one, hold the knob to delete it. FM has no ID, so not there.
- **Mic gain:** hold PTT and turn the knob. The mic gain of the mode on the air changes at once, without a beep, and is
  kept. SETUP > MIC GAIN has a step from 1 to 9 for every mode (5 is normal, 3 dB a step, the top two +12 and +18 dB).
  On this radio FM goes from -5 to +10.5 dB; the page says `FM LIMIT` beyond that.

![The station heard](images/db25d/station.png) ![STATION VOL](images/db25d/stations.png) ![On the air](images/db25d/txmic.png) ![MIC GAIN](images/db25d/micgain.png)

## Saving

A change to a stored channel works on a copy. Hold the knob down and choose: save as new, overwrite or undo. A new
channel asks for its zone.

## Not there yet

Broadcast FM, satellites, the signal finder, the audio waterfall, APRS and MDC-1200 on FM, the hand mic's speaker,
the microphone test. Deviation and spectrum of P25, NXDN, M17 and D-STAR have not been measured on this radio.

## For developers

The same source tree as the DM-32UV's, with `patches/db25d.patch` on a copy of it (`tools/build_db25d.sh`), so the
DM-32UV's image doesn't change.

```sh
CROSS=/opt/csky/bin/csky-elf- sh tools/build_db25d.sh     # dist/easydv-db25d-VERSION-install.bin
sh tools/build_db25d.sh test
```

What the patch holds:

- Home for the 160x128 panel (`core/ui/ui_side_small.inc`): the menu as a wheel that waits 3 s (P1), the mode's settings
  as a list (P2), TOOLS and SETUP on P3, a screen for a digital call, the zones on the knob held, the squelch on VOL held; the keys of the front and the hand mic
  (`boards/db25d/board.c`), no key lock (`board.no_key_lock`)
- From the current RadioFoundry: the NAND store for 1 or 2 Gbit chips and the ID database's 16 MB range, PTT only from
  an idle high line, the squelch from the calibration page, the DMR receive level, the power levels, the RF pins' mux,
  the BK4819 driver
- FM's mic gain on the BK4819 main chip: register 0x7D bits 4:0, 0.5 dB a step around the stock 10
  (`boards/db25d/rfchip_db25d.c`)
- A key on a dark or dimmed display only wakes it, with the rest of its gesture (`core/ui/ui_wake.h`, `uiWakeTest`)
- D-STAR transmit through the 4FSK path (`CONFIG_DSTAR_TX_GMSK=n`)
