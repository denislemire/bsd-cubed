PORTNAME=	freebsd-bluewave
DISTVERSION=	0.1.0
CATEGORIES=	net-mgmt gnome

MAINTAINER=	denis@lemire.name
COMMENT=	FreeBSD Bluetooth devices and headset batteries in GNOME Quick Settings
WWW=		https://github.com/denislemire/freebsd-bluewave

LICENSE=	BSD2CLAUSE
LICENSE_FILE=	${WRKSRC}/LICENSE

LIB_DEPENDS=	libadwaita-1.so:x11-toolkits/libadwaita \
		libgraphene-1.0.so:graphics/graphene \
		libvulkan.so:graphics/vulkan-loader
RUN_DEPENDS=	dbus-daemon:devel/dbus \
		gnome-shell>=51:x11/gnome-shell \
		kgx:x11/gnome-console \
		sudo:security/sudo
TEST_DEPENDS=	dbus-run-session:devel/dbus

USES=		gnome pkgconfig
USE_GITHUB=	yes
GH_ACCOUNT=	denislemire
GH_TAGNAME=	fb0b407d232caed4d2588a2e1c6a254b23cbd1aa
USE_GNOME=	cairo gdkpixbuf glib20 gtk40

MAKE_ARGS=	LOCALBASE=${LOCALBASE} PREFIX=${PREFIX}
TEST_TARGET=	test

do-install:
	cd ${WRKSRC} && ${SETENV} ${MAKE_ENV} ${MAKE_CMD} ${MAKE_ARGS} \
		DESTDIR=${STAGEDIR} install
	${STRIP_CMD} ${STAGEDIR}${PREFIX}/bin/bluewave \
		${STAGEDIR}${PREFIX}/libexec/bluewaved

.include <bsd.port.mk>
