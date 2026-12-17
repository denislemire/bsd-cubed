PORTNAME=	git-commit
DISTVERSION=	4.6
CATEGORIES=	devel gnome
USE_GITHUB=	yes
GH_ACCOUNT=	sonnyp
GH_PROJECT=	Commit
GH_TAGNAME=	v4.6
GH_TUPLE=	sonnyp:troll:37b53b29db0b6496f31e13c7f843100db31c9eb1:troll/troll

MAINTAINER=	denis@lemire.name
COMMENT=	Write Git commit messages
WWW=		https://apps.gnome.org/Commit/

LICENSE=	GPLv3
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	gjs:lang/gjs \
		blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libspelling-1.so:x11-toolkits/libspelling \
		libportal.so:deskutils/libportal
RUN_DEPENDS=	gjs:lang/gjs

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita gtksourceview5
GLIB_SCHEMAS=	re.sonny.Commit.gschema.xml

.include <bsd.port.mk>
