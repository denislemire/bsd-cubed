PORTNAME=	drum-machine
DISTVERSION=	2.2.0
CATEGORIES=	audio gnome
USE_GITHUB=	yes
GH_ACCOUNT=	revisto
GH_PROJECT=	drum-machine
GH_TAGNAME=	v2.2.0

MAINTAINER=	denis@lemire.name
COMMENT=	Create and play drum beats
WWW=		https://apps.gnome.org/DrumMachine/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler>0:devel/blueprint-compiler
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}numpy>0:math/py-numpy@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}game>0:devel/py-game@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}mido>0:multimedia/py-mido@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	io.github.revisto.drum-machine.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" ${WRKSRC}/src/meson.build

.include <bsd.port.mk>
