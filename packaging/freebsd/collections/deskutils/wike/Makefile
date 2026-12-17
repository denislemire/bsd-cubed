PORTNAME=	wike
DISTVERSION=	3.2.1
CATEGORIES=	deskutils gnome
USE_GITHUB=	yes
GH_ACCOUNT=	hugolabe
GH_PROJECT=	Wike
GH_TAGNAME=	3.2.1

MAINTAINER=	denis@lemire.name
COMMENT=	Read Wikipedia articles
WWW=		https://apps.gnome.org/Wike/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libsoup-3.0.so:devel/libsoup3 \
		libwebkitgtk-6.0.so:www/webkit2-gtk@60

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	com.github.hugolabe.Wike.gschema.xml

BINARY_ALIAS=	python3=${PYTHON_CMD}
MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

.include <bsd.port.mk>
