# libexponentialcms - the plain Makefile: POSIX make (GNU make, bmake of FreeBSD, NetBSD and DragonFly, OpenBSD make),
# no autotools, no configure. CMake is the other way to build it (CMakeLists.txt).
#
#   make                                    libcurl transport, static and shared library, expcat, expread
#   make TRANSPORT=mbedtls                  sockets with Mbed TLS 2.28, 3.6 or 4.x (MBEDTLS_CFLAGS, MBEDTLS_LIBS)
#   make TRANSPORT=plain                    sockets without TLS (http:// only)
#   make check                              the decoder test and the mock server test
#   make c89                                the portable core and expcat as strict C89
#   make PREFIX=/usr && make install PREFIX=/usr DESTDIR=...   the same PREFIX for both (pkg-config file,
#                                           macOS install name); MANDIR, LIBDIR, PKGCONFIGDIR, INCLUDEDIR, BINDIR too
#   make TOOLS=expcat                       without the curses reader; TOOLS= for the library only
#   make LIBRARIES=libexponentialcms.a      without the shared library
#   make LIBexponentialcms_VERSION=0.0      OpenBSD: the major.minor of the shared library (SHARED_LIBS)
#
# After changing TRANSPORT, run make clean: the core is compiled differently for libcurl.
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later

VERSION = 0.0.1
SOVERSION = 0

PREFIX = /usr/local
LIBDIR = $(PREFIX)/lib
INCLUDEDIR = $(PREFIX)/include
BINDIR = $(PREFIX)/bin
MANDIR = $(PREFIX)/share/man
PKGCONFIGDIR = $(LIBDIR)/pkgconfig
DESTDIR =

CC = cc
AR = ar
RANLIB = ranlib
PKG_CONFIG = pkg-config
CFLAGS = -O2
CPPFLAGS =
LDFLAGS =
WARNFLAGS = -Wall -Wextra -Wno-unused-parameter

TRANSPORT = curl
TOOLS = expcat expread
LIBRARIES = libexponentialcms.a .shlib-stamp
LIBexponentialcms_VERSION =

MBEDTLS_CFLAGS =
MBEDTLS_LIBS = `$(PKG_CONFIG) --libs mbedtls mbedx509 mbedcrypto 2>/dev/null || echo -lmbedtls -lmbedx509 -lmbedcrypto`
CURSES_CFLAGS = `$(PKG_CONFIG) --cflags ncursesw 2>/dev/null`
CURSES_LIBS = `$(PKG_CONFIG) --libs ncursesw 2>/dev/null || echo -lcurses`
SYS_LIBS = `sh build-aux/shlib.sh syslibs`

NET_OBJ_curl = src/exp_net_curl.o
NET_OBJ_mbedtls = src/exp_net_socket.o
NET_OBJ_plain = src/exp_net_socket.o
NET_DEFS_curl = -DEXP_NATIVE_HTTP
NET_DEFS_mbedtls =
NET_DEFS_plain = -DEXP_NO_TLS
NET_CFLAGS_curl = `$(PKG_CONFIG) --cflags libcurl`
NET_CFLAGS_mbedtls = $(MBEDTLS_CFLAGS)
NET_CFLAGS_plain =
NET_LIBS_curl = `$(PKG_CONFIG) --libs libcurl`
NET_LIBS_mbedtls = $(MBEDTLS_LIBS)
NET_LIBS_plain =
PC_REQUIRES_curl = libcurl
PC_REQUIRES_mbedtls =
PC_REQUIRES_plain =
PC_LIBS_curl =
PC_LIBS_mbedtls = -lmbedtls -lmbedx509 -lmbedcrypto
PC_LIBS_plain =

CORE_OBJS = src/exp_json.o src/exp_client.o src/exp_api.o
OBJS = $(CORE_OBJS) $(NET_OBJ_$(TRANSPORT))
HEADERS = include/exponential/exp_client.h include/exponential/exp_json.h include/exponential/exp_api.h \
          src/exp_internal.h
ALL_CFLAGS = $(CFLAGS) $(WARNFLAGS) -fPIC -Iinclude -Isrc $(NET_DEFS_$(TRANSPORT)) $(NET_CFLAGS_$(TRANSPORT)) $(CPPFLAGS)
ALL_LIBS = $(NET_LIBS_$(TRANSPORT)) $(SYS_LIBS)

.SUFFIXES: .c .o

all: $(LIBRARIES) libexponentialcms.pc $(TOOLS)

.c.o:
	$(CC) $(ALL_CFLAGS) -c $< -o $@

$(OBJS) tests/stub_net.o tools/expcat.o tests/test_decode.o tests/test_http.o: $(HEADERS)

libexponentialcms.a: $(OBJS)
	rm -f $@
	$(AR) rc $@ $(OBJS)
	$(RANLIB) $@

.shlib-stamp: $(OBJS)
	LIBexponentialcms_VERSION="$(LIBexponentialcms_VERSION)" sh build-aux/shlib.sh link "$(CC)" "$(LDFLAGS) $(ALL_LIBS)" "$(LIBDIR)" $(VERSION) $(SOVERSION) $(OBJS)
	touch $@

libexponentialcms.pc: libexponentialcms.pc.in Makefile
	sed -e 's|@PREFIX@|$(PREFIX)|' -e 's|@LIBDIR@|$(LIBDIR)|' -e 's|@INCLUDEDIR@|$(INCLUDEDIR)|' \
	    -e 's|@VERSION@|$(VERSION)|' -e 's|@TRANSPORT@|$(TRANSPORT)|' \
	    -e 's|@PC_REQUIRES@|$(PC_REQUIRES_$(TRANSPORT))|' -e 's|@PC_LIBS@|$(PC_LIBS_$(TRANSPORT))|' \
	    libexponentialcms.pc.in > $@

expcat: tools/expcat.o libexponentialcms.a
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tools/expcat.o libexponentialcms.a $(ALL_LIBS)

tools/expread.o: tools/expread.c $(HEADERS)
	$(CC) $(ALL_CFLAGS) $(CURSES_CFLAGS) -c tools/expread.c -o $@

expread: tools/expread.o libexponentialcms.a
	$(CC) $(CFLAGS) $(CURSES_CFLAGS) $(LDFLAGS) -o $@ tools/expread.o libexponentialcms.a $(ALL_LIBS) $(CURSES_LIBS)

tests/test_decode: tests/test_decode.o tests/stub_net.o $(CORE_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tests/test_decode.o tests/stub_net.o $(CORE_OBJS)

tests/test_http: tests/test_http.o libexponentialcms.a
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ tests/test_http.o libexponentialcms.a $(ALL_LIBS)

check: tests/test_decode tests/test_http expcat
	./tests/test_decode
	./tests/test_http ./expcat

c89:
	$(CC) -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-parameter -Wdeclaration-after-statement -Werror \
	    -fsyntax-only -Iinclude -Isrc src/exp_json.c src/exp_client.c src/exp_api.c tools/expcat.c
	$(CC) -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-parameter -Wdeclaration-after-statement -Werror \
	    -fsyntax-only -DEXP_NATIVE_HTTP -Iinclude -Isrc src/exp_client.c

install: all
	mkdir -p $(DESTDIR)$(LIBDIR) $(DESTDIR)$(INCLUDEDIR)/exponential $(DESTDIR)$(BINDIR) \
	    $(DESTDIR)$(MANDIR)/man1 $(DESTDIR)$(MANDIR)/man3 $(DESTDIR)$(PKGCONFIGDIR)
	cp libexponentialcms.a $(DESTDIR)$(LIBDIR)/
	chmod 644 $(DESTDIR)$(LIBDIR)/libexponentialcms.a
	if [ -f .shlib-stamp ]; then LIBexponentialcms_VERSION="$(LIBexponentialcms_VERSION)" sh build-aux/shlib.sh install $(DESTDIR)$(LIBDIR) $(VERSION) $(SOVERSION); fi
	for f in exp_client.h exp_json.h exp_api.h ; do \
	    cp include/exponential/$$f $(DESTDIR)$(INCLUDEDIR)/exponential/ && \
	    chmod 644 $(DESTDIR)$(INCLUDEDIR)/exponential/$$f ; done
	for t in $(TOOLS) ; do cp $$t $(DESTDIR)$(BINDIR)/ && cp man/$$t.1 $(DESTDIR)$(MANDIR)/man1/ ; done
	for f in man/*.3 ; do cp $$f $(DESTDIR)$(MANDIR)/man3/ && chmod 644 $(DESTDIR)$(MANDIR)/man3/$${f#man/} ; done
	cp libexponentialcms.pc $(DESTDIR)$(PKGCONFIGDIR)/
	chmod 644 $(DESTDIR)$(PKGCONFIGDIR)/libexponentialcms.pc

dist:
	sh scripts/dist.sh

clean:
	rm -f src/*.o tools/*.o tests/*.o libexponentialcms.a libexponentialcms.so* libexponentialcms.*dylib \
	    .shlib-stamp libexponentialcms.pc expcat expread tests/test_decode tests/test_http

.PHONY: all check c89 install dist clean
