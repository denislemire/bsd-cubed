PORTNAME=	concessio
DISTVERSION=	1.0.0
CATEGORIES=	deskutils gnome
USE_GITHUB=	yes
GH_ACCOUNT=	ronniedroid
GH_PROJECT=	concessio
GH_TAGNAME=	v1.0.0

MAINTAINER=	denis@lemire.name
COMMENT=	Understand file permissions
WWW=		https://apps.gnome.org/Concessio/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libgee-0.8.so:devel/libgee

USES=		desktop-file-utils gettext gnome meson pkgconfig vala:build
USE_GNOME=	glib20 gtk40 libadwaita
GLIB_SCHEMAS=	io.github.ronniedroid.concessio.gschema.xml

.include <bsd.port.mk>
