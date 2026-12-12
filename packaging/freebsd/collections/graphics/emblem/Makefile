PORTNAME=	emblem
DISTVERSION=	1.7.0
CATEGORIES=	graphics gnome
MASTER_SITES=	https://gitlab.gnome.org/World/design/emblem/-/releases/1.7.0/downloads/
DISTNAME=	emblem-1.7.0
DISTFILES=	${DISTNAME}${EXTRACT_SUFX}

MAINTAINER=	denis@lemire.name
COMMENT=	Generate project avatars
WWW=		https://apps.gnome.org/Emblem/

LICENSE=	GPLv3+

LIB_DEPENDS=	libgraphene-1.0.so:graphics/graphene

USES=		cargo desktop-file-utils gettext gnome meson pkgconfig tar:xz
USE_GNOME=	glib20 gtk40 libadwaita librsvg2
CARGO_CONFIGURE=	no
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}
GLIB_SCHEMAS=	org.gnome.design.Emblem.gschema.xml

.include <bsd.port.mk>
