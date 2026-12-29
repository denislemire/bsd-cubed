PORTNAME=	forge-sparks
DISTVERSION=	1.1.0
CATEGORIES=	net-im gnome
USE_GITHUB=	yes
GH_ACCOUNT=	rafaelmardojai

MAINTAINER=	denis@lemire.name
COMMENT=	Read Git forge notifications
WWW=		https://apps.gnome.org/ForgeSparks/

LICENSE=	MIT
LICENSE_FILE=	${WRKSRC}/LICENSE

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler \
		gjs:lang/gjs \
		tsc:lang/typescript-go
RUN_DEPENDS=	gjs:lang/gjs \
		libportal-gtk4>0:deskutils/libportal-gtk4 \
		libsecret>0:security/libsecret \
		libsoup3>0:devel/libsoup3

USES=		desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
GLIB_SCHEMAS=	com.mardojai.ForgeSparks.gschema.xml

.include <bsd.port.mk>
