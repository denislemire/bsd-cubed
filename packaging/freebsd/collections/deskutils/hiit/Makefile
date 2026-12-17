PORTNAME=	hiit
DISTVERSION=	1.11.0
CATEGORIES=	deskutils gnome
MASTER_SITES=	https://gitlab.gnome.org/World/exercise-timer/-/archive/v1.11.0/
DISTNAME=	exercise-timer-v1.11.0

MAINTAINER=	denis@lemire.name
COMMENT=	Time exercise and rest intervals
WWW=		https://apps.gnome.org/Hiit/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libjson-glib-1.0.so:devel/json-glib

USES=		desktop-file-utils gettext gnome meson pkgconfig vala:build
USE_GNOME=	cairo glib20 gtk40 libadwaita
GLIB_SCHEMAS=	xyz.safeworlds.hiit.gschema.xml

.include <bsd.port.mk>
