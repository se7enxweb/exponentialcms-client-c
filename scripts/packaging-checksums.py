#!/usr/bin/env python3
"""Writes the checksums of the source archive into every packaging recipe, or checks them (--check).

    python3 scripts/packaging-checksums.py [--check] dist/exponentialcms-client-c-<version>.tar.gz

FreeBSD distinfo (SHA256, SIZE, TIMESTAMP), OpenBSD distinfo (SHA256 in base64, SIZE), pkgsrc distinfo (BLAKE2s,
SHA512, Size), Alpine sha512sums, Arch sha256sums, the Homebrew sha256 and dist/SHA256SUMS. The archive is
reproducible (scripts/dist.sh) and the recipes are not in it, so the values can be written before the tag.
"""
import base64
import hashlib
import os
import re
import sys

check = "--check" in sys.argv
archive = [a for a in sys.argv[1:] if a != "--check"][0]
name = os.path.basename(archive)
data = open(archive, "rb").read()
sha256 = hashlib.sha256(data).hexdigest()
sha256_b64 = base64.b64encode(hashlib.sha256(data).digest()).decode()
sha512 = hashlib.sha512(data).hexdigest()
blake2s = hashlib.blake2s(data).hexdigest()
size = len(data)
version = re.search(r"-(\d[\d.]*)\.tar\.gz$", name).group(1)
date = re.search(r"^## " + re.escape(version) + r" \((\d{4}-\d\d-\d\d)\)$", open("CHANGELOG.md").read(), re.M).group(1)
import datetime
timestamp = int(datetime.datetime.strptime(date, "%Y-%m-%d").replace(tzinfo=datetime.timezone.utc).timestamp())

edits = {
    "packaging/freebsd/libexponentialcms/distinfo":
        f"TIMESTAMP = {timestamp}\nSHA256 ({name}) = {sha256}\nSIZE ({name}) = {size}\n",
    "packaging/openbsd/libexponentialcms/distinfo":
        f"SHA256 ({name}) = {sha256_b64}\nSIZE ({name}) = {size}\n",
    "packaging/pkgsrc/libexponentialcms/distinfo":
        f"$NetBSD$\n\nBLAKE2s ({name}) = {blake2s}\nSHA512 ({name}) = {sha512}\nSize ({name}) = {size} bytes\n",
}
subs = [
    ("packaging/alpine/APKBUILD", r'sha512sums="\n[0-9a-f]{128}  \S+\n"', f'sha512sums="\n{sha512}  {name}\n"'),
    ("packaging/arch/PKGBUILD", r"sha256sums=\('[0-9a-f]{64}'\)", f"sha256sums=('{sha256}')"),
    ("packaging/homebrew/libexponentialcms.rb", r'sha256 "[0-9a-f]{64}"', f'sha256 "{sha256}"'),
]
stale = []
for path, text in edits.items():
    if open(path).read() != text:
        stale.append(path)
        if not check:
            open(path, "w").write(text)
for path, pattern, text in subs:
    old = open(path).read()
    new, n = re.subn(pattern, lambda m: text, old)
    if n != 1:
        print(f"FAIL {path}: the checksum line was not found", file=sys.stderr)
        sys.exit(1)
    if new != old:
        stale.append(path)
        if not check:
            open(path, "w").write(new)
if check and stale:
    for path in stale:
        print(f"FAIL {path} does not describe {name} ({size} bytes, sha256 {sha256})", file=sys.stderr)
    print("run scripts/dist.sh and python3 scripts/packaging-checksums.py dist/" + name + ", then commit", file=sys.stderr)
    sys.exit(1)
print(f"PASS {name}: {size} bytes, sha256 {sha256}" + ("" if check else f" ({len(stale)} recipes written)"))
