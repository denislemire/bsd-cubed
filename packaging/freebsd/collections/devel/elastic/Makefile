PORTNAME=	elastic
DISTVERSION=	1.0.4
CATEGORIES=	devel gnome
MASTER_SITES=	https://gitlab.gnome.org/World/elastic/-/archive/1.0.4/
DISTNAME=	elastic-1.0.4

MAINTAINER=	denis@lemire.name
COMMENT=	Design spring animations
WWW=		https://apps.gnome.org/Elastic/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libtemplate_glib-1.0.so:devel/template-glib \
		libgtksourceview-5.so:x11-toolkits/gtksourceview5

USES=		desktop-file-utils gettext gnome meson pkgconfig vala:build
USE_GNOME=	glib20 gtk40 libadwaita
GLIB_SCHEMAS=	app.drey.Elastic.gschema.xml

.include <bsd.port.mk>
