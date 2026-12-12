PORTNAME=	wordbook
DISTVERSION=	1.0.0
CATEGORIES=	deskutils gnome
MASTER_SITES=	https://en-word.net/static/:wordnet \
		https://raw.githubusercontent.com/globalwordnet/english-wordnet/2025-edition/:wordnetlicense
DISTFILES=	english-wordnet-2025-plus.xml.gz:wordnet \
		LICENSE.md:wordnetlicense WNDB_License.txt:wordnetlicense
DIST_SUBDIR=	wordbook
EXTRACT_ONLY=	${DISTFILES:C/:[^:]+$//:M*.tar.gz}
USE_GITHUB=	yes
GH_ACCOUNT=	mufeedali
GH_PROJECT=	Wordbook
GH_TAGNAME=	1.0.0
GH_TUPLE=	mufeedali:wn:9b51a749ff167a0b0ded55fc5b23448a0e21eb45:wn/subprojects/wn

MAINTAINER=	denis@lemire.name
COMMENT=	Look up words using WordNet
WWW=		https://apps.gnome.org/Wordbook/

LICENSE=	GPLv3+ MIT CC-BY-4.0 WORDNET
LICENSE_COMB=	multi
LICENSE_FILE_GPLv3+=	${WRKSRC}/LICENSE
LICENSE_FILE_MIT=	${WRKSRC}/subprojects/wn/LICENSE
LICENSE_FILE_CC-BY-4.0=	${DISTDIR}/${DIST_SUBDIR}/LICENSE.md
LICENSE_NAME_WORDNET=	Princeton WordNet License
LICENSE_FILE_WORDNET=	${DISTDIR}/${DIST_SUBDIR}/WNDB_License.txt
LICENSE_PERMS_WORDNET=	dist-mirror dist-sell pkg-mirror pkg-sell auto-accept

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler \
		${PYTHON_PKGNAMEPREFIX}backports.zstd>0:devel/py-backports.zstd@${PY_FLAVOR}
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}backports.zstd>0:devel/py-backports.zstd@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}httpx>0:www/py-httpx@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pydantic2>0:devel/py-pydantic2@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}rapidfuzz>0:devel/py-rapidfuzz@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita introspection:build pygobject3
GLIB_SCHEMAS=	dev.mufeed.Wordbook.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-extract:
	${CP} ${DISTDIR}/${DIST_SUBDIR}/english-wordnet-2025-plus.xml.gz ${WRKSRC}/data/

post-patch:
	@${REINPLACE_CMD} -e "s|find_program('python3')|find_program('${PYTHON_CMD}')|" ${WRKSRC}/data/meson.build
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" \
		${WRKSRC}/meson.build \
		${WRKSRC}/data/meson.build \
		${WRKSRC}/wordbook/meson.build

.include <bsd.port.mk>
