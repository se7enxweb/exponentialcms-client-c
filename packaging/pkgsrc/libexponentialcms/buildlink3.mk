# $NetBSD$

BUILDLINK_TREE+=	libexponentialcms

.if !defined(LIBEXPONENTIALCMS_BUILDLINK3_MK)
LIBEXPONENTIALCMS_BUILDLINK3_MK:=

BUILDLINK_API_DEPENDS.libexponentialcms+=	libexponentialcms>=0.0.1
BUILDLINK_PKGSRCDIR.libexponentialcms?=		../../www/libexponentialcms

.include "../../www/curl/buildlink3.mk"
.endif	# LIBEXPONENTIALCMS_BUILDLINK3_MK

BUILDLINK_TREE+=	-libexponentialcms
