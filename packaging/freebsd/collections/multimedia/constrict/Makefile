PORTNAME=	constrict
DISTVERSION=	26.10
CATEGORIES=	multimedia gnome
MASTER_SITES=	https://gitlab.gnome.org/World/Constrict/-/archive/26.10/
DISTNAME=	Constrict-26.10

MAINTAINER=	denis@lemire.name
COMMENT=	Compress videos to a target size
WWW=		https://apps.gnome.org/Constrict/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler
RUN_DEPENDS=	ffmpeg:multimedia/ffmpeg

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	io.github.wartybix.Constrict.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|g" \
		${WRKSRC}/src/meson.build

.include <bsd.port.mk>
