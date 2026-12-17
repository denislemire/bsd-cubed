PORTNAME=	biblioteca
DISTVERSION=	1.8
PORTREVISION=	1
CATEGORIES=	devel gnome
USE_GITHUB=	yes
GH_ACCOUNT=	workbenchdev
GH_PROJECT=	Biblioteca
GH_TAGNAME=	v1.8
GH_TUPLE=	sonnyp:troll:37b53b29db0b6496f31e13c7f843100db31c9eb1:troll/troll

MAINTAINER=	denis@lemire.name
COMMENT=	Browse installed GNOME API documentation
WWW=		https://apps.gnome.org/Biblioteca/

LICENSE=	GPLv3
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	gjs:lang/gjs \
		${LOCALBASE}/share/doc/glib-2.0/index.json:devel/glib20

LIB_DEPENDS=	libwebkitgtk-6.0.so:www/webkit2-gtk@60 \
		libportal.so:deskutils/libportal
RUN_DEPENDS=	gjs:lang/gjs \
		${LOCALBASE}/share/doc/glib-2.0/index.json:devel/glib20

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
MESON_ARGS=	-Dnative_docs=true
GLIB_SCHEMAS=	app.drey.Biblioteca.gschema.xml

post-patch:
	@${REINPLACE_CMD} -e "1s|/bin/bash|/bin/sh|" ${WRKSRC}/src/biblioteca
	@${REINPLACE_CMD} -e 's|@DOCROOT@|${LOCALBASE}/share/doc|g' \
		${WRKSRC}/build-aux/build-index.js ${WRKSRC}/src/window.js ${WRKSRC}/src/Shortcuts.js

.include <bsd.port.mk>
