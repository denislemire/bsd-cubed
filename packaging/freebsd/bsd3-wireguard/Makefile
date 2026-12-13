PORTNAME=	bsd3-wireguard
DISTVERSION=	0.1.0
CATEGORIES=	net-mgmt gnome
MASTER_SITES=
DISTFILES=

MAINTAINER=	denis@lemire.name
COMMENT=	GNOME Quick Settings control for a FreeBSD WireGuard profile
WWW=		https://bsd3.sh/handbook/#wireguard

LICENSE=	BSD2CLAUSE

RUN_DEPENDS=	gnome-shell>=51:x11/gnome-shell \
		wg-quick:net/wireguard-tools \
		sudo:security/sudo
TEST_DEPENDS=	gjs:lang/gjs

NO_ARCH=	yes
NO_BUILD=	yes
NO_WRKSUBDIR=	yes
EXTDIR=		share/gnome-shell/extensions/bsd3-wireguard@denislemire.github.io
PLIST_SUB=	EXTDIR=${EXTDIR}

do-extract:
	@${MKDIR} ${WRKSRC}
	@${CP} ${FILESDIR}/* ${WRKSRC}/

post-patch:
	@${REINPLACE_CMD} -e 's|@PREFIX@|${PREFIX}|g; s|@LOCALBASE@|${LOCALBASE}|g' \
		${WRKSRC}/extension.js ${WRKSRC}/bsd3-wg ${WRKSRC}/sudoers.example

do-test:
	cd ${WRKSRC} && gjs -m test-policy.js
	/bin/sh -n ${WRKSRC}/bsd3-wg
	${LOCALBASE}/sbin/visudo -c -f ${WRKSRC}/sudoers.example

do-install:
	${MKDIR} ${STAGEDIR}${PREFIX}/${EXTDIR} ${STAGEDIR}${EXAMPLESDIR}
	${INSTALL_DATA} ${WRKSRC}/extension.js ${WRKSRC}/metadata.json \
		${WRKSRC}/policy.js ${STAGEDIR}${PREFIX}/${EXTDIR}/
	${INSTALL_SCRIPT} ${WRKSRC}/bsd3-wg ${STAGEDIR}${PREFIX}/libexec/
	${INSTALL_DATA} ${WRKSRC}/sudoers.example ${STAGEDIR}${EXAMPLESDIR}/

.include <bsd.port.mk>
