PORTNAME=	loupe
DISTVERSION=	51.2
PORTREVISION=	1
CATEGORIES=	graphics gnome
MASTER_SITES=	GNOME https://download.gnome.org/sources/glycin/2.2/:glycin
DISTFILES=	${DISTNAME}${EXTRACT_SUFX} glycin-2.2.6.tar.xz:glycin
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	GNOME image viewer
WWW=		https://apps.gnome.org/Loupe/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING.md

BUILD_DEPENDS=	itstool:textproc/itstool
LIB_DEPENDS=	libgraphene-1.0.so:graphics/graphene \
		libheif.so:graphics/libheif \
		libgweather-4.so:net/libgweather4
RUN_DEPENDS=	${LOCALBASE}/lib/gdk-pixbuf-2.0/${GTK2_VERSION}/loaders/libpixbufloader-jxl.so:graphics/libjxl

USES=		cargo desktop-file-utils gettext gnome meson pkgconfig tar:xz
USE_GNOME=	cairo glib20 gtk40 librsvg2 libadwaita
GLIB_SCHEMAS=	org.gnome.Loupe.gschema.xml
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}

# FreeBSD selects glycin-builtin. Loupe links its own copy of this crate.
BSD3_SERIES?=	${.CURDIR}/../gnome51

post-patch:
	${SH} ${BSD3_SERIES}/image-loaders/prepare.sh \
		${WRKDIR}/glycin-2.2.6/glycin-loaders ${CARGO_VENDOR_DIR}/glycin-image-rs-2.2.0

.include <bsd.port.mk>
