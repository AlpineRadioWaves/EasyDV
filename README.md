# EasyDV

Multimode firmware for the **Baofeng DM-32UV** that you can use without programming it first: pick a mode, type a
frequency, talk. By OE4JHW.

**[Website with web flasher](https://alpineradiowaves.github.io/EasyDV/)**

Also for the **Radioddity DB25-D PRO** (EasyDV 0.14.8, as on the DM-32UV): the same modes and the same idea on its 160x128
screen, worked with the knob. In the web flasher choose the radio at the left. See [docs/DB25D.md](docs/DB25D.md).

And for the **Baofeng DM-36** (EasyDV 0.14.8, as on the DM-32UV): the DM-32UV's EasyDV, with the channel
knob where the DM-32UV has P1 / P2. It is installed with the web flasher (choose the DM-36 at the left) or with
RadioFoundry's tools on the computer. See [docs/DM36.md](docs/DM36.md).

![The ten pages of the side menu](docs/modes.png)

> **Before you flash:** back up your radio, and make the first transmission at low power into a dummy load. You use
> this firmware at your own risk and within your license.

## What is different

EasyDV is made for amateur radio. It has no encryption (not allowed on the amateur bands) and no DMR over IP; the
room they took goes to new features.

EasyDV is [DM32-nxdn-p25](https://github.com/donttellmeimcute/DM32-nxdn-p25) (built on RadioFoundry) with a new Home
screen. The radio part, the modems and all the other menus are theirs.

- The side menu is always visible: AUTO, then DMR, DST (D-STAR), FM, M17, NXDN, P25, YSF, then CHAN, ZONE and SET.
- **SK1** goes up and **SK2** goes down. The radio changes mode 0.4 s after the last press. These two short presses
  can't be reassigned; holding them can.
- Every value is set on the Home screen: frequency, shift, timeslot, talkgroup, color code, tones, NAC, RAN, DG-ID,
  CAN, call signs, routes. In the VFO the frequency (and its shift) stays when
  you change the mode.
- A stored channel is never changed by accident. You edit a copy (shown as `CH3*`), and it is saved only when you ask.
- Changing the mode never changes the frequency, nor goes between VFO and channel. On a channel the new mode is its
  copy (`CH3*`) on the channel's frequency; holding Back goes to the VFO, holding it again back to the channel as stored.

## Keys

| Key | What it does |
|---|---|
| SK1 / SK2 | side menu up / down |
| SK1 / SK2 held | monitor / scan (can be reassigned in SET > ALL SETTINGS > Keys) |
| Up / Down | next value on the page |
| P1 / P2 | change the value; on a stored channel's frequency: previous / next channel of the zone, and the menu follows to its mode |
| P1 / P2 held | previous / next zone |
| STEP (VFO) | the step P1 / P2 take on the frequency: AUTO or 2.5 to 100 kHz, e.g. 5 kHz for repeaters off the grid |
| P1 / P2 while PTT transmits | mic gain of the mode on the air, quieter / louder, kept as its SET > MIC GAIN |
| SK1 while PTT transmits (FM) | the 1750 Hz tone for repeaters that open with it, for as long as SK1 is held |
| 0-9 | type the value. `4 3 8 9 5` and Menu is 438.950 MHz; call signs are typed as on a phone |
| Menu | open a list, confirm |
| Menu held | save |
| 2 held | FM RADIO (broadcast), again: AIR BAND, again: FM RADIO. Back ends them |
| 3 held | SIGNAL FINDER: sweep a band, see the mode, color code, timeslot and talkgroup found, save it as an RX-only channel |
| 5 held | list of what every key does when it is held |
| 9 held | TOOLS: satellites, SIGNAL FINDER, APRS, Morse and more |
| 6 held | S meter with a needle, again: audio waterfall (FM), again: off |
| 7 held | next power level: L-, L, M, M+, H |
| 8 held | A / B. Each is on its VFO or on a stored channel, with its own mode, frequencies and values |
| 0 held | RECENT: the stations heard last, 50 in all. Menu adds or changes a call sign, or deletes entries |
| Back | delete a digit, go back |
| Back held | switch between VFO and the stored channel it was on (MEMORY); in a menu: back to Home |
| # | change the sign of the shift |
| # held | FM: REVERSE, hear the repeater's input, and back. DMR: pick whom to call |
| * | QUICK settings: the four arrows walk the tiles, Menu changes one; on the P25 NAC: A to F |

![Start screen, QUICK, dual watch and the held keys](docs/quick.png)

The start screen shows these hints for 4 seconds; any key ends it sooner. SET > ALL SETTINGS > Display > Start hints OFF gives the short one.

`* 7` starts dual watch with A and B as they are. SK1 selects A, SK2 selects B, Back held switches the selected one
between VFO and MEMORY, and Back twice ends it.

The shift is set for you on the usual repeater outputs in Austria and Germany: 145.575 to 145.79375 MHz gets
-600 kHz, 438.650 to 439.425 MHz gets -7.6 MHz. Change it under SHIFT if your repeater differs.
The SHIFT list has 0.6, 5 and 7.6 MHz, up and down, and -9.4 MHz (for hotspots). 5 MHz is the usual one on 70 cm in the USA. You can also type any other shift in kHz.

## FM radio

![Stations in FM RADIO, the S meter](docs/radio.png)

Hold 2. Type the frequency (`9 9 9` and Menu is 99.9 MHz) or step it with P1 / P2. Hold Menu to save the station; it gets
the name it sends by RDS. The stations, 20 at most, stand under the frequency: Down goes there, Menu tunes, P1 / P2 go
to the previous / next one, the digits type another name, and holding Menu offers to delete it.

## STEP in the VFO

![STEP in the FM VFO, and its list](docs/images/vfo-step.png)

Every mode's VFO has STEP under SHIFT: how far P1/P2 move the frequency. AUTO is 25 kHz on WIDE and 12.5 kHz on
NARROW; 2.5, 5, 6.25, 8.33, 10, 12.5, 20, 25, 50 and 100 kHz are the others. Repeaters off the usual grid, on 5 or
6.25 kHz, are then a few presses away. It is the same setting as VFO STEP in the main menu. A stored channel has no
STEP: there P1/P2 go through the zone.

## AUTO: every digital mode on one frequency

On a multimode repeater you never know which mode is on the air. AUTO, the side menu's first row, listens on the
frequency the radio was on (or one typed in) for DMR, P25, NXDN, YSF, M17 and D-STAR in turn. A mode heard for 1.5 s
turns green in the side menu, and the radio goes to it with the frequency and shift; DMR with the color code and
timeslot heard; P25 with the NAC, NXDN with the RAN, YSF with the DG-ID and type, M17 with the CAN. While it is in that mode and will come back (HANG TIME), the AUTO row is framed in orange. A repeater keyed up for a moment does not count. Menu on AUTO opens its settings:

| Setting | What it does |
|---|---|
| AUTO SWITCH | goes to the mode heard by itself |
| CONFIRM FIRST | asks first: YSF HEARD - SWITCH? |
| HANG TIME | 10, 30 or 60 s, or STAY: how long the radio stays in that mode after the last reception or transmission before AUTO searches every mode again |

AUTO does not transmit. The bottom of the page shows the mode it tries and whether that mode's decoder has a sync.
**AUTO does not work 100 % of the time.** It can find a mode, but it may not, and finding it can take a while: if a
transmission is already running when AUTO listens for its mode, 10 seconds or more can pass before it is recognized.
Whether and how fast it works depends on reception and signal strength. FM is not one of them: a carrier that no decoder takes could as well be an interferer.

![AUTO: listening, YSF heard, its settings, CONFIRM FIRST](docs/auto.png)

## DMR: what is heard, and SIGNAL FINDER

![HEARING with color code and timeslot, a signal found, the zone it is saved in](docs/scan.png)

With LISTEN on ALL TGS the radio hears every talkgroup, every color code and both timeslots. The line under the zone
then says which ones the call came with: HEARING CC 3 TS 2, after the call HEARD CC 3 TS 2.

In P25 with NAC on ANY the radio hears every NAC and shows the one heard: HEARING NAC 293. OK on NAC takes it for
receiving and sending.

Hold 3 for SIGNAL FINDER. Set SCAN LOW and SCAN HIGH around the frequencies you want, MODE to DIGITAL if you like, then
START SWEEP. On a signal it stops and shows the mode, and in DMR the color code, timeslot, talkgroup and ID as soon as they
are received. SAVE RX ONLY asks for the zone and stores a receive-only channel with them. Back ends the sweep and
gives the radio back as it was.

Three tools in TOOLS sound alike. The line at the bottom of TOOLS says what the one you are on does:

| Tool | What it does |
|---|---|
| SCAN | the usual scan: goes through the zone's channels, or the VFO between SCAN LOW and SCAN HIGH, in the mode set, and stops on a signal so you hear it. The knob turns the direction |
| SIGNAL FINDER | sweeps a band, finds out the mode of every signal and lists them, with color code, timeslot and talkgroup in DMR. A finding can be saved as an RX-only channel. It is for finding out what is on a band |
| FREQ READER | reads another radio held close: press its PTT a few centimetres away and the frequency and the CTCSS/DCS tone are shown, to be taken over. FM, in the band the radio is on |

**BANDSCOPE** (TOOLS) shows 64 steps around the frequency in use: the bars are the last sweep, the waterfall the ones before it, the newest at the top. Turn the knob (or up / down) to put the cursor on a signal and press OK: the radio goes there, in the mode in use. 1 and 3 make the steps narrower or wider (12.5 to 100 kHz, 0.8 to 6.4 MHz across); past an edge the range moves along. It is not an SDR: the receiver goes from step to step, about 2 s a sweep, and you hear nothing while it sweeps.

**MESSENGER** (TOOLS) is a chat with each station or talk group, as on a phone. A message goes by DMR (a text message to a DMR ID; type a call sign and the radio finds its ID in the ID database) or by APRS (a message to a call sign, acknowledged); ours are blue for DMR and green for APRS, the ones received gray. One check: sent; two: delivered. In a chat the keys type as on a phone (held: the digit), OK sends, Back deletes, # puts in a quick text, * changes between DMR and APRS; in the list * starts a new chat and # twice deletes one. A new message sounds NM in Morse and shows who wrote it. The quick texts (up to 10) are set in the codeplug editor's Radio tab. The chats are kept only until the radio is switched off.

**APRS RADAR** (TOOLS, DM-32UV and DM-36) shows the APRS stations heard with a position around your own, north up: moving ones green with an arrow their way, the others blue, the chosen one orange with its distance, direction, speed and course. Left / right (or the knob) choose a station, nearest first; * changes the range (2, 5, 10, 25, 50, 100 km); OK shows its details, where # starts a chat with it by APRS. Your position comes from the GPS, or from the position set by hand (TOOLS > POSITION).

**SSTV** (TOOLS, DM-32UV and DM-36) receives and sends pictures on the FM frequency you are on: Robot 36, Martin M1, Scottie S1 and PD120. Receiving, AUTO picks the mode from the VIS code at the picture's start (or choose one with *: then it also starts at a sync pulse); the picture comes in line by line in full colour and stays until the next one, OK stops or clears it. # goes to sending: a test card with your call sign, locator and the date over colour bars; * chooses the mode, OK keys the radio and sends it (Robot 36 takes 36 seconds, Martin M1 almost two minutes: mind the time-out timer). The picture is shown 240 × 180 pixels and not kept after it.

## FM satellites

![The next passes, a satellite tracked, the position and the time](docs/sat.png)

Load the orbits with the [Satellites tab](https://alpineradiowaves.github.io/EasyDV/#satellites) and hold 9, then choose SATELLITE. The radio
predicts with its own orbit model, for FM satellites and half duplex. Renew the orbits every week or two.

## Audio waterfall

![The audio waterfall in FM](docs/fall.png)

Hold 6 twice on an FM channel or VFO. It shows the received audio from 0 to 4 kHz, the newest at the top, and measures the
band the audio takes: what is within 26 dB of its strongest part. This is the audio after the FM demodulator, not the
bandwidth on the air. It stands still while the squelch is closed. Digital modes, the air band and FM RADIO don't hand over
this audio: the S meter shows there. While it is on, the receiver doesn't sleep to save battery.

## Which RF section

The DM-32UV is built with two different RF sections. SET > ALL SETTINGS > Advanced > About shows which one a radio has:
RF SECTION A (the older one) or B (the newer one, also in the DM-36). A dash means neither set-up locked at start-up,
and the radio then does not transmit. From 0.13.12, radios with A receive FM with CTCSS without hum, and DMR cleaner
on strong signals (fixes taken from a newer RadioFoundry).

## MDC-1200 IDs

Some FM radios send their unit ID as a short data burst when PTT is pressed or released. SET > MDC ID shows it on every FM
frequency, in the VFO too: HEARING MDC ID 0644 while it is received, LAST MDC ID 0644 afterwards. It is off from the start. While it is
on, the receiver doesn't sleep in FM to save battery. A stored channel can also decode by itself: MAIN MENU > CHANNELS, ID TYPE
MDC-1200 and DECODE IDS.

## Air band

![Stations in AIR BAND](docs/air.png)

Hold 2 in FM RADIO. The air band, 108 to 137 MHz, is received in AM; there is no transmitting. Type a channel as it is
called: `1 1 8 7 0 5` and Menu is the 8.33 kHz channel 118.705. P1 / P2 go to the next channel, # changes between steps of
25 and 8.33 kHz. Hold Menu to save it, then type its name. The 20 stations work as those of FM RADIO do. In some countries
listening to the air band is not allowed: check the rules where you are.

## Saving

![Typing a frequency, the save question, the zone question](docs/save.png)

Hold Menu. If you changed a stored channel, the radio asks: **save as new**, **overwrite** or **undo edits**. A new
channel always asks **which zone** it goes in, with `+ NEW ZONE` at the end of the list. If the zone is full or can't
be written, no channel is left behind and the radio says so.

## Codeplug editor

The **Codeplug** tab of the [website](https://alpineradiowaves.github.io/EasyDV/#codeplug) edits zones, channels of every
mode, talk groups and RX lists in a spreadsheet, imports and exports CSV and CHIRP files, and reads and writes the radio
over the programming cable. Before writing it reads the radio again, sends only what differs and checks it; settings,
VFOs, FM stations and the DMR ID database stay as they are (`tests/codeplug.test.mjs` checks this against the firmware's
own code). Nothing is uploaded.

## Screen mirror

The **Screen Mirror** tab of the [website](https://alpineradiowaves.github.io/EasyDV/#mirror) shows the radio's screen on
a computer over the programming cable, full screen or saved as a picture. The radio sends only the rows that changed
(`core/debuglink/dl_mirror.c`, `CONFIG_SCREEN_MIRROR`, about 0.6 KB), and nothing while no computer asks
(`tests/mirror.test.mjs`).

## DMR and NXDN IDs

The **DMR/NXDN IDs** tab of the [website](https://alpineradiowaves.github.io/EasyDV/#ids) puts RadioID.net's
user.csv (DMR) and nxdn.csv (NXDN) into the radio, as one database. Only the call sign and the first name are stored, 16 characters at most; the radio has about 7 MB for them. It
writes the ID database's own memory area and nothing else (`tests/ids.test.mjs` checks this against the firmware's
code). It knows the DM-32UV and the DB25-D PRO. A call sign you add in RECENT is saved as a contact, of which the radio holds 1024.

With the database goes a call sign index, so the radio also finds the name for a call sign heard in D-STAR, M17 and YSF
(the call sign as sent, nothing taken off). It takes about 6 bytes an entry, a third of the room. A database written
before EasyDV 0.14.2 has no index: write it again for these names.

## Install

1. Read the codeplug with your CPS and keep the file. Let the flasher make its full backup too: it holds your radio's
   calibration, which can't be downloaded anywhere.
2. Open the [web flasher](https://alpineradiowaves.github.io/EasyDV/#flasher) in desktop Chrome or Edge and choose
   Install. It brings the firmware with it.
3. Follow the steps on the page. Save the backup when it offers it.
4. The flasher takes the AMBE codec from your own radio, or from the original Baofeng firmware file you give it.
5. Under SET, enter your call sign, and your DMR ID under RADIO IDS, before you transmit in a digital mode.

**Your channels stay.** Coming from the original firmware, the flasher converts channels, zones, contacts, RX group
lists, DMR ID and boot text for EasyDV; the original codeplug stays in the radio's memory. Scan lists, menu and key
settings, squelch, TX timeout, roaming, GPS and APRS settings, encryption keys and the DMR ID database are not carried
over.

To go back, restore the backup or flash the original Baofeng firmware.

**About the codec.** DMR and NXDN voice need the AMBE codec. It belongs to DVSI and Baofeng, so it is not in this
repository or in the image. Without it, FM and P25 still have audio. Please don't add codec files, stock firmware or
radio dumps in pull requests.

## Build

```sh
sh tools/build.sh                                  # builds the C-SKY compiler first, then the image
CROSS=/opt/csky/bin/csky-elf- sh tools/build.sh    # with a compiler you have
sh tools/build.sh test                             # the tests on the PC
```

The script fetches the base at the commit in `BASE`, then adds `patches/easydv.patch` and the files in `overlay/`.
The side menu is `overlay/core/ui/ui_side.c`. The GitHub workflow does the same and makes a release for each `v*` tag.

## Website

`index.html` and `site/` are the page, `flasher/` is the web flasher. GitHub Pages serves them from the `main` branch.
`tools/make_site.py` copies the flasher from its project and cuts it down to the DM-32UV; after a new build,
`python3 tools/make_site.py release` puts the image, its manifest and the checksum in place. Practice without a radio:
`#flasher&sim=dm32-stock`.

## Known limits

- Dual watch and hotspot mode still show the base's own Home screen.
- A changed YSF type can be saved only from the VFO; on a stored channel use the channel editor.
- The satellite, HTTP and single-frequency repeater features of the base are left out.

## Credits and license

- [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry), the RadioFoundry Authors (MIT, `licenses/`)
- [DM32-nxdn-p25](https://github.com/donttellmeimcute/DM32-nxdn-p25), donttellmeimcute, lyra XE1POC and contributors
  (GPL-3.0-or-later). Its sources and their licenses: `licenses/base-sources.md`
- [dm32-web-cps-flasher](https://github.com/donttellmeimcute/dm32-web-cps-flasher), the RadioFoundry Authors and lyra
  XE1POC (MIT, `flasher/LICENSE`): the web flasher
- WaveX Codeplug Editor by OE4JHW, after RadioFoundry's editor (MIT): the codeplug editor (`site/codeplug.js`, `site/cps-*.js`)
- [Open25-DM32](https://github.com/tylerwatt12/Open25-DM32), tylerwatt12 KD8ZMM (GPL-3.0)
- The name on the start screen is set in JetBrains Mono (OFL 1.1, `licenses/JetBrainsMono-OFL.txt`)
- EasyDV: Copyright (c) 2026 OE4JHW, GPL-3.0-or-later, see `LICENSE`
