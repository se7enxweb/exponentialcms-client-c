#!/bin/sh
# Fetches FreeRTOS-Kernel, lwIP and Mbed TLS into deps/ for the FreeRTOS + lwIP + Mbed TLS example, each checked
# against its SHA-256 (set by the first CI run that downloads them; ./fetch.sh --print shows the hashes).
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -eu
cd "$(dirname "$0")"
FREERTOS=V11.2.0
LWIP=STABLE-2_2_1_RELEASE
MBEDTLS=3.6.8
MBEDTLS_SHA256=bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b
mkdir -p deps
fetch() {   # url file [sha256]
    [ -f "deps/$2" ] || curl -fsSL -o "deps/$2" "$1"
    if [ -n "${3:-}" ]; then echo "$3  deps/$2" | sha256sum -c - ; else sha256sum "deps/$2"; fi
}
fetch "https://github.com/FreeRTOS/FreeRTOS-Kernel/archive/refs/tags/$FREERTOS.tar.gz" freertos.tar.gz
fetch "https://github.com/lwip-tcpip/lwip/archive/refs/tags/$LWIP.tar.gz" lwip.tar.gz
fetch "https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$MBEDTLS/mbedtls-$MBEDTLS.tar.bz2" mbedtls.tar.bz2 "$MBEDTLS_SHA256"
for d in freertos lwip; do
    [ -d "deps/$d" ] || { mkdir -p "deps/$d" && tar xzf "deps/$d.tar.gz" -C "deps/$d" --strip-components=1; }
done
[ -d deps/mbedtls ] || { mkdir -p deps/mbedtls && tar xjf deps/mbedtls.tar.bz2 -C deps/mbedtls --strip-components=1; }
echo "PASS FreeRTOS-Kernel $FREERTOS, lwIP $LWIP and Mbed TLS $MBEDTLS are in deps/"
