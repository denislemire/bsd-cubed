PORTNAME=	gradia
DISTVERSION=	1.14.0
CATEGORIES=	graphics gnome
USE_GITHUB=	yes
GH_ACCOUNT=	AlexanderVanhee
GH_PROJECT=	Gradia
GH_TAGNAME=	3ac3d8170233c835ea6b69f608a3d773c90950bb

MAINTAINER=	denis@lemire.name
COMMENT=	Annotate screenshots
WWW=		https://apps.gnome.org/Gradia/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
LIB_DEPENDS=	libgtksourceview-5.so:x11-toolkits/gtksourceview5 \
		libportal.so:deskutils/libportal \
		libportal-gtk4.so:deskutils/libportal-gtk4
RUN_DEPENDS=	${PYTHON_PKGNAMEPREFIX}pillow>0:graphics/py-pillow@${PY_FLAVOR} \
		${PYTHON_PKGNAMEPREFIX}pytesseract>0:graphics/py-pytesseract@${PY_FLAVOR}

USES=		desktop-file-utils gettext gnome meson pkgconfig python shebangfix
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
SHEBANG_FILES=	gradia/gradia.in
GLIB_SCHEMAS=	be.alexandervanhee.gradia.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|/app/|${LOCALBASE}/|g" \
		-e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" ${WRKSRC}/meson.build

.include <bsd.port.mk>
