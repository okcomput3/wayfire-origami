#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
# Swan 3D and Wayfire port contributions, 2026-12-12
# Run a test compositor with an in-process toplevel. No desktop programs.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
make
root=$PWD
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
wf=/way/wayfire
lib=$wf/lib/x86_64-linux-gnu
export PKG_CONFIG_PATH="$lib/pkgconfig:/way/deps/lib/x86_64-linux-gnu/pkgconfig:/way/deps/lib/pkgconfig"
export LD_LIBRARY_PATH="$lib:/way/deps/lib/x86_64-linux-gnu:/way/deps/lib"
for part in check-gl probe; do
    g++ -std=c++20 -fPIC -shared -O1 -DWLR_USE_UNSTABLE -Wno-deprecated -Isrc \
        $(pkg-config --cflags wayfire) "tests/$part.cpp" -o "$tmp/lib$part.so" \
        $(pkg-config --libs wayfire) -lEGL
done
cp tests/headless.ini "$tmp/"
effect=${EFFECT:-airplane3d}
if [[ "$effect" == swan3d ]]; then
    sed -i "s/animation = airplane3d/animation = swan3d/g" "$tmp/headless.ini"
    echo "swan_open_duration = 1500ms linear" >>"$tmp/headless.ini"
    echo "swan_duration = 1500ms linear" >>"$tmp/headless.ini"
fi
cd "$tmp"
mkdir -m 700 run config data cache home
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET WAYFIRE_CONFIG_FILE
export HOME=$tmp/home XDG_DATA_HOME=$tmp/data XDG_CONFIG_HOME=$tmp/config
export XDG_RUNTIME_DIR=$tmp/run XDG_CACHE_HOME=$tmp/cache
export XDG_DATA_DIRS=$wf/share:/way/deps/share:/usr/share
export WAYFIRE_PLUGIN_PATH=$tmp:$root/build:$lib/wayfire
export WAYFIRE_PLUGIN_XML_PATH=$root/metadata
export LIBGL_ALWAYS_SOFTWARE=1 WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=pixman
ulimit -c 0
if ! timeout -k 2 18 "$wf/bin/wayfire" -d -c "$tmp/headless.ini" >log 2>&1; then
    tail -45 log
    exit 1
fi
grep -E 'swan3d:|airplane3d:|PROBE|TESTGL|Cleanup OK|Shutdown successful|^EE ' log
grep -q 'TESTGL OK' log
grep -q 'Cleanup OK' log
grep -q 'Shutdown successful' log
for action in 6 9 5; do grep -q "$effect: $action duration" log; done
if [[ -z "${REVERSE:-}" ]]; then grep -q "$effect: 10 duration" log; fi
awk '/^TEST / {if($3>24000) wide++; if($3>50 && $3<800) small++}
    END {exit (wide<2 || small<4)}' log
