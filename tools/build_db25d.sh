#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 OE4JHW (EasyDV)
# Builds EasyDV for the Radioddity DB25-D PRO: the DM-32UV's source tree (tools/build.sh prepare), then patches/db25d.patch
# on a copy of it, so the DM-32UV's image is not touched.
#   CROSS=/path/bin/csky-elf- sh tools/build_db25d.sh     with a C-SKY toolchain you have (tools/build.sh builds one)
#   sh tools/build_db25d.sh prepare | test                only the source tree | the host tests
# The image holds no AMBE codec: the codec slot of the RadioFoundry already in the radio stays as it is.
set -eu
cd "$(dirname "$0")/.."
root=$(pwd)
tree="$root/.work/db25d"
version=$(cat VERSION)	# one version for every radio
jobs=${JOBS:-$(nproc)}
sh tools/build.sh prepare
want=$(cat .work/base/build/current/.easydv patches/db25d.patch | sha256sum)
if [ "$(cat "$tree/.easydv-db25d" 2>/dev/null || true)" != "$want" ]; then
	if [ -e "$tree" ]; then
		echo "$tree is from another state: move it away first" >&2
		exit 1
	fi
	mkdir -p "$tree"
	(cd .work/base/build/current && tar cf - --exclude=./build --exclude=.git .) | (cd "$tree" && tar xf -)
	git -C "$tree" init -q
	git -C "$tree" apply "$root/patches/db25d.patch"
	echo "$want" > "$tree/.easydv-db25d"
fi
[ "${1:-}" = prepare ] && exit 0
if [ "${1:-}" = test ]; then
	cd "$tree/tests/host"
	tests="uiSideDb25dTest uiSideTest modeLevelTest uiWakeTest keyassignTest settingsTest codeplugTest nandSectorsTest nandBlocksTest nandStoreTest
		sharedPttTest plugPttTest sqlRssiTest bk4819Test db25dCalTest bootDb25dTest"
	rm -f $tests	# the tree is a copy of the DM-32UV one, its test programs too
	make -j"$jobs" $tests
	for t in $tests; do
		./"$t" > "$root/.work/$t.log" 2>&1 || { cat "$root/.work/$t.log"; exit 1; }
		tail -1 "$root/.work/$t.log"
	done
	exit 0
fi
CROSS=${CROSS:-$root/.work/base/toolchain/bin/csky-elf-}
time=$(git log -1 --format=%ct 2>/dev/null || date +%s)
make -C "$tree" -j"$jobs" BOARD=db25d "CROSS=$CROSS" "GITVERSION=easydv-$version" GITDIRTY= "RFOUNDRY_GIT_TIME=$time" \
	RFOUNDRY_PRESET=custom LTO=1 CONFIG_LANG_ES=n CONFIG_LANG_IT=n CONFIG_LANG_FR=n CONFIG_LANG_ZH=n CONFIG_DMR_PRIVACY=n CONFIG_P25_DES=n CONFIG_NXDN_SCRAMBLER=n CONFIG_AIR_AES=n \
	CONFIG_DMR_IP_GATEWAY=n CONFIG_NET_PPP=n CONFIG_NET_TCP=n CONFIG_NET_KISS=n CONFIG_MDNS=n CONFIG_TFTP=n CONFIG_TFTP_IDDB=n \
	CONFIG_DMR_CONTROL_STATION=n CONFIG_SNMP=n all stack-check
mkdir -p dist
python3 tools/check_flags.py "$tree/build/db25d/rfoundry_db25d.elf" "$CROSS"	# tools/check_flags.py
cp "$tree/build/db25d/rfoundry_db25d_install.bin" "dist/easydv-db25d-$version.bin"
(cd dist && sha256sum "easydv-db25d-$version.bin" > "SHA256SUMS.db25d")
echo "dist/easydv-db25d-$version.bin: first stage and application, without the AMBE codec"
