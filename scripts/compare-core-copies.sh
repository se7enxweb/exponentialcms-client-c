#!/bin/sh
# Compares the copies of the portable core in the Amiga, Win32 and DOS clients (at a tag, default v0.0.1) with the
# canonical files here, and prints what differs (CORE.md says which differences are expected).
#
#   scripts/compare-core-copies.sh [tag]
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/.."
tag=${1:-v0.0.1}
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
for client in amiga win32 dos; do
    for f in src/exp_json.c src/exp_client.c src/exp_internal.h src/exp_api.c include/exponential/exp_json.h \
             include/exponential/exp_client.h include/exponential/exp_api.h scripts/generate.py; do
        url="https://raw.githubusercontent.com/se7enxweb/exponentialcms-client-$client/$tag/$f"
        if curl -fsSL "$url" -o "$tmp/copy" 2>/dev/null; then
            if cmp -s "$tmp/copy" "$f"; then
                echo "SAME     $client $f"
            else
                echo "DIFFERS  $client $f ($(diff "$tmp/copy" "$f" | grep -c '^[<>]') lines)"
            fi
        else
            echo "MISSING  $client $f"
        fi
    done
done
