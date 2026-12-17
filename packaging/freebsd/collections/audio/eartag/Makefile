PORTNAME=	eartag
DISTVERSION=	1.0.3
CATEGORIES=	audio gnome
MASTER_SITES=	https://gitlab.gnome.org/World/eartag/-/archive/1.0.3/

MAINTAINER=	denis@lemire.name
COMMENT=	Edit audio file metadata
WWW=		https://apps.gnome.org/EarTag/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}aiofiles>0:devel/py-aiofiles@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}aiohttp-retry>0:www/py-aiohttp-retry@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}audioread>0:audio/py-audioread@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}filetype>0:devel/py-filetype@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}mutagen>0:audio/py-mutagen@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pillow>0:graphics/py-pillow@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pyacoustid>0:audio/py-pyacoustid@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}xxhash>0:devel/py-xxhash@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python shebangfix
SHEBANG_FILES=	build-aux/meson/postinstall.py
USE_GNOME=	gdkpixbuf glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	app.drey.EarTag.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|" ${WRKSRC}/src/meson.build
	@${REINPLACE_CMD} -e "s|find_program('python3')|find_program('${PYTHON_CMD}')|" ${WRKSRC}/tests/meson.build

.include <bsd.port.mk>
