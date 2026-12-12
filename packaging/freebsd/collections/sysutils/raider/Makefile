PORTNAME=	raider
DISTVERSION=	3.1.0
CATEGORIES=	sysutils gnome
USE_GITHUB=	yes
GH_ACCOUNT=	ADBeveridge
GH_TAGNAME=	v3.1.0

MAINTAINER=	denis@lemire.name
COMMENT=	Overwrite and delete files
WWW=		https://apps.gnome.org/Raider/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE.md

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita

.include <bsd.port.mk>
