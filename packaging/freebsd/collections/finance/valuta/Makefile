PORTNAME=	valuta
DISTVERSION=	1.4.2
CATEGORIES=	finance gnome
USE_GITHUB=	yes
GH_ACCOUNT=	ideveCore
GH_PROJECT=	Valuta
GH_TAGNAME=	v1.4.2

MAINTAINER=	denis@lemire.name
COMMENT=	Convert between currencies
WWW=		https://apps.gnome.org/Valuta/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libsoup-3.0.so:devel/libsoup3
BABEL_PKGNAME?=	babel
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}${BABEL_PKGNAME}>0:devel/py-babel@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig gstreamer python
USE_GNOME=	glib20 gtk40 libadwaita introspection:build pygobject3
GLIB_SCHEMAS=	io.github.idevecore.Valuta.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" 		${WRKSRC}/meson.build

.include <bsd.port.mk>
