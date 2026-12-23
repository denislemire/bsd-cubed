PORTNAME=	turnstile
DISTVERSIONPREFIX=	v
DISTVERSION=	0.1.11
CATEGORIES=	sysutils

MAINTAINER=	denis@lemire.name
COMMENT=	PAM login tracker and per-user Dinit service manager
WWW=		https://github.com/chimera-linux/turnstile

LICENSE=	BSD2CLAUSE
LICENSE_FILE=	${WRKSRC}/COPYING.md

RUN_DEPENDS=	${LOCALBASE}/sbin/dinit:sysutils/dinit

USES=		compiler:c++17-lang meson
USE_GITHUB=	yes
GH_ACCOUNT=	chimera-linux
USE_RC_SUBR=	turnstiled
MESON_ARGS=	-Dman=false -Ddinit=disabled -Drundir=/var/run \
		-Dpam_moddir=lib -Dpamdir=etc/pam.d

post-install:
	${INSTALL_DATA} ${FILESDIR}/turnstiled.conf \
		${STAGEDIR}${PREFIX}/etc/turnstile/turnstiled.conf.sample
	${RM} ${STAGEDIR}${PREFIX}/etc/turnstile/turnstiled.conf
	${MV} ${STAGEDIR}${PREFIX}/etc/pam.d/turnstiled \
		${STAGEDIR}${PREFIX}/etc/pam.d/turnstiled.sample
	${SED} 's|%%PREFIX%%|${PREFIX}|g' ${FILESDIR}/pam > \
		${STAGEDIR}${PREFIX}/etc/pam.d/turnstiled.sample
	${MKDIR} ${STAGEDIR}${PREFIX}/libexec/turnstile/services
	${SED} 's|%%PREFIX%%|${PREFIX}|g' ${FILESDIR}/bsd3-dinit > \
		${WRKDIR}/bsd3-dinit
	${INSTALL_SCRIPT} ${WRKDIR}/bsd3-dinit ${STAGEDIR}${PREFIX}/libexec/turnstile
	${INSTALL_DATA} ${FILESDIR}/boot ${STAGEDIR}${PREFIX}/libexec/turnstile/services

.include <bsd.port.mk>
