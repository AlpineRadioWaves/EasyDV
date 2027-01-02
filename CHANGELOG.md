# Changelog

## 0.14.8

- SSTV (TOOLS, DM-32UV and DM-36): Robot 36, Martin M1, Scottie S1 and PD120 on FM. Receiving: AUTO by the VIS
  code, or a mode chosen (then it also starts at a sync pulse); the picture comes in line by line in full colour,
  straight onto the display, and stays until the next one. Sending: a test card with the call sign, locator and date
  over colour bars; OK keys the radio and sends it.
- APRS RADAR (TOOLS, DM-32UV and DM-36): the APRS stations heard around your position, north up, moving ones with an
  arrow their way; left / right choose one (nearest first), * the range (2 to 100 km), OK its details, # a chat with
  it by APRS.
- TOOLS: APRS RADAR comes after APRS and SSTV at the end, so the numbers of the tools from BANDSCOPE on moved by one.

## 0.14.6

- P25 with NAC on ANY shows the NAC heard (HEARING NAC 293, after the call HEARD NAC 293). OK on NAC takes it for
  receiving and sending.

## 0.14.5

- The SHIFT list has -9.4 MHz too, for hotspots (after -7.6 MHz). Any other shift can still be typed in kHz.

## 0.14.4

- Up to date with lyra's DM32-nxdn-p25 (ddd4f2f):
  - FREQ READER finds a nearby radio's frequency with the FD6818's own search, then its CTCSS or DCS, and puts it on
    the channel grid (DM-32UV, DM-36).
  - The HRC7000's clock keeps the time without GPS (DM-32UV, DM-36).
  - FM reverse goes by lyra's talkaround.
  - YSF and WIRES-X fixes, a D-STAR shortcut for URCALL, and GPS prefers positions with a date.
- The codeplug editor writes the mic gains, radio and air band stations, theme colors, quick texts and tones only when
  they were changed in the editor. Before, a write put back what the editor had read earlier, and stations or gains
  set on the radio since were lost.
- The radio says NOT SAVED: MEMORY FULL when it can't keep a mic gain, a station, a station's volume or the VFOs (the
  settings area is full, mostly a codeplug with very many digital channels). Before, nothing was said and the value
  was gone after power off.

## 0.14.3

- The side menu's selection is back (0.14.2 drew no row selected on the radio, in SET and on every mode's page; the
  simulator showed it right). The C-SKY compiler kept a compare's flag across calls that change it. The row's choice
  is now held in a register, and tools/check_flags.py checks every image after it is built: no flag is used after a
  call anywhere in the three radios' code.
- MESSENGER in TOOLS, in place of the message list: a chat with each station or talk group, messages as bubbles,
  sent by DMR (a text message to a DMR ID; a call sign typed is looked up in the ID database's call sign index) or by
  APRS (a message to a call sign, with its ack). Ours are blue for DMR and green for APRS, received ones gray with an
  edge of how they came; one check sent, two delivered, ... on the way, ! not delivered. A station heard by DMR and
  APRS is one chat (Q0ABC and Q0ABC-7). The keys type as on a phone (held: the digit), OK sends, Back deletes,
  # the quick texts, * DMR / APRS; * in the list starts a chat, # twice deletes one. The chats are kept in RAM (about
  2 KB, the newest), not after power off.
- A message arriving sounds NM in Morse (Settings > Sound > Message tone) and on Home shows who wrote it: OK reads it,
  Back leaves it for later; in a menu a toast says so, and TOOLS counts the new ones.
- Quick texts: up to 10 of 24 characters, from the codeplug editor's Radio tab ("The messenger's quick texts"); the
  radio's own eight until set. Keys 1 to 0 put one in.
- DB25-D PRO: the hand mic's keys type; hold * and # (short, they are down and up).

## 0.14.2

- The Baofeng DM-36 is supported (no longer in testing). The web flasher still reads and saves both of its memories
  before the first install.
- Names for D-STAR, M17 and YSF: the radio finds the call sign heard in the ID database and shows the first name
  beside it, as in DMR. The call sign is looked up as sent (D-STAR's too: nothing is taken off). The site's DMR/NXDN
  IDs tab now writes a call sign index with the database (about 6 bytes an entry: the room shown is about a third
  less); write the database once more for the names.
- Who is heard, on every mode: the call sign large, the name beside it. The talk group of a DMR, NXDN or P25 call is
  no longer on that line: the TALKGROUP row shows it in green while the call is heard.
- BANDSCOPE in TOOLS (DM-32UV, DM-36): 64 steps around the frequency in use, as bars and a waterfall. The knob (or
  up / down) moves the cursor, past an edge the range moves along; 1 / 3 make the steps narrower / wider (12.5, 25, 50,
  100 kHz: 0.8 to 6.4 MHz across); OK goes to the cursor's frequency in the mode in use (the VFO); Back leaves the
  radio as it was. The receiver sweeps one step at a time (about 30 ms each): a sweep takes about 2 s, and the
  speaker is off while it sweeps.
- DB25-D PRO, the hand mic in a menu: P5 and P6 are up and down (like turning the knob), P7 is enter (like pressing
  it). P4 stays P1, PTT stays back. Outside a menu they do what they did.

## 0.14.1

- File names: easydv-<radio>-<version>.bin for every radio (easydv-dm32uv-0.14.1.bin, easydv-dm36-0.14.1.bin,
  easydv-db25d-0.14.1.bin); the DM-32UV's had the version first, the DB25-D PRO's ended in -install.
EasyDV is for amateur radio only:

- Taken out: encryption and scrambling (DMR privacy, AES, P25 DES, the NXDN scrambler) and the IP gateway (IP over
  DMR), with the network on the programming cable that rides on it (PPP: KISS over TCP, TFTP, mDNS) and the DMR
  control station. On the DM-32UV this frees 54 KB of flash and 9.8 KB of RAM (now 96 KB and 14 KB free).
- Scan direction: during a channel or VFO scan the knob (or left / right) sets the way the scan runs
  and moves on at once: right up, left down. Every scan starts upward; the status line says SCAN UP or SCAN DOWN.
  An 8.33 kHz air band sweep keeps going up.
- Holding 9 opens TOOLS (Satellite is among them) instead of the satellites.
- TOOLS says what each tool does: the line at the bottom names it for the tool you are on (SCAN: STOPS ON A
  SIGNAL). FREQUENCY SCAN is now SIGNAL FINDER (it lists signals and their mode), FREQUENCY COPY is FREQ READER
  (it reads a radio held close), so neither is taken for a second scan. The manual explains the three.
- A mode change stays where you are: on a stored channel the new mode is its copy (CH3*) on the channel's
  frequency, nothing stored is changed. It used to go to the VFO on the frequency that mode had last.
- GPS (DM-32UV): the module now uses GPS, BeiDou and GLONASS together (it was GPS and BeiDou), so it sees more
  satellites and finds its position sooner. The GPS page shows how many of each it hears.
- TOOLS and ALL SETTINGS in alphabetical order. Roaming moved from TOOLS to ALL SETTINGS > Talk & listen, RX past
  bands is only in ALL SETTINGS > Advanced, and the Privacy group is gone (there is no privacy any more).
- VOX >: in SET (in place of the VOX switch) and in FM under SQUELCH, a page with VOX on / off, VOX DELAY
  (0-5000 ms) and VOX GAIN (1-10, typed or P1/P2).
- Start screen: "FOR AMATEUR RADIO" under the EasyDV name (DM-32UV, DM-36), at the bottom left on the DB25-D PRO,
  so it is clear whom the firmware is for. The hint rows are a little tighter to make the room.

DB25-D PRO, new controls:

- The same in every menu: the knob turns to walk, its press opens or takes, B/E goes back; PTT in a menu is BACK too
  and does not transmit there.
- P1: the menu of the modes, CHANNELS and ZONES (no SETUP); the knob turns it too. The knob's press or P1 held takes
  the mode, or 3 s without a step (a bar shows the time left); B/E leaves it as it was.
- P2: the settings of the mode in use as a list, the last row SAVE CHANNEL; in AUTO its menu.
- P3: TOOLS; held: SETUP. The knob held: the zones, from anywhere.
- Hand mic: P4-P6 as P1-P3 (also held), P7 the volume (P4 louder, P5 quieter), held the scan.
- Manual: docs/DB25D.md.

## 0.14.0 (DM-32UV, DM-36, DB25-D PRO)

- One version number for every radio: the DM-36 (was 0.2.12) and the DB25-D PRO (was 0.4.1) carry the DM-32UV's,
  as they run the same EasyDV with their board patch. One VERSION file; VERSION.dm36 and VERSION.db25d are gone.
  The firmware is 0.13.13's (DM-32UV), 0.2.12's (DM-36) and 0.4.1's (DB25-D PRO).

## 0.13.13 (DM-32UV), DM-36 0.2.12, DB25-D PRO 0.4.1

- VFO: a new mode stays on the frequency and its shift. Only from a channel, the FM radio, the air band, a frequency
  the new mode can't send on or AUTO does the mode come up on the frequency it had last.
- Mic noise reduction (ALL SETTINGS > Talk & listen, DMR's vocoder) is off by default. A radio on the old default
  (on) comes up with it off; one that had it switched off comes up with it on once, and can switch it off again.
- Base: DM32-nxdn-p25 849bdde (2026-12-23), 64 commits newer than e4456f9. From it, among others: D-STAR and M17
  microphone AGC (off by default), the NXDN and dPMR receive filter their standards give (ea1nk), WIRES-X reply
  fixes, AUTO keeps listening through alerts, contacts renamed in place, the FM AFC fix (RadioFoundry #1958) in the
  base itself. patches/rf-backport.patch keeps only the DMR AF level (#1763).
- About page: Firmware EasyDV, based on RadioFoundry and DM32-nxdn-p25; License GPL-3.0-or-later (c) OE4JHW, with
  the RadioFoundry (MIT) and DM32-nxdn-p25 (GPL-3.0) notices; Maintainer OE4JHW; source github.com/AlpineRadioWaves/EasyDV.
  As RadioFoundry's FORKING.md asks of a firmware built on it.

## DB25-D PRO 0.4.0

- AUTO (automatic mode select) as on the DM-32UV and DM-36: the menu wheel's first row. It tries DMR, D-STAR, M17, NXDN,
  P25 and YSF on one frequency and goes to the mode it hears, with the code heard; a framed orange AUTO beside the mode
  while it is still at work. The knob's press in AUTO opens AUTO SWITCH / CONFIRM FIRST / HANG TIME. The DB25-D's
  board layer holds the radio receive-only while the monitor scan runs (patches/db25d.patch).
- Holding 3 on the hand mic: the frequency scan.
- Everything of 0.3.3, now on EasyDV 0.13.12. Manual (docs/DB25D.md) and the site's Operation page (nine languages).

## 0.13.12 (DM-32UV) and DM-36 0.2.11

Fixes from a newer RadioFoundry than the base pins (patches/rf-backport.patch and the board file):

- DM-32UV with the older RF section (set-up A), FM: the FD6818's AFC is off in FM receive. With a CTCSS tone it put a
  buzz on the audio and later lost the carrier (RadioFoundry #1958). AM keeps the AFC on.
- DM-32UV set-up A, DMR and the digital modes: the modem's AF receive gain 4.75 and the FD6818's AF level into the
  modem 8 instead of 15, so a strong signal no longer overdrives it and loses sync off frequency (#1755, #1763).
- About page: a line "RF section: A" or "B" (DM-32UV and DM-36), the RF section the radio found at start-up; the
  manual says where to find it (README and the site, 9 languages).
- Web flasher: the codec found in four more factory firmware versions: DM-32UV 041, 047 (2025-04-25) and NRF 050,
  DB25-D PRO 019 (#2157).

## 0.13.11 (DM-32UV) and DM-36 0.2.10

- SET > VOX, between MIC GAIN and STATION VOL: VOX on or off for every FM channel, with OK or P1/P2. Its sensitivity
  and delay stay in ALL SETTINGS.

## 0.13.10 (DM-32UV) and DM-36 0.2.9

The DB25-D PRO gets the same (without AUTO) with its next version, 0.3.3, once it is tested on the radio.

- SET > THEME: CUSTOM takes the place of BLACK/WHITE. Its colors come from the codeplug editor (Radio tab, "Own
  colors"): eight roles with a preview, ready-made ones, and a warning where text would be hard to read. Without colors
  of its own CUSTOM is white on black, as the theme it replaces. SET > THEME > ORANGE always goes back.
- SET is shorter: KEYS is in ALL SETTINGS (Keys) only, START HINTS moved to ALL SETTINGS > Display > Start hints.
- ALL SETTINGS > Display: Large text is gone. It changed only RadioFoundry's own Home and the dual watch view; a radio
  that had it on has it off again.
- AUTO takes the code it heard with the mode: the P25 NAC, the NXDN RAN, the YSF DG-ID and type (DN / VW) and the
  M17 CAN, as DMR takes the color code and timeslot. A repeater that opens only on its code takes the transmissions
  too. A talkgroup is never taken: a call heard in passing would decide where one talks.
- Holding 1 opens the zone list, on the zone in use. The list of held keys (5 held) has it too; where its rows don't
  fit under the title any more, the title goes.

## Website, 2026-12-23

- The site can be installed as an app (Chrome, Edge): the web flasher, the codeplug editor and the manual then also
  work offline. Online, every page and file still comes from GitHub first, so the app is never older than the site.
  The firmware images are not kept: offline, a radio is flashed with a file of one's own. `tools/make_sw.py` writes the
  service worker (`sw.js`); `tools/make_site.py release` runs it.
- Codeplug editor, Radio tab: in columns, the start screen over the identities, the mic gains over the signaling tones,
  the air band over the FM radio stations. New: own colors for the CUSTOM theme, with a preview, presets and a warning
  where text would be hard to read (the theme comes with the next firmware for each radio; older ones ignore the colors).

## 0.13.7 (DM-32UV) and DM-36 0.2.6

- AUTO searches the digital modes only (DMR, P25, NXDN, YSF, M17, D-STAR): it went to FM on a strong interferer, a
  carrier that nothing decodes just as an FM signal.
- AUTO: after it went to a mode heard, the AUTO row stays framed in orange as long as it will come back (HANG TIME
  10, 30 or 60 s), so it shows that AUTO is still at work.
- AUTO: a search that has stopped is started again after 2 s (SEARCH STOPPED shows it meanwhile). Leaving AUTO no
  longer stops the search with a separate command, which could leave it suspended.
- DM-36: AUTO as on the DM-32UV, with the orange frame and the hang time.
- DM-36: M17, YSF and P25 receive and transmit with a wider RF filter (0x3028, after RadioFoundry #1825): M17 was heard
  for its LSF and lost right after. M17 receive on the DM-36 still does not sound clean.
- The manual says that AUTO does not work every time and that finding a mode can take 10 seconds or more.

## 0.13.3 (DM-32UV)

- AUTO, the side menu's first row: listens on one frequency for DMR, P25, NXDN, YSF, M17, D-STAR and FM in turn and
  goes to the mode it hears for 1.5 s, with the frequency and shift, for DMR with the color code and timeslot heard.
  The mode heard is green in the side menu. Menu on AUTO: AUTO SWITCH or CONFIRM FIRST (YSF HEARD - SWITCH?), and
  HANG TIME (10, 30, 60 s or STAY) before it searches every mode again. It can find a mode but may not: that depends
  on reception and signal strength.
- The radio core's automatic mode (monitor scan AUTO) also finds FM, a carrier no digital decoder takes in two rounds
  in a row with no DMR bursts, and takes a decoder's held sync for D-STAR, M17, NXDN and P25 instead of waiting for the
  caller's name or ID, which comes later than its probe on a late entry. D-STAR's probe is 1.1 s, M17's 650 ms.
- The side menu leaves AUTO for the mode picked with SK1/SK2 (a running monitor scan cleared the pick), and asks the
  radio again when it did not follow.

## 0.12.6 (DM-32UV) and DM-36 0.1.5

- The 1750 Hz tone about 20 % louder: while it sounds, the FD6818's FM deviation word is raised by a fifth.
- A digital mode is never entered on an air band or receive-only frequency it remembered or was brought to from FM (M17
  came up on 123.000 MHz in AM): the frequency the radio is on, else another mode's last one.
- Web flasher: an EasyDV image without its manifest can be written to the DM-36 too, when it carries the DM-36's
  name (and an image for the other radio is refused on both).

## Website, 2026-12-22

- Web Flasher: switching to its tab no longer scrolls the page down.
- DMR/NXDN IDs: "Ask the radio" says how much room the radio on the cable has for IDs, about how many entries that is,
  and how many of the selection fit.
- Codeplug editor, Radio tab: the FM RADIO and AIR BAND stations, 20 each, read from the radio and written to it.
- Web Flasher, DM-36: the full backup of both memories only before the first install; an update of a radio that
  runs EasyDV reads the codec area only, as on the DM-32UV.

## 0.12.5 (DM-32UV) and DM-36 0.1.4

- FM: hold the PTT, then hold SK1, and the radio sends the 1750 Hz tone for as long as SK1 is held, for repeaters that
  open with it. The hint on air says SK1 1750.
- YSF on a stored channel: TYPE (DN, VW, V/D-1) can be changed like any other value. The working copy (marked with a
  star) takes it, the channel only once it is saved. Before, it said SET IN CHANNEL EDITOR.
- DM-36: FREQUENCY SCAN (3 held), CW and the automatic digital mode, as on the DM-32UV. TOOLS > RSSI GRAPH and
  FREQUENCY SCAN were not wired up on a radio without GPS and could hang when opened.
- DM-36: the web flasher installs it from the original firmware too (boot ROM, a full backup first, the codec from it).

## 0.12.4

- Every mode's VFO has a STEP row under SHIFT: AUTO, 2.5, 5, 6.25, 8.33, 10, 12.5, 20, 25, 50 or 100 kHz. P1/P2 on
  the frequency then move by it, so repeaters off the usual grid (5 or 6.25 kHz) are easy to reach. It is the same
  setting as VFO STEP in the main menu.
- A VFO no longer has the VFO A / VFO B row: the top line already says it, and the row is needed for STEP.

## 0.12.3

- FM: the MDC-1200 ID of the radio heard is on the Home screen, HEARING MDC ID and afterwards LAST MDC ID. It was decoded but
  never shown.
- SET > MDC ID hears these IDs on every FM frequency, in the VFO too. Off from the start.
- SET is shorter: DMR ID, NXDN ID and P25 ID are together under RADIO IDS.

## Website, 2026-12-21

- Codeplug editor: a Radio tab with the call signs and IDs, the start lines, the DMR hang times, the signaling tones and
  each mode's mic gain. YSF channels are YSF DN, YSF VW or YSF V/D-1 (new ones DN).
- Web flasher: the radios in a sidebar, the DB25-D PRO beside the DM-32UV. Overview and Operation follow the radio chosen.
- Web flasher: what to do when a DM-32UV stays in update mode (battery off, PTT + SK1, install again).

## Radioddity DB25-D PRO 0.3.1

- A short press of the knob on Home opens the zones: turn to one, press to go there. P3 alone goes through the values.
- Holding VOL: FM's squelch (the knob or a digit sets it, OK, B/E or VOL closes it; SQUELCH is no longer one of the
  values P3 goes through), NXDN 4800 / 9600, YSF V/D-1, DN and VW in turn, D-STAR URCALL back to CQCQCQ.
- A key while the display is dark or dimmed only wakes it. The next key does what it does.

## Radioddity DB25-D PRO 0.3.0

- EasyDV for the DB25-D PRO is released: the whole width for the frequency, the menu as a wheel while P1 and P2 turn
  it, a page for each value, and the knob. On EasyDV 0.12.2 (the DM-32UV's).
- Each mode's mic gain and the volume of each station, as on the DM-32UV: the knob while a station is heard on Home sets
  its volume; under PTT the knob sets the mic gain of the mode on the air. SET > MIC GAIN and SET > STATION VOL are
  lists, OK lets the knob change a row, holding OK deletes a station. FM's gain goes from -5 to +10.5 dB on this radio.
- Web flasher: the radios in a sidebar at the left, each with its own tasks. The DB25-D PRO is installed the first
  time with RadioFoundry's installer, then updated here. The install shows the radio beside the progress, without the
  map of the program memory.

## 0.12.2

- While PTT transmits, P1 and P2 set the mic gain of the mode on the air, one step each (P1 quieter, P2 louder). It
  takes effect at once, also in FM, and is kept as that mode's MIC GAIN. No key beep goes on the air.

## 0.12.1

- YSF: the line under the values says which data type the call heard came with, HEARING VW and after it HEARD VW. The
  radio receives DN, VW and V/D-1 whatever it is set to send; when a call comes in another one, a message says so once:
  VW HEARD, YOU SEND DN.

## 0.12.0

- With LISTEN on ALL TGS, the DMR page shows the color code and timeslot of the call heard: HEARING CC 3 TS 2, and
  after the call HEARD CC 3 TS 2, as long as the radio stays on that frequency.
- Hold 3 for FREQUENCY SCAN: it sweeps a band and stops on a signal, with its mode and, in DMR, its color code, timeslot,
  talkgroup and ID. SAVE RX ONLY asks for the zone the new channel goes into.
- A sweep no longer leaves the frequency it was on as a mode's own VFO frequency.
- The list of held keys (hold 5) no longer has a row for itself.

## 0.11.1

- The radio remembers the volume of 10 stations. P1 and P2 while one is heard make it quieter or louder, in 3 dB steps up
  to 12 dB, and it is like that every time it is heard: by the ID in DMR, NXDN and P25, by the call sign in DSTAR, M17 and
  YSF. SET > STATION VOL lists them, OK deletes one.
- MIC GAIN in SET is a page with a step for every mode, 1 to 9, and works in FM too. Steps of 3 dB, the top two are +12 and
  +18 dB; 5 is normal. OK tests the microphone without transmitting. A MIC GAIN set before goes to every digital mode.

## 0.10.1

- Tracking a satellite shows where to point the antenna: DIRECTION with the compass point, TILT with the angle, and which
  way to turn and tilt next. Below them the sky from above with the way still to come, and the antenna from the side.
- The time to the highest point, and where the satellite rises, is highest and sets.

## 0.10.0

- FM satellites: hold 9 for the next passes, OK tracks one. The radio goes to FM narrow whatever it was on, with the
  satellite's frequencies and tone, and corrects the Doppler shift. Back gives everything back as it was.
- MY POSITION takes a locator, decimal degrees or degrees, minutes and seconds, for places where the GPS hears nothing.
  DATE AND TIME sets UTC by hand, and the radio's clock is to keep it while the radio is off.
- The site's Satellites tab loads the orbits of up to 10 satellites into the radio, and sets its clock and position.
- The web flasher has a card of its own for firmware from a file: an older EasyDV, the original firmware or a backup.
- The audio waterfall is stronger: ten colors from black over blue, green and yellow to red, more gain, and more of the
  treble.

## 0.9.8

- Audio waterfall in FM: hold 6 for the S meter, again for the waterfall, again for neither. It shows the received audio
  from 0 to 4 kHz and measures the band it takes.

## 0.9.7

- REVERSE in FM: hold # to hear the repeater's input, hold it again to go back. The frequencies are swapped, so PTT is on the
  repeater's output. Another channel, frequency, shift or mode ends it, and the channel itself is not changed.
- The RX tone is ignored in REVERSE, so every station on the input is heard.
- The HOLD KEY list (hold 5) shows it: DMR TG / FM REVERSE.

## 0.9.6

- SHIFT has -5 and +5 MHz in its list, the 70 cm repeater shift in the USA. P1 / P2 step through it too, # changes the sign.

## 0.9.5

- AIR BAND: hold 2 for the FM radio and hold it again for the air band, 108 to 137 MHz in AM. It has 20 stations of its
  own with names of up to 10 characters: hold Menu to save, then type the name.
- Channels are typed by the name they are called: 118.705 tunes 118.700 MHz, 118.710 the 8.33 kHz channel above it.
  P1 / P2 go to the next one, # changes between steps of 25 and 8.33 kHz.
- Back ends FM RADIO and AIR BAND, and the radio is where it was before. Holding 2 changes between the two.

## 0.9.4

- The air band (108 to 137 MHz) is shown as what it is: AM in the top line, the side menu, the channel list and dual
  watch. RECEIVE ONLY stands in place of the TX frequency, and the list has only what counts there: STEP (25 or
  8.33 kHz) and SQUELCH.
- A channel saved from the air band is named AM and marked receive only.

## 0.9.3

- The start screen shows how to begin: SK1 / SK2 go up and down the side menu, holding 5 lists what the held keys do. A
  bar at the bottom runs out in 4 seconds; any key ends it at once and does nothing else.
- SET > START HINTS turns the hints off: the radio then shows the short start screen of before, for 1 second.

## 0.9.2

- P1 and P2 on a stored channel go through all the channels of its zone, whatever their modes, and the side menu follows
  to each one's mode. CHAN lists the channels of the zone with their modes. Dual watch steps the same way.
- Holding Back returns from the VFO to the channel the radio was on, whatever mode the VFO is in.
- The channel's name is shown under the frequency and its zone beside ZONE. POWER left the list: change it with QUICK or
  by holding 7.
- The side menu is narrower: DST, ZONE and SET are the new names of DSTAR, ZONES and SETUP.
- Screen mirror: the website shows the radio's screen on a computer over the programming cable.

## 0.9.1

- The S meter rests at S0 without a signal. It showed the receiver's own noise: several S on every frequency, and over S9
  in FM RADIO. It now measures the noise while nothing is received and leaves it out; readings 12 dB over the noise and
  more are unchanged. The dBm at the lower right are still what the receiver reports.

## 0.9.0

- FM RADIO keeps up to 20 stations under the frequency, sorted by frequency. Holding Menu on the frequency saves the
  station with the name it sends (RDS). On a station, Menu tunes it, P1 and P2 go to the previous and next one, the digits
  type its name, and holding Menu offers to delete it.
- FM RADIO shows the name the station sends. P1 and P2 step 0.1 MHz, and 99.9 MHz is typed 9 9 9.
- Holding 6 shows an S meter with a needle on every mode's page and in FM RADIO, and hides it again, also after a
  restart. S9 is -93 dBm. The values above it scroll.

## 0.8.0

- CHAN lists the stored channels of the mode in use, from every zone: on DMR the DMR channels, on FM the FM channels.
- Holding Back goes from the VFO to a channel of the same mode: the one that A or B was on, else the one the mode was on
  last, else its first. A mode without channels stays in the VFO and says so.
- On a stored channel P1 and P2 step through the channels of its mode, whatever their zone. Dual watch does the same.
- A zone opens on its first channel of the mode in use; if it has none, on its first channel.

## 0.7.0

- Holding 5 lists what every key does when it is held. SK1, SK2, P1 and P2 stand there as they are set in SETUP > KEYS.
  Holding a digit in the list does what it says; a short press on any key closes it.

## 0.6.1

- The broadcast FM radio is on holding 2, on every page and in dual watch. Holding Up scrolls again everywhere.

## 0.6.0

- Dual watch (QUICK > 7) has the look and the theme of the other pages, and so has QUICK while it runs. Before, the
  white and black look of the base firmware came back.
- A and B each remember whether they are on the VFO or on a stored channel, and which one. Dual watch takes both over
  as they are, with the one in use selected, and gives them back when it ends.
- Holding 8 now switches between A and B with their stored channels too. Before, it left a stored channel for the VFO.
  The top line shows A or B behind the channel.
- Dual watch: holding Back switches the selected one between VFO and MEMORY, both ways. SK1 selects A, SK2 selects B,
  and holding 7, 8 and 0 works as without it.
- Holding Up on a mode's page turns the broadcast FM radio on (87.5 to 108 MHz), and off again, back to where the radio
  was. Dual watch goes on afterwards. In lists, holding Up still scrolls.

## 0.5.0

- Holding 8 switches between VFO A and VFO B. Each has its own mode, frequency per mode, talkgroup, tones, power and
  other values, also after a restart. The top line says which one is in use.
- Holding 7 goes to the next power level.

## 0.4.1

- QUICK > 1 POWER walks all five levels, L-, L, M, M+ and H, as the mode's page does. It skipped L- and M+.
- The pictures show the radio's power levels. They showed the simulator's watts.

## 0.4.0

- Holding 0 opens RECENT, the stations heard last. It holds 50 instead of 12, and DSTAR, M17 and YSF are in it too. It
  shows the calls of the mode in use; on FM those of every mode.
- RECENT can be edited: OK on an entry adds or changes its call sign (saved as a contact, if there is room), talks to
  it, or deletes it or the whole list.
- Website: the DMR IDs tab writes call sign and first name from a RadioID.net file into the radio, and nothing else.
- Display > Theme: ORANGE, BLACK/WHITE (white on black) or WHITE/BLACK (black on white). Red and green still mark
  transmit, receive and a low battery.
- The language choice is gone from Display: the radio's screens are in English.
- LAST HEARD keeps the station on P25 and NXDN when its call ends.

## 0.3.2

- The battery charge stands in percent next to the battery at the top right, on every screen. It turns red at 15 %.

## 0.3.1

- The menus keep the new look whatever theme or highlight color is stored in the radio. Before, a stored theme (from
  another firmware, or set under Display) brought the old look back in the settings, the main menu and the talk target.
- Theme, highlight color, filled status bar and Home text color are gone from Display: the new look has its own colors.

## 0.3.0

- Holding Back switches between VFO and MEMORY (the stored channel). The VFO comes up in the same mode, on the
  frequency that mode had last. A channel with edits (`CH3*`) becomes the VFO with them, and the next hold goes back to
  the channel as it is stored. In a menu, holding Back only closes the menu.

## 0.2.1

- The settings (QUICK, then 0), the talk target list (hold # on DMR) and all other menus have the look of the side
  menu: strip, orange title, one card per row, white key row, capitals.
- Holding # outside of DMR, and on CHAN, ZONES and SETUP, says NOT IN USE.
- Messages are black on orange on every screen. One that needs two lines gets them and is no longer cut.

## 0.2.0

- D-STAR is written DSTAR, and the side menu is 8 pixels narrower.
- QUICK (the * key) has the look of the side menu. All four arrow keys work: they walk the tiles, and change a value
  after OK has opened it. P1 and P2 are left and right.
- New start screen.
- The base's pink style is gone. Settings, contacts and the other menus are black, gray and orange too.

## 0.1.0

- First build: side menu, every mode set from the Home screen, zone question when a channel is saved.
