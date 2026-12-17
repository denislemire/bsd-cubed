PORTNAME=	deja-dup
DISTVERSION=	50.2
CATEGORIES=	sysutils gnome
MASTER_SITES=	https://gitlab.gnome.org/World/deja-dup/-/archive/50.2/

MAINTAINER=	denis@lemire.name
COMMENT=	Back up personal files with GNOME
WWW=		https://apps.gnome.org/DejaDup/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSES/GPL-3.0-or-later.md

BUILD_DEPENDS=	blueprint-compiler:devel/blueprint-compiler \
		itstool:textproc/itstool
LIB_DEPENDS=	libjson-glib-1.0.so:devel/json-glib \
		libsecret-1.so:security/libsecret \
		libsoup-3.0.so:devel/libsoup3
RUN_DEPENDS=	borg:archivers/py-borgbackup \
		duplicity:sysutils/duplicity \
		restic:sysutils/restic \
		rclone:net/rclone

USES=		desktop-file-utils gettext gnome meson pkgconfig vala:build
USE_GNOME=	glib20 gtk40 libadwaita
MESON_ARGS=	-Dpackagekit=disabled
GLIB_SCHEMAS=	org.gnome.DejaDup.gschema.xml

.include <bsd.port.mk>
