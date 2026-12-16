#!/bin/sh
# The shared library of libexponentialcms, named and linked the way each system expects (called by the Makefile).
#
#   build-aux/shlib.sh link <cc> <ldflags and libraries> <libdir> <version> <soversion> <objects...>
#   build-aux/shlib.sh install <destination libdir> <version> <soversion>
#   build-aux/shlib.sh syslibs            the system libraries sockets need (illumos and Solaris: -lsocket -lnsl)
#
# Linux, the BSDs, illumos: libexponentialcms.so.<version> with the soname libexponentialcms.so.<soversion> and the
# links .so.<soversion> and .so; OpenBSD: libexponentialcms.so.<major.minor> ($LIBexponentialcms_VERSION, as the
# ports tree sets it, default <soversion>.0) without links; macOS: libexponentialcms.<soversion>.dylib and the link
# libexponentialcms.dylib.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
set -e
system=$(uname -s)
name=libexponentialcms

case "$1" in
syslibs)
    case "$system" in SunOS) echo "-lsocket -lnsl" ;; *) echo "" ;; esac
    ;;
link)
    cc=$2 libs=$3 libdir=$4 version=$5 so=$6
    shift 6
    case "$system" in
    Darwin)
        $cc -dynamiclib -install_name "$libdir/$name.$so.dylib" -compatibility_version "$so" \
            -current_version "$version" -o "$name.$so.dylib" "$@" $libs
        ln -sf "$name.$so.dylib" "$name.dylib"
        ;;
    OpenBSD)
        $cc -shared -fPIC -o "$name.so.${LIBexponentialcms_VERSION:-$so.0}" "$@" $libs
        ;;
    SunOS)
        $cc -shared -Wl,-h,"$name.so.$so" -o "$name.so.$version" "$@" $libs
        ln -sf "$name.so.$version" "$name.so.$so"
        ln -sf "$name.so.$so" "$name.so"
        ;;
    *)
        $cc -shared -Wl,-soname,"$name.so.$so" -o "$name.so.$version" "$@" $libs
        ln -sf "$name.so.$version" "$name.so.$so"
        ln -sf "$name.so.$so" "$name.so"
        ;;
    esac
    ;;
install)
    dest=$2 version=$3 so=$4
    mkdir -p "$dest"
    case "$system" in
    Darwin)
        cp "$name.$so.dylib" "$dest/"
        ln -sf "$name.$so.dylib" "$dest/$name.dylib"
        ;;
    OpenBSD)
        cp "$name.so.${LIBexponentialcms_VERSION:-$so.0}" "$dest/"
        ;;
    *)
        cp "$name.so.$version" "$dest/"
        ln -sf "$name.so.$version" "$dest/$name.so.$so"
        ln -sf "$name.so.$so" "$dest/$name.so"
        ;;
    esac
    ;;
*)
    echo "usage: $0 link|install|syslibs ..." >&2
    exit 2
    ;;
esac
