PORTNAME=	gnome-tour
DISTVERSION=	50.0
CATEGORIES=	deskutils gnome
MASTER_SITES=	GNOME
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Tour the GNOME desktop
WWW=		https://apps.gnome.org/Tour/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE.md

USES=		cargo desktop-file-utils gettext gnome meson pkgconfig tar:xz
USE_GNOME=	glib20 gtk40 libadwaita
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}

.include <bsd.port.mk>
