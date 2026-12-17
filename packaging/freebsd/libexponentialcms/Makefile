PORTNAME=	libexponentialcms
DISTVERSION=	0.0.2
CATEGORIES=	www devel
MASTER_SITES=	https://github.com/se7enxweb/exponentialcms-client-c/releases/download/v${DISTVERSION}/
DISTNAME=	exponentialcms-client-c-${DISTVERSION}

MAINTAINER=	info@se7enx.com
COMMENT=	C client of the Exponential CMS content REST API
WWW=		https://github.com/se7enxweb/exponentialcms-client-c

LICENSE=	MIT LGPL21+ GPLv2+
LICENSE_COMB=	dual
LICENSE_FILE_MIT=	${WRKSRC}/LICENSE-MIT
LICENSE_FILE_LGPL21+ =	${WRKSRC}/LICENSE-LGPL-2.1-or-later
LICENSE_FILE_GPLv2+ =	${WRKSRC}/LICENSE-GPL-2.0-or-later

LIB_DEPENDS=	libcurl.so:ftp/curl

USES=		ncurses pkgconfig
USE_LDCONFIG=	yes

MAKE_ARGS=	CC="${CC}" CFLAGS="${CFLAGS}" LDFLAGS="${LDFLAGS}" PREFIX=${PREFIX} \
		MANDIR=${PREFIX}/share/man PKGCONFIGDIR=${PREFIX}/libdata/pkgconfig
TEST_TARGET=	check

post-install:
	${STRIP_CMD} ${STAGEDIR}${PREFIX}/bin/expcat ${STAGEDIR}${PREFIX}/bin/expread \
		${STAGEDIR}${PREFIX}/lib/libexponentialcms.so.${DISTVERSION}

.include <bsd.port.mk>
