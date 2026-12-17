PORTNAME=	decibels
DISTVERSION=	49.6.1
CATEGORIES=	audio gnome
MASTER_SITES=	GNOME \
		https://registry.npmjs.org/typescript/-/:typescript
DISTFILES=	${DISTNAME}${EXTRACT_SUFX} typescript-${TS_VERSION}.tgz:typescript
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Play audio files
WWW=		https://apps.gnome.org/Decibels/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler \
		gjs:lang/gjs \
		node:www/node24
RUN_DEPENDS=	gjs:lang/gjs

USES=		desktop-file-utils gettext gnome gstreamer meson pkgconfig tar:xz
USE_GNOME=	glib20 gtk40 libadwaita
USE_GSTREAMER=	bad good libav

TS_VERSION=	5.7.3
BINARY_ALIAS=	tsc=${WRKDIR}/package/bin/tsc

.include <bsd.port.mk>
