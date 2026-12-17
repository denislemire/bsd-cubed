PORTNAME=	binary
DISTVERSION=	5.4
CATEGORIES=	deskutils gnome
USE_GITHUB=	yes
GH_ACCOUNT=	fizzyizzy05
GH_PROJECT=	binary
GH_TAGNAME=	5.4-fix-notes

MAINTAINER=	denis@lemire.name
COMMENT=	Convert numbers between bases
WWW=		https://apps.gnome.org/Binary/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	io.github.fizzyizzy05.binary.gschema.xml

BINARY_ALIAS=	python3=${PYTHON_CMD}
MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-install:
	@${REINPLACE_CMD} -i '' -e '1s|^#!.*|#!${PYTHON_CMD}|' ${STAGEDIR}${PREFIX}/bin/${PORTNAME}

.include <bsd.port.mk>
