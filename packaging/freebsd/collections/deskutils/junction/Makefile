PORTNAME=	junction
DISTVERSION=	1.13
CATEGORIES=	deskutils gnome
# The stock junction package is a font from x11-fonts/junction.
PKGNAMEPREFIX=	gnome-
USE_GITHUB=	yes
GH_ACCOUNT=	sonnyp
GH_PROJECT=	Junction
GH_TAGNAME=	v1.13
GH_TUPLE=	sonnyp:troll:37b53b29db0b6496f31e13c7f843100db31c9eb1:troll/troll

MAINTAINER=	denis@lemire.name
COMMENT=	Choose an app to open a link or file
WWW=		https://apps.gnome.org/Junction/

LICENSE=	GPLv3
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	gjs:lang/gjs
LIB_DEPENDS=	libportal-gtk4.so:deskutils/libportal-gtk4
RUN_DEPENDS=	gjs:lang/gjs

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
GLIB_SCHEMAS=	re.sonny.Junction.gschema.xml

.include <bsd.port.mk>
