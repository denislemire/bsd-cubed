PORTNAME=	bsd3-gdm-fingerprint
DISTVERSION=	0.1.0
CATEGORIES=	security
MASTER_SITES=
DISTFILES=

MAINTAINER=	denis@lemire.name
COMMENT=	Optional local fingerprint authentication for BSD³ GDM
WWW=		https://bsd3.sh/

LICENSE=	BSD2CLAUSE

RUN_DEPENDS=	fprintd>=1.94.4:security/fprintd \
		gdm>=51.2_2:x11/gdm \
		gnome-shell>=51.2_1:x11/gnome-shell \
		gnome-keyring>=51.1:security/gnome-keyring

NO_ARCH=	yes
NO_BUILD=	yes
SUB_FILES=	bsd3-gdm-fingerprint
PLIST_FILES=	"@sample etc/pam.d/bsd3-gdm-fingerprint.sample"

do-install:
	${MKDIR} ${STAGEDIR}${PREFIX}/etc/pam.d
	${INSTALL_DATA} ${WRKDIR}/bsd3-gdm-fingerprint \
		${STAGEDIR}${PREFIX}/etc/pam.d/bsd3-gdm-fingerprint.sample

.include <bsd.port.mk>
