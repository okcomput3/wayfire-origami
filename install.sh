#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
# Swan 3D and Wayfire port contributions, 2026-12-12
set -euo pipefail
cd -- "$(dirname -- "$0")"
prefix=/way/wayfire
lib="$prefix/lib/x86_64-linux-gnu"
plugins="$lib/wayfire"
data="$prefix/libexec/airplane3d"
launcher="$prefix/bin/wayfire-airplane3d"
if ! grep -qx 'pluginabi=20260801' "$lib/pkgconfig/wayfire.pc" || [[ ! -x "$prefix/bin/wayfire" ]]; then
    echo "This package requires /way/wayfire, ABI 20260801." >&2
    exit 1
fi
if [[ ! -f build/libairplane3d.so ]]; then make; fi
src=(build/libairplane3d.so metadata/airplane3d.xml profile.py demo.ini wayfire-airplane3d metadata/animate.xml)
dst=("$plugins/libairplane3d.so" "$data/metadata/airplane3d.xml" "$data/profile.py" "$data/demo.ini" "$launcher" "$data/metadata/animate.xml")
modes=(755 644 644 644 755 600)
# Explicit upgrade mode. Stage a complete backup before replacing anything.
upgrade=false
case "${1:-}" in
    --upgrade) upgrade=true ;;
    "") ;;
    *) echo "Usage: bash install.sh [--upgrade]" >&2; exit 2 ;;
esac
changed=()
for i in "${!dst[@]}"; do
    target=${dst[i]}
    if [[ -L "$target" || ( -e "$target" && ! -f "$target" ) ]]; then
        echo "Unexpected file type at $target" >&2
        exit 1
    fi
    if [[ -f "$target" ]]; then
        if cmp -s "${src[i]}" "$target"; then continue; fi
        if ! $upgrade; then
            echo "Existing plugin found. Use bash install.sh --upgrade to back it up and update." >&2
            exit 1
        fi
    fi
    changed+=("$i")
done
if (( ${#changed[@]} == 0 )); then echo "Already installed"; exit 0; fi
mkdir -p "$data/metadata"
backup=$(mktemp -d "$prefix/libexec/airplane3d-backup.XXXXXXXX")
echo "Backup directory: $backup"
for i in "${changed[@]}"; do
    target=${dst[i]}
    if [[ -f "$target" ]]; then
        cp -p --parents "$target" "$backup/"
        cmp "$target" "$backup$target"
    fi
done
completed=()
temp=
rollback() {
    if [[ -n "$temp" ]]; then rm -f -- "$temp"; fi
    for i in "${completed[@]}"; do
        target=${dst[i]}
        if [[ -f "$backup$target" ]]; then
            cp -p "$backup$target" "$target.restore.$$"
            mv -f "$target.restore.$$" "$target"
        else
            rm -f -- "$target"
        fi
    done
}
trap rollback EXIT
for i in "${changed[@]}"; do
    target=${dst[i]}
    temp=$(mktemp "$target.XXXXXXXX")
    install -m "${modes[i]}" "${src[i]}" "$temp"
    cmp "${src[i]}" "$temp"
    completed+=("$i")
    mv -f "$temp" "$target"
    temp=
    cmp "${src[i]}" "$target"
done
"$launcher" --version
trap - EXIT
echo "Installed airplane3d and swan3d. Try $launcher --demo"
