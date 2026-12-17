PORTNAME=	tangram
DISTVERSION=	3.6
CATEGORIES=	net gnome
USE_GITHUB=	yes
GH_ACCOUNT=	sonnyp
GH_PROJECT=	Tangram
GH_TAGNAME=	v3.6
GH_TUPLE=	sonnyp:troll:37b53b29db0b6496f31e13c7f843100db31c9eb1:troll/troll

MAINTAINER=	denis@lemire.name
COMMENT=	Browser for pinned web apps
WWW=		https://apps.gnome.org/Tangram/

LICENSE=	GPLv3
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	gjs:lang/gjs
LIB_DEPENDS=	libwebkitgtk-6.0.so:www/webkit2-gtk@60 \
		libsoup-3.0.so:devel/libsoup3
RUN_DEPENDS=	gjs:lang/gjs

USES=		desktop-file-utils gettext gnome meson pkgconfig gstreamer
USE_GNOME=	glib20 gtk40 libadwaita
USE_GSTREAMER=	good libav
GLIB_SCHEMAS=	re.sonny.Tangram.gschema.xml

.include <bsd.port.mk>
