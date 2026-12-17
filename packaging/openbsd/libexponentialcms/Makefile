COMMENT =	C client of the Exponential CMS content REST API

V =		0.0.2
DISTNAME =	exponentialcms-client-c-${V}
PKGNAME =	libexponentialcms-${V}
CATEGORIES =	www devel

SHARED_LIBS +=	exponentialcms	0.0	# 0.0

HOMEPAGE =	https://github.com/se7enxweb/exponentialcms-client-c
MAINTAINER =	7x <info@se7enx.com>

# MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later
PERMIT_PACKAGE =	Yes

WANTLIB +=	c curl curses

SITES =		https://github.com/se7enxweb/exponentialcms-client-c/releases/download/v${V}/

LIB_DEPENDS =	net/curl

MAKE_FLAGS =	CC="${CC}" CFLAGS="${CFLAGS}" PREFIX=${PREFIX} MANDIR=${PREFIX}/man \
		LIBexponentialcms_VERSION=${LIBexponentialcms_VERSION}
FAKE_FLAGS =	${MAKE_FLAGS}
TEST_TARGET =	check

.include <bsd.port.mk>
