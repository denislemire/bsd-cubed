PORTNAME=	gnome-disk-utility
DISTVERSION=	46.1
PORTREVISION=	1
CATEGORIES=	sysutils gnome
MASTER_SITES=	GNOME
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Inspect and manage disks with GNOME
WWW=		https://apps.gnome.org/DiskUtility/

LICENSE=	GPLv2+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libcanberra-gtk3.so:audio/libcanberra-gtk3 \
		libdvdread.so:multimedia/libdvdread \
		libhandy-1.so:x11-toolkits/libhandy \
		libnotify.so:devel/libnotify \
		libpwquality.so:security/libpwquality \
		libsecret-1.so:security/libsecret \
		libudisks2.so:sysutils/libudisks
RUN_DEPENDS=	bsdisks:sysutils/bsdisks

USES=		desktop-file-utils gettext gnome meson pkgconfig shared-mime-info tar:xz
USE_GNOME=	glib20 gtk30
MESON_ARGS=	-Dlogind=none -Dgsd_plugin=false -Dman=false
GLIB_SCHEMAS=	org.gnome.Disks.gschema.xml

.include <bsd.port.mk>
