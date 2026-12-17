PORTNAME=	sudokugame
DISTVERSION=	1.8.0
CATEGORIES=	games gnome
USE_GITHUB=	yes
GH_ACCOUNT=	sepehr-rs
GH_PROJECT=	Sudoku
GH_TAGNAME=	v1.8.0

MAINTAINER=	denis@lemire.name
COMMENT=	Solve Sudoku puzzles
WWW=		https://apps.gnome.org/Sudoku/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}sudoku-engine>0:games/py-sudoku-engine@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	io.github.sepehr_rs.Sudoku.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" ${WRKSRC}/meson.build ${WRKSRC}/tests/meson.build

.include <bsd.port.mk>
