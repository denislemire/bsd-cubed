PORTNAME=	boatswain
DISTVERSION=	6.0
CATEGORIES=	deskutils gnome
MASTER_SITES=	https://gitlab.gnome.org/World/boatswain/-/archive/6.0/

MAINTAINER=	denis@lemire.name
COMMENT=	Configure Elgato Stream Decks
WWW=		https://apps.gnome.org/Boatswain/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libgraphene-1.0.so:graphics/graphene \
		libportal.so:deskutils/libportal \
		LIB_DEPENDS=	libglycin-2.so:graphics/glycin \
		libgudev-1.0.so:devel/libgudev \
		libhidapi.so:comms/hidapi \
		libjson-glib-1.0.so:devel/json-glib \
		libdex-1.so:devel/libdex \
		libpeas-2.so:devel/libpeas \
		libportal-gtk4.so:deskutils/libportal-gtk4 \
		libsecret-1.so:security/libsecret \
		libsoup-3.0.so:devel/libsoup3

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	gdkpixbuf glib20 gtk40 libadwaita introspection:build
GLIB_SCHEMAS=	com.feaneron.Boatswain.gschema.xml

.include <bsd.port.mk>
