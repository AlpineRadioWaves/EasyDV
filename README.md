# EasyDV

Multimode firmware for the **Baofeng DM-32UV** that you can use without programming it first: pick a mode, type a
frequency, talk. By OE4JHW.

![The ten pages of the side menu](docs/modes.png)

> **Experimental: version 0.1 has not run on a real radio yet.** It builds without warnings, and its screens and
> logic pass the tests on a PC. Nobody has checked receive, transmit or audio with it. Back up your radio first, and
> make the first transmissions at low power into a dummy load. You use it at your own risk and within your license.

## What is different

EasyDV is [DM32-nxdn-p25](https://github.com/donttellmeimcute/DM32-nxdn-p25) (built on RadioFoundry) with a new Home
screen. The radio part, the modems and all the other menus are theirs.

- The side menu is always visible: DMR, D-STAR, FM, M17, NXDN, P25, YSF, then CHAN, ZONES and SETUP.
- **SK1** goes up and **SK2** goes down. The radio changes mode 0.4 s after the last press. These two short presses
  can't be reassigned; holding them can.
- Every value is set on the Home screen: frequency, shift, timeslot, talkgroup, color code, tones, NAC, RAN, DG-ID,
  CAN, call signs, routes. Each mode remembers its own frequency.
- A stored channel is never changed by accident. You edit a copy (shown as `CH3*`), and it is saved only when you ask.

## Keys

| Key | What it does |
|---|---|
| SK1 / SK2 | side menu up / down |
| SK1 / SK2 held | monitor / scan (can be reassigned in SETUP > KEYS) |
| Up / Down | next value on the page |
| P1 / P2 | change the value; on a stored channel's frequency: previous / next channel |
| P1 / P2 held | previous / next zone |
| 0-9 | type the value. `4 3 8 9 5` and Menu is 438.950 MHz; call signs are typed as on a phone |
| Menu | open a list, confirm |
| Menu held | save |
| Back | delete a digit, go back |
| # | change the sign of the shift |
| * | quick settings; on the P25 NAC: A to F |

The shift is set for you on the usual repeater outputs in Austria and Germany: 145.575 to 145.79375 MHz gets
-600 kHz, 438.650 to 439.425 MHz gets -7.6 MHz. Change it under SHIFT if your repeater differs.

## Saving

![Typing a frequency, the save question, the zone question](docs/save.png)

Hold Menu. If you changed a stored channel, the radio asks: **save as new**, **overwrite** or **undo edits**. A new
channel always asks **which zone** it goes in, with `+ NEW ZONE` at the end of the list. If the zone is full or can't
be written, no channel is left behind and the radio says so.

## Install

1. Read the codeplug with your CPS and keep the file. Let the flasher make its full backup too: it holds your radio's
   calibration, which can't be downloaded anywhere.
2. Get `firmware/easydv-0.1.0-dm32uv.bin` from this repository.
3. Switch the radio off, hold **PTT + SK1** and switch it on. The LED turns green.
4. Open the [web flasher](https://donttellmeimcute.github.io/dm32-web-cps-flasher/) in desktop Chrome or Edge and
   choose to use your own firmware build.
5. The flasher takes the AMBE codec from your own radio, or from the original Baofeng firmware file you give it.
6. Under SETUP, enter your call sign and DMR ID before you transmit in a digital mode.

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

## Known limits

- Dual watch and hotspot mode still show the base's own Home screen.
- A changed YSF type can be saved only from the VFO; on a stored channel use the channel editor.
- The satellite, HTTP and single-frequency repeater features of the base are left out.

## Credits and license

- [RadioFoundry](https://github.com/RadioFoundry/RadioFoundry), the RadioFoundry Authors (MIT, `licenses/`)
- [DM32-nxdn-p25](https://github.com/donttellmeimcute/DM32-nxdn-p25), donttellmeimcute, lyra XE1POC and contributors
  (GPL-3.0-or-later). Its sources and their licenses: `licenses/base-sources.md`
- EasyDV: Copyright (c) 2026 OE4JHW, GPL-3.0-or-later, see `LICENSE`
