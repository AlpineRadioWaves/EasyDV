# EasyDV for the Radioddity DB25-D PRO

Released with 0.3.0, which runs on the radio with every mode. 0.3.0 is on EasyDV 0.12.2 (the DM-32UV's). Install:
RadioFoundry's installer the first time, then Update in this site's web flasher (choose the DB25-D PRO at the left). The same source tree as the DM-32UV's, with `patches/db25d.patch` on a copy of it
(`tools/build_db25d.sh`), so the DM-32UV's image doesn't change.

![The screens](db25d.png)

## What the patch holds

- Home for the 160x128 panel (`core/ui/ui_side_small.inc`): the whole width for the frequency, the menu as a wheel while P1 and
  P2 turn it, a page for each value, a screen for a digital call; the keys of the front and the hand mic
  (`boards/db25d/board.c`), and no key lock: the mic's held `*` is QUICK (`board.no_key_lock`)
- From the current RadioFoundry: the NAND store that takes the size of the fitted chip (1 or 2 Gbit) and the ID database's
  16 MB range, PTT only from an idle high line, the squelch from the calibration page, the DMR receive level, the power
  levels, the RF pins' mux, and the BK4819 driver
- Each mode's mic gain and the volume of each station (EasyDV 0.11.1) on the small panel: SET > MIC GAIN and SET > STATION
  VOL are lists, OK lets the knob change a row, holding OK deletes a station. The knob on Home sets the volume of the
  station heard (by ID or call sign), the call screen shows it. Under PTT the knob sets the mic gain of the mode on the
  air (`core/ui/ui_app.c`), with no beep
- The knob's press on Home opens ZONES: turn to a zone, press to go there and back to Home (Back leaves it); on a
  value's page the press is the next value, as P3
- VOL held: in FM the squelch on a page of its own (the knob or a digit sets it, OK, B/E or VOL closes it, 6 s without
  a turn too; SQUELCH is no longer among the values P3 walks on the small panel), in NXDN 4800 / 9600, in YSF V/D-1, DN
  and VW in turn, in D-STAR URCALL back to CQCQCQ; DMR, M17 and P25: NOT IN USE
- A key while the display is dark or dimmed only wakes it, also the rest of that key's gesture (`core/ui/ui_wake.h`)
- FM's mic gain on the BK4819 main chip: register 0x7D bits 4:0, 0.5 dB a step around the stock 10
  (`boards/db25d/rfchip_db25d.c`), so -5 to +10.5 dB of the menu's -12 to +18; changed on the air at the next status poll.
  Not measured on the radio. The digital modes scale the samples as on the DM-32UV. No microphone test (no `mic_test`)
- D-STAR transmit through the 4FSK path (`CONFIG_DSTAR_TX_GMSK=n`): the Gaussian one is fitted to the DM-32UV's transmitter

## Not there yet

Broadcast FM, satellites, the frequency scan (hold 3), the audio waterfall, APRS and MDC-1200 tones on FM, the hand mic's speaker. Deviation and spectrum of P25, NXDN, M17 and
D-STAR have not been measured on this radio; D-STAR's transmitted shape is only close to GMSK. The older batches with an FD6818 (D64, D66, D6T) are not supported.

## Build and test

```sh
CROSS=/opt/csky/bin/csky-elf- sh tools/build_db25d.sh     # dist/easydv-db25d-VERSION-install.bin
sh tools/build_db25d.sh test
```

Install over a running RadioFoundry, whose installer has made the backup and put the AMBE codec in its slot:
`stubtool.py PORT --rfoundry-enter --board db25d --write-app IMAGE` from RadioFoundry's `stub/`.
