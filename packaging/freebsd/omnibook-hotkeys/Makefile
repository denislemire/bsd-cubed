PORTNAME=	omnibook-hotkeys
DISTVERSION=	0.2.0
CATEGORIES=	sysutils gnome

MAINTAINER=	denis@lemire.name
COMMENT=	HP OmniBook 5 audio LED listener and model-specific hotkey sources
WWW=		https://github.com/denislemire/omnibook-hotkeys

LIB_DEPENDS=	libpulse.so:audio/pulseaudio

USES=		pkgconfig
USE_CSTD=	c11
USE_GITHUB=	yes
GH_ACCOUNT=	denislemire
GH_TAGNAME=	a920104b91387550920e9fa4d5d9a88763f26950

SUB_FILES=	omnibook-leds omnibook-leds.desktop

do-build:
	cd ${WRKSRC} && ${CC} ${CFLAGS} ${CPPFLAGS} -o omnibook-micmute \
		tools/omnibook-micmute/omnibook-micmute.c ${LDFLAGS} \
		`${LOCALBASE}/bin/pkg-config --cflags --libs libpulse`

do-test:
	/bin/sh -n ${WRKDIR}/omnibook-leds
	@cd ${WRKSRC} && for patch in patches/*.patch gnome/*.patch; do \
		${GREP} -q '^@@ ' "$$patch" || exit 1; done
	@cd ${WRKSRC} && ${GREP} -q 'omnibook_kbdlight_percent' tools/omnibook_kbdlight/*.c

do-install:
	${MKDIR} ${STAGEDIR}${DATADIR} ${STAGEDIR}${EXAMPLESDIR}
	${INSTALL_PROGRAM} ${WRKSRC}/omnibook-micmute ${STAGEDIR}${PREFIX}/libexec/omnibook-audio-leds
	${INSTALL_SCRIPT} ${WRKDIR}/omnibook-leds ${STAGEDIR}${PREFIX}/bin/
	${INSTALL_DATA} ${WRKDIR}/omnibook-leds.desktop ${STAGEDIR}${EXAMPLESDIR}/
	cd ${WRKSRC} && ${COPYTREE_SHARE} "README.md docs patches gnome tools" \
		${STAGEDIR}${DATADIR} "! -name .gitignore ! -name build-package.sh"

.include <bsd.port.mk>
