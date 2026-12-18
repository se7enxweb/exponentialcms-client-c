#!/bin/sh
# Compares the copies of the portable core in the Amiga, Win32 and DOS clients (at a tag, default v0.0.3) with the
# canonical files here. Comments, blank lines, the docstring of generate.py and the EXP_CLIENT_NAME and
# EXP_CLIENT_VERSION definitions are not compared (CORE.md allows a copy its own comments, platform text, name and
# version); any other difference is a FAIL, and the script exits 1.
#
#   scripts/compare-core-copies.sh [tag]
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/.."
exec python3 - . "${1:-v0.0.3}" <<'PY'
import re
import sys
import urllib.request

FILES = ["src/exp_json.c", "src/exp_client.c", "src/exp_internal.h", "src/exp_api.c",
         "include/exponential/exp_json.h", "include/exponential/exp_client.h", "include/exponential/exp_api.h",
         "scripts/generate.py"]


def normalize(name, text):
    if name.endswith(".py"):
        text = re.sub(r'\A(#![^\n]*\n)?\s*("""|\'\'\')(.|\n)*?\2', "", text, count=1)
        lines = [re.sub(r"\s+#[^\"']*$", "", l) for l in text.splitlines() if not l.strip().startswith("#")]
    else:
        text = re.sub(r"/\*(.|\n)*?\*/", "", text)
        text = re.sub(r"//[^\n]*", "", text)
        lines = [l for l in text.splitlines() if not re.match(r"\s*#\s*define\s+EXP_CLIENT_(NAME|VERSION)\b", l)]
    return [l.rstrip() for l in lines if l.strip()]


root = sys.argv[1]
tag = sys.argv[2] if len(sys.argv) > 2 else "v0.0.3"
failed = 0
for client in ("amiga", "win32", "dos"):
    for f in FILES:
        url = f"https://raw.githubusercontent.com/se7enxweb/exponentialcms-client-{client}/{tag}/{f}"
        try:
            copy = urllib.request.urlopen(url, timeout=30).read().decode("utf-8", "replace")
        except Exception as e:
            print(f"FAIL     {client} {f}: missing ({e})")
            failed += 1
            continue
        canonical = open(f"{root}/{f}", encoding="utf-8", errors="replace").read()
        a, b = normalize(f, copy), normalize(f, canonical)
        if a == b:
            print(f"PASS     {client} {f}" + ("" if copy == canonical else " (comments or name differ)"))
        else:
            diff = sum(1 for x, y in zip(a, b) if x != y) + abs(len(a) - len(b))
            print(f"FAIL     {client} {f}: {diff} code lines differ")
            failed += 1
print("FAIL" if failed else "PASS", f"{failed} file(s) differ in code" if failed else "every copy carries the canonical core")
sys.exit(1 if failed else 0)
PY
