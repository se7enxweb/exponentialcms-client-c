#!/bin/sh
# What each library contributes to the linked image, from the linker map: text (flash), data (flash and RAM) and bss
# (RAM) per archive, after --gc-sections.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
printf '%-28s %10s %10s %10s\n' library text data bss
gawk '
/^Linker script and memory map/ { on = 1 }
on && (/^ \.(text|rodata|data|bss)/ || /^ COMMON/) {
    sec = $1; sub(/^\./, "", sec); sub(/\..*/, "", sec); if (sec == "COMMON") sec = "bss"
    if (NF >= 4) { size = $3; file = $4 } else { getline; size = $2; file = $3 }
    if (size !~ /^0x/) next
    lib = file; sub(/\(.*/, "", lib); n = split(lib, p, "/"); lib = p[n]
    if (sec == "rodata") sec = "text"
    t[lib, sec] += strtonum(size); libs[lib] = 1
}
END {
    for (l in libs) printf "%-28s %10d %10d %10d\n", l, t[l, "text"], t[l, "data"], t[l, "bss"]
}' "$1" | sort
