PORTNAME=	webfont-kit-generator
DISTVERSION=	1.3.0
CATEGORIES=	x11-fonts gnome
USE_GITHUB=	yes
GH_ACCOUNT=	rafaelmardojai
GH_PROJECT=	webfont-kit-generator
GH_TAGNAME=	1.3.0

MAINTAINER=	denis@lemire.name
COMMENT=	Generate Webfont kits
WWW=		https://apps.gnome.org/WebfontKitGenerator/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libsoup-3.0.so:devel/libsoup3 \
		libgtksourceview-5.so:x11-toolkits/gtksourceview5
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}fonttools>0:print/py-fonttools@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}brotli>0:archivers/py-brotli@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita introspection:build pygobject3
GLIB_SCHEMAS=	com.rafaelmardojai.WebfontKitGenerator.gschema.xml

BINARY_ALIAS=	python3=${PYTHON_CMD}
MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-install:
	@${REINPLACE_CMD} -i '' -e '1s|^#!.*|#!${PYTHON_CMD}|' ${STAGEDIR}${PREFIX}/bin/webfontkitgenerator

.include <bsd.port.mk>
