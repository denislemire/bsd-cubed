PORTNAME=	iotas
DISTVERSION=	2026.10
CATEGORIES=	deskutils gnome
MASTER_SITES=	https://gitlab.gnome.org/World/iotas/-/archive/2026.10/
DISTNAME=	iotas-2026.10

MAINTAINER=	denis@lemire.name
COMMENT=	Write and sync notes
WWW=		https://apps.gnome.org/Iotas/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libgtksourceview-5.so:x11-toolkits/gtksourceview5
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}pygtkspellcheck>0:textproc/py-pygtkspellcheck@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}requests>0:www/py-requests@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}markdown-it-py>0:textproc/py-markdown-it-py@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}linkify-it-py>0:textproc/py-linkify-it-py@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}mdit-py-plugins>0:textproc/py-mdit-py-plugins@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pypandoc>0:textproc/py-pypandoc@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}packaging>0:devel/py-packaging@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita introspection:build pygobject3
GLIB_SCHEMAS=	org.gnome.World.Iotas.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" ${WRKSRC}/meson.build

.include <bsd.port.mk>
