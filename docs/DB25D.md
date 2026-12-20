# EasyDV for the Radioddity DB25-D PRO

Test version, **not yet run on a radio**. The same source tree as the DM-32UV's, with `patches/db25d.patch` on a copy of it
(`tools/build_db25d.sh`), so the DM-32UV's image doesn't change.

![The screens](db25d.png)

## What the patch holds

- The side menu on the 160x128 panel (`ui_side.c`: `SMALL(big, small)`), the keys of the front and the hand mic
  (`boards/db25d/board.c`), and no key lock: the mic's held `*` is QUICK (`board.no_key_lock`)
- From the current RadioFoundry: the NAND store that takes the size of the fitted chip (1 or 2 Gbit) and the ID database's
  16 MB range, PTT only from an idle high line, the squelch from the calibration page, the DMR receive level, the power
  levels, the RF pins' mux, and the BK4819 driver
- D-STAR transmit through the 4FSK path (`CONFIG_DSTAR_TX_GMSK=n`): the Gaussian one is fitted to the DM-32UV's transmitter

## Not there yet

Broadcast FM, satellites, the audio waterfall, APRS and MDC-1200 tones on FM, the hand mic's speaker. M17 and D-STAR are built in,
but nobody has received or transmitted them on this radio; D-STAR's transmitted shape is only close to GMSK. Transmit in P25 and
NXDN is not measured on it either. The older batches with an FD6818 (D64, D66, D6T) are not supported.

## Build and test

```sh
CROSS=/opt/csky/bin/csky-elf- sh tools/build_db25d.sh     # dist/easydv-db25d-VERSION-install.bin
sh tools/build_db25d.sh test
```

Install over a running RadioFoundry, whose installer has made the backup and put the AMBE codec in its slot:
`stubtool.py PORT --rfoundry-enter --board db25d --write-app IMAGE` from RadioFoundry's `stub/`.
