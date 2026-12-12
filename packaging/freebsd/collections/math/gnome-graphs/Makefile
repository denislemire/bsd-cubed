PORTNAME=	gnome-graphs
DISTVERSION=	2.0.10
CATEGORIES=	math gnome
MASTER_SITES=	https://gitlab.gnome.org/World/Graphs/-/archive/v2.0.10/
DISTNAME=	Graphs-v2.0.10

MAINTAINER=	denis@lemire.name
COMMENT=	Plot and manipulate data
WWW=		https://apps.gnome.org/Graphs/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler \
		itstool:textproc/itstool \
		${RUN_DEPENDS}
LIB_DEPENDS=	libgee-0.8.so:devel/libgee
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}gio-pyio>0:devel/py-gio-pyio@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}matplotlib>0:math/py-matplotlib@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}numexpr>0:math/py-numexpr@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}numpy>0:math/py-numpy@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}scipy>0:science/py-scipy@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}sympy>0:math/py-sympy@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python shared-mime-info sqlite:3 vala:build
USE_GNOME=	cairo glib20 gtk40 libadwaita introspection:build pygobject3
GLIB_SCHEMAS=	se.sjoerd.Graphs.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3'|find_installation('${PYTHON_CMD}'|" ${WRKSRC}/meson.build

post-install:
	@${REINPLACE_CMD} -i '' -e '1s|^#!/usr/bin/env python3$$|#!${PYTHON_CMD}|' \
		${STAGEDIR}${PREFIX}/bin/graphs

.include <bsd.port.mk>
