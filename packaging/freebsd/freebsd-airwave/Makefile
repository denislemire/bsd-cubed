PORTNAME=	freebsd-airwave
DISTVERSION=	0.1.0.a4
PORTREVISION=	2
CATEGORIES=	net-mgmt gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Native FreeBSD Wi-Fi controls for GNOME Quick Settings
WWW=		https://github.com/denislemire/freebsd-airwave

LICENSE=	BSD2CLAUSE
LICENSE_FILE=	${WRKSRC}/LICENSE

LIB_DEPENDS=	libadwaita-1.so:x11-toolkits/libadwaita \
		libgraphene-1.0.so:graphics/graphene \
		libvulkan.so:graphics/vulkan-loader \
		libjson-c.so:devel/json-c
RUN_DEPENDS=	gnome-shell>=47:x11/gnome-shell \
		dbus-daemon:devel/dbus polkit>0:sysutils/polkit
TEST_DEPENDS=	dbus-run-session:devel/dbus \
		${PYTHON_PKGNAMEPREFIX}pygobject>0:devel/py-pygobject

USES=		gnome pkgconfig python:3.12,build ssl
USE_GITHUB=	yes
GH_ACCOUNT=	denislemire
GH_TAGNAME=	3df70f49e3090563183624b4bf352ec045cb4449
USE_GNOME=	cairo gdkpixbuf glib20 gtk40
MAKE_ARGS=	DEBUGFLAGS= PYTHON=${PYTHON_CMD}
TEST_TARGET=	test

do-install:
	cd ${WRKSRC} && ${SETENV} DESTDIR=${STAGEDIR} PREFIX=${PREFIX} \
		${PYTHON_CMD} tools/install.py
	${STRIP_CMD} ${STAGEDIR}${PREFIX}/bin/airwave \
		${STAGEDIR}${PREFIX}/sbin/airwaved

.include <bsd.port.mk>
