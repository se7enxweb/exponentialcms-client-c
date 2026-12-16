#!/bin/sh
# The source archive of a release: dist/exponentialcms-client-c-<version>.tar.gz and dist/SHA256SUMS.
#
# Reproducible: the tree of HEAD (git archive of a tree carries no commit id), every file dated SOURCE_DATE (the
# release date of the version in CHANGELOG.md), gzip without a name or time. The packaging recipes (packaging/,
# debian/) are left out (.gitattributes export-ignore), so their checksums can name the archive they describe.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/.."
version=$(cat VERSION)
date=$(sed -n "s/^## $version (\([0-9-]*\))\$/\1/p" CHANGELOG.md)
[ -n "$date" ] || { echo "FAIL CHANGELOG.md has no '## $version (YYYY-MM-DD)'" >&2; exit 1; }
name=exponentialcms-client-c-$version
mkdir -p dist
git archive --format=tar --prefix="$name/" --mtime="$date 00:00:00 +0000" 'HEAD^{tree}' | gzip -n -9 > "dist/$name.tar.gz"
(cd dist && sha256sum "$name.tar.gz" 2>/dev/null || shasum -a 256 "$name.tar.gz") > dist/SHA256SUMS
size=$(wc -c < "dist/$name.tar.gz" | tr -d ' ')
echo "PASS dist/$name.tar.gz ($size bytes): $(cut -d' ' -f1 dist/SHA256SUMS)"
