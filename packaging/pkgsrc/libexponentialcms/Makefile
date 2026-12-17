# $NetBSD$

DISTNAME=	exponentialcms-client-c-0.0.2
PKGNAME=	${DISTNAME:S/exponentialcms-client-c/libexponentialcms/}
CATEGORIES=	www devel
MASTER_SITES=	${MASTER_SITE_GITHUB:=se7enxweb/}
GITHUB_PROJECT=	exponentialcms-client-c
GITHUB_RELEASE=	v${PKGVERSION_NOREV}

MAINTAINER=	info@se7enx.com
HOMEPAGE=	https://github.com/se7enxweb/exponentialcms-client-c
COMMENT=	C client of the Exponential CMS content REST API
LICENSE=	mit OR gnu-lgpl-v2.1 OR gnu-gpl-v2

USE_TOOLS+=	pkg-config

MAKE_FLAGS+=	CC=${CC:Q} CFLAGS=${CFLAGS:Q} LDFLAGS=${LDFLAGS:Q}
MAKE_FLAGS+=	PREFIX=${PREFIX} MANDIR=${PREFIX}/${PKGMANDIR}
TEST_TARGET=	check

.include "../../www/curl/buildlink3.mk"
.include "../../mk/curses.buildlink3.mk"
.include "../../mk/bsd.pkg.mk"
