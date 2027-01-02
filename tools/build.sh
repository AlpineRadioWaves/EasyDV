#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
# Builds the EasyDV image: the pinned base (BASE) with its own patches, then patches/easydv.patch and overlay/.
#   CROSS=/path/bin/csky-elf- sh tools/build.sh     with a C-SKY toolchain you have
#   sh tools/build.sh                               builds the toolchain first (an hour or so)
#   sh tools/build.sh prepare | test                only the source tree | the host tests
# The image holds no AMBE codec: the web flasher takes it from your own radio.
set -eu
cd "$(dirname "$0")/.."
root=$(pwd)
base="$root/.work/base"
tree="$base/build/current"
url=${BASE_URL:-https://github.com/donttellmeimcute/DM32-nxdn-p25.git}
pin=$(cat BASE)
version=$(cat VERSION)
jobs=${JOBS:-$(nproc)}

if [ ! -d "$base/.git" ]; then
	mkdir -p "$base"
	git -C "$base" init -q
	git -C "$base" remote add origin "$url"
fi
if [ "$(git -C "$base" rev-parse -q --verify HEAD || true)" != "$pin" ]; then
	git -C "$base" fetch -q --depth 1 origin "$pin"
	git -C "$base" checkout -q "$pin"
fi

if [ -z "${CROSS:-}" ] && [ "${1:-}" != prepare ] && [ "${1:-}" != test ]; then
	CROSS="$base/toolchain/bin/csky-elf-"
	if [ ! -x "${CROSS}gcc" ]; then
		(cd "$base" && SOURCES_ONLY=research/toolchain JOBS=$jobs sh tools/bootstrap_toolchain.sh &&
			SOURCES_ONLY=research/toolchain JOBS=$jobs sh tools/bootstrap_newlib.sh)
	fi
fi

# The base's own tool makes the tree. Its make step is not wanted here: MAKEFLAGS=n only prints it
stamp="$tree/.easydv"
want=$(cat BASE patches/easydv.patch patches/rf-backport.patch $(find overlay -type f | sort) | sha256sum)
if [ "$(cat "$stamp" 2>/dev/null || true)" != "$want" ]; then
	(cd "$base" && MAKEFLAGS=n python3 tools/build_current.py --lto --lang en --cross "${CROSS:-csky-elf-}" > "$root/.work/prepare.log" 2>&1) || {
		tail -20 "$root/.work/prepare.log"
		exit 1
	}
	git -C "$tree" apply "$root/patches/easydv.patch"
	# fixes taken from a newer RadioFoundry than the base pins (the PR numbers are in the patch's comments)
	git -C "$tree" apply "$root/patches/rf-backport.patch"
	cp -R overlay/. "$tree/"
	echo "$want" > "$stamp"
fi
[ "${1:-}" = prepare ] && exit 0

if [ "${1:-}" = test ]; then
	cd "$tree/tests/host"
	make -j"$jobs" uiSideTest radioCoreTestSide radioListenBandsTestSide modeLevelTest fd6818Test audioFallTest aprsRadioFallTest satelliteSideTest radioCoreTestSat satelliteServiceTest radioCoreTest uiFlowTest keyassignTest zoneEditTest
	# the 1750 Hz key under the PTT (overlay/tests/host/inputBurstTest.c), with the side menu's switches
	cc -std=gnu99 -Wall -Wextra -Werror -I../../core -I../../hal -I. -Iout/gen -DCONFIG_SIDE_MENU=1 -DCONFIG_FM=1 \
		-o inputBurstTest inputBurstTest.c ../../core/input/input_engine.c
	# SSTV's receiver against its own generator (overlay/tests/host/sstvTest.c)
	cc -std=gnu99 -O2 -Wall -Wextra -Werror -I../../core -I../../hal -I. -Iout/gen -DCONFIG_SIDE_MENU=1 -DCONFIG_APRS=1 \
		-DCONFIG_FM=1 -o sstvTest sstvTest.c ../../core/aprs/sstv.c
	# the side menu's AUTO with FM (overlay/tests/host/radioCoreTest.c): radioCoreTestSide with the monitor scan
	eval "$(make -s -B -n radioCoreTestSide | sed 's/-o radioCoreTestSide /-DCONFIG_MONITOR_SCAN=1 -o radioCoreTestSideAuto /')"
	for t in sstvTest inputBurstTest radioCoreTestSideAuto uiSideTest radioCoreTestSide radioListenBandsTestSide modeLevelTest fd6818Test audioFallTest aprsRadioFallTest satelliteSideTest radioCoreTestSat satelliteServiceTest radioCoreTest uiFlowTest keyassignTest zoneEditTest; do
		./"$t" > "$root/.work/$t.log" 2>&1 || { cat "$root/.work/$t.log"; exit 1; }
		tail -1 "$root/.work/$t.log"
	done
	exit 0
fi

id=$(git rev-parse HEAD 2>/dev/null || echo 0000000000000000000000000000000000000000)
time=$(git log -1 --format=%ct 2>/dev/null || date +%s)
# Amateur radio only (0.14.1): no encryption or scrambling, and no IP gateway (IP over DMR) with the network on the
# programming cable it carries (PPP, TCP, KISS, mDNS, TFTP, control station, SNMP)
set -- -C "$tree" BOARD=dm32 "CROSS=$CROSS" "GITVERSION=easydv-$version" GITDIRTY= "RFOUNDRY_GIT_TIME=$time" \
	RFOUNDRY_PRESET=custom LTO=1 CONFIG_SIDE_MENU=y CONFIG_M17=y CONFIG_DSTAR=y CONFIG_MDC1200=y CONFIG_MONITOR_SCAN=y \
	CONFIG_CW=y CONFIG_SCREEN_MIRROR=y CONFIG_SATELLITE_TLE=y CONFIG_NET_HTTP=n CONFIG_SFR=n CONFIG_LANG_ES=n CONFIG_LANG_IT=n \
	CONFIG_LANG_FR=n CONFIG_LANG_ZH=n CONFIG_DMR_PRIVACY=n CONFIG_P25_DES=n CONFIG_NXDN_SCRAMBLER=n CONFIG_AIR_AES=n \
	CONFIG_DMR_IP_GATEWAY=n CONFIG_NET_PPP=n CONFIG_NET_TCP=n CONFIG_NET_KISS=n CONFIG_MDNS=n CONFIG_TFTP=n CONFIG_TFTP_IDDB=n \
	CONFIG_DMR_CONTROL_STATION=n CONFIG_SNMP=n
make -j"$jobs" "$@" all stack-check
# no compare flag used after a call (tools/check_flags.py: the compiler can do that)
python3 tools/check_flags.py "$tree/build/dm32/rfoundry_dm32.elf" "$CROSS"
mkdir -p dist
cp "$tree/build/dm32/rfoundry_dm32.bin" "dist/easydv-dm32uv-$version.bin"
(cd dist && sha256sum "easydv-dm32uv-$version.bin" > SHA256SUMS)
echo "dist/easydv-dm32uv-$version.bin (commit $id), without the AMBE codec"
