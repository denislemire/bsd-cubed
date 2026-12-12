PORTNAME=	snapshot
DISTVERSION=	51.0
CATEGORIES=	multimedia gnome
MASTER_SITES=	GNOME
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Take pictures and videos
WWW=		https://apps.gnome.org/Snapshot/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

LIB_DEPENDS=	libgraphene-1.0.so:graphics/graphene \
		LIB_DEPENDS=	libglycin-2.so:graphics/glycin \
		libglycin-gtk4-2.so:graphics/glycin

USES=		cargo desktop-file-utils gettext gnome gstreamer meson pkgconfig tar:xz
USE_GNOME=	glib20 gtk40 libadwaita
USE_GSTREAMER=	bad good v4l2
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}
GLIB_SCHEMAS=	org.gnome.Snapshot.gschema.xml

.include <bsd.port.mk>
