PORTNAME=	gmarkdown
DISTVERSION=	0.1.0
PORTREVISION=	3
CATEGORIES=	deskutils gnome

MAINTAINER=	denis@generic.business
COMMENT=	GitHub-style Markdown viewer for GNOME
WWW=		https://github.com/denislemire/gmarkdown

LICENSE=	BSD2CLAUSE
LICENSE_FILE=	${WRKSRC}/LICENSE

LIB_DEPENDS=	libwebkitgtk-6.0.so:www/webkit2-gtk@60 \
		libcmark-gfm.so:textproc/cmark-gfm

USES=		desktop-file-utils gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
USE_GITHUB=	yes
GH_ACCOUNT=	denislemire
GH_TAGNAME=	99ed3b43a2acefbd913f92ef95a4d9b41f597aa7

post-patch:
	${CP} ${FILESDIR}/preview.c ${FILESDIR}/test-preview.sh ${WRKSRC}/
	${CP} ${FILESDIR}/gmarkdown.js ${WRKSRC}/gmarkdown.js.in
	${CAT} ${FILESDIR}/preview.meson >> ${WRKSRC}/meson.build

.include <bsd.port.mk>
