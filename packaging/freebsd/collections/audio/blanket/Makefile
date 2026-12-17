PORTNAME=	blanket
DISTVERSION=	0.8.0
CATEGORIES=	audio gnome
USE_GITHUB=	yes
GH_ACCOUNT=	rafaelmardojai
GH_PROJECT=	blanket
GH_TAGNAME=	0.8.0

MAINTAINER=	denis@lemire.name
COMMENT=	Listen to ambient sounds
WWW=		https://apps.gnome.org/Blanket/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler

USES=		desktop-file-utils gettext gnome meson pkgconfig gstreamer python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
USE_GSTREAMER=	bad good ogg vorbis
GLIB_SCHEMAS=	com.rafaelmardojai.Blanket.gschema.xml

BINARY_ALIAS=	python3=${PYTHON_CMD}
MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-install:
	@${REINPLACE_CMD} -i '' -e '1s|^#!.*|#!${PYTHON_CMD}|' ${STAGEDIR}${PREFIX}/bin/${PORTNAME}

.include <bsd.port.mk>
