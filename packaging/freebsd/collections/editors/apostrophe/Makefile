PORTNAME=	apostrophe
DISTVERSION=	3.5
CATEGORIES=	editors gnome
MASTER_SITES=	https://gitlab.gnome.org/World/apostrophe/-/archive/v3.5/
DISTNAME=	apostrophe-v3.5

MAINTAINER=	denis@lemire.name
COMMENT=	Edit Markdown
WWW=		https://apps.gnome.org/Apostrophe/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

LIB_DEPENDS=	libwebkitgtk-6.0.so:www/webkit2-gtk@60 \
		libgtksourceview-5.so:x11-toolkits/gtksourceview5 \
		libspelling-1.so:x11-toolkits/libspelling
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}chardet>0:textproc/py-chardet@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}regex>0:textproc/py-regex@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pypandoc>0:textproc/py-pypandoc@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python shebangfix
USE_GNOME=	glib20 gtk40 libadwaita introspection:build pygobject3
SHEBANG_FILES=	build-aux/meson_post_install.py build-aux/meson_post_config.py
GLIB_SCHEMAS=	org.gnome.gitlab.somas.Apostrophe.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" ${WRKSRC}/meson.build

post-install:
	@${REINPLACE_CMD} -i '' -e '1s|^#!.*|#!${PYTHON_CMD}|' ${STAGEDIR}${PREFIX}/bin/apostrophe

.include <bsd.port.mk>
