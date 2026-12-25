#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
# Builds EasyDV for the Baofeng DM-36: the DM-32UV's source tree (tools/build.sh prepare), then patches/dm36.patch on a
# copy of it, so the DM-32UV's image is not touched. The board layer follows RadioFoundry's DM-36 bring-up (#607).
#   CROSS=/path/bin/csky-elf- sh tools/build_dm36.sh     with a C-SKY toolchain you have (tools/build.sh builds one)
#   sh tools/build_dm36.sh prepare | test                only the source tree | the host tests
# The image holds no AMBE codec: the codec slot of the RadioFoundry already in the radio stays as it is.
set -eu
cd "$(dirname "$0")/.."
root=$(pwd)
tree="$root/.work/dm36"
version=$(cat VERSION)	# one version for every radio
jobs=${JOBS:-$(nproc)}
sh tools/build.sh prepare
want=$(cat .work/base/build/current/.easydv patches/dm36.patch | sha256sum)
if [ "$(cat "$tree/.easydv-dm36" 2>/dev/null || true)" != "$want" ]; then
	if [ -e "$tree" ]; then
		echo "$tree is from another state: move it away first" >&2
		exit 1
	fi
	mkdir -p "$tree"
	(cd .work/base/build/current && tar cf - --exclude=./build --exclude=.git .) | (cd "$tree" && tar xf -)
	git -C "$tree" init -q
	git -C "$tree" apply "$root/patches/dm36.patch"
	echo "$want" > "$tree/.easydv-dm36"
fi
[ "${1:-}" = prepare ] && exit 0
if [ "${1:-}" = test ]; then
	cd "$tree/tests/host"
	tests="uiSideTest uiSideSimDm36 txBandsTest preflashTest receiveControlTest modeLevelTest fd6818Test radioCoreTestSide keyassignTest"
	rm -f $tests	# the tree is a copy of the DM-32UV one, its test programs too
	make -j"$jobs" $tests
	cc -std=gnu99 -Wall -Wextra -Werror -I../../core -I../../hal -I. -Iout/gen -DCONFIG_SIDE_MENU=1 -DCONFIG_FM=1 \
		-o inputBurstTest inputBurstTest.c ../../core/input/input_engine.c
	for t in inputBurstTest uiSideTest txBandsTest preflashTest receiveControlTest modeLevelTest fd6818Test radioCoreTestSide keyassignTest; do
		./"$t" > "$root/.work/$t.log" 2>&1 || { cat "$root/.work/$t.log"; exit 1; }
		tail -1 "$root/.work/$t.log"
	done
	# the side menu without P1 / P2 (boards/dm36/tests/host.mk)
	side="--geom 240x320i10x5 --map M --scale 1 --out /dev/null --script"
	./uiSideSimDm36 $side "expect:shows=KNOB_CHAN enc+ expect:shows=CH4 enc- expect:shows=CH3 \
		rx:2620001,262,g,OE4JHW_Hans wait:200 expect:shows=KNOB_VOLUME enc+ enc+ wait:100 expect:shows=+6_dB rxend wait:300 \
		pttdown wait:200 expect:shows=KNOB_MIC_GAIN enc+ expect:toast=MIC_GAIN_DMR_6 enc- enc- expect:toast=MIC_GAIN_DMR_4 pttup" \
		> "$root/.work/uiSideSimDm36.log" 2>&1 || { cat "$root/.work/uiSideSimDm36.log"; exit 1; }
	./uiSideSimDm36 $side "down expect:hides=P1/P2" > "$root/.work/uiSideSimDm36.log" 2>&1 ||
		{ cat "$root/.work/uiSideSimDm36.log"; exit 1; }
	echo "uiSideSimDm36: the knob in place of P1 / P2 passed"
	exit 0
fi
CROSS=${CROSS:-$root/.work/base/toolchain/bin/csky-elf-}
time=$(git log -1 --format=%ct 2>/dev/null || date +%s)
make -C "$tree" -j"$jobs" BOARD=dm36 "CROSS=$CROSS" "GITVERSION=easydv-$version" GITDIRTY= "RFOUNDRY_GIT_TIME=$time" \
	RFOUNDRY_PRESET=custom LTO=1 CONFIG_SIDE_MENU=y CONFIG_M17=y CONFIG_DSTAR=y CONFIG_MDC1200=y CONFIG_MONITOR_SCAN=y \
	CONFIG_CW=y CONFIG_SCREEN_MIRROR=y CONFIG_SATELLITE_TLE=y CONFIG_NET_HTTP=n CONFIG_SFR=n CONFIG_LANG_ES=n CONFIG_LANG_IT=n \
	CONFIG_LANG_FR=n CONFIG_LANG_ZH=n CONFIG_DMR_PRIVACY=n CONFIG_P25_DES=n CONFIG_NXDN_SCRAMBLER=n CONFIG_AIR_AES=n \
	CONFIG_DMR_IP_GATEWAY=n CONFIG_NET_PPP=n CONFIG_NET_TCP=n CONFIG_NET_KISS=n CONFIG_MDNS=n CONFIG_TFTP=n CONFIG_TFTP_IDDB=n \
	CONFIG_DMR_CONTROL_STATION=n CONFIG_SNMP=n all stack-check
mkdir -p dist
python3 tools/check_flags.py "$tree/build/dm36/rfoundry_dm36.elf" "$CROSS"	# tools/check_flags.py
cp "$tree/build/dm36/rfoundry_dm36.bin" "dist/easydv-dm36-$version.bin"
(cd dist && sha256sum "easydv-dm36-$version.bin" > "SHA256SUMS.dm36")
echo "dist/easydv-dm36-$version.bin: the application from 0x0300C000, without the AMBE codec"
