#!/bin/sh
# Compares what `make install` put under a staging prefix with a port's packing list.
#
#   packaging/check-plist.sh freebsd|openbsd|pkgsrc <staged prefix> <plist>
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -eu
kind=$1 stage=$2 plist=$3
tmp=${TMPDIR:-/tmp}/check-plist.$$
(cd "$stage" && find . \( -type f -o -type l \) | sed 's|^\./||' | sort) > "$tmp.staged"
case "$kind" in
freebsd) sed -e 's/\.gz$//' "$plist" ;;
openbsd) sed -e 's/^@[a-z-]* //' -e 's/\${LIBexponentialcms_VERSION}/0.0/' "$plist" | grep -v '/$' ;;
pkgsrc) grep -v '^@' "$plist" ;;
esac | sort > "$tmp.plist"
if diff "$tmp.plist" "$tmp.staged"; then
    echo "PASS $plist lists exactly what make install stages"
    rm -f "$tmp.staged" "$tmp.plist"
else
    echo "FAIL $plist differs from the staged files (< plist, > staged)"
    rm -f "$tmp.staged" "$tmp.plist"
    exit 1
fi
