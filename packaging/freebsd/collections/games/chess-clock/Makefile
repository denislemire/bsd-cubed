PORTNAME=	chess-clock
DISTVERSION=	0.6.3
CATEGORIES=	games gnome
MASTER_SITES=	https://gitlab.gnome.org/World/chess-clock/-/archive/v0.6.3-currently-unsigned/
DISTNAME=	chess-clock-v0.6.3-currently-unsigned

MAINTAINER=	denis@lemire.name
COMMENT=	Time games of over-the-board chess
WWW=		https://apps.gnome.org/Chessclock/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libgsound.so:audio/gsound

USES=		desktop-file-utils gettext gnome meson pkgconfig python
USE_GNOME=	glib20 gtk40 libadwaita pygobject3
GLIB_SCHEMAS=	eu.fortysixandtwo.chessclock.gschema.xml

MAKE_ENV+=	PYTHONDONTWRITEBYTECODE=1

post-patch:
	@${REINPLACE_CMD} -e "s|find_installation('python3')|find_installation('${PYTHON_CMD}')|" ${WRKSRC}/src/meson.build

.include <bsd.port.mk>
