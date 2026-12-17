PORTNAME=	gnome-software
DISTVERSION=	51.1
CATEGORIES=	sysutils gnome
MASTER_SITES=	GNOME
DIST_SUBDIR=	gnome

MAINTAINER=	denis@lemire.name
COMMENT=	Browse and install applications with GNOME
WWW=		https://apps.gnome.org/Software/

LICENSE=	GPLv2+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libappstream.so:devel/appstream \
		libjson-glib-1.0.so:devel/json-glib \
		libpackagekit-glib2.so:ports-mgmt/packagekit \
		libpolkit-gobject-1.so:sysutils/polkit \
		libsoup-3.0.so:devel/libsoup3 \
		libxmlb.so:textproc/libxmlb
RUN_DEPENDS=	gsettings-desktop-schemas>0:devel/gsettings-desktop-schemas

USES=		desktop-file-utils gettext gnome meson pkgconfig tar:xz
USE_GNOME=	gdkpixbuf glib20 gtk40 libadwaita
MESON_ARGS=	-Dpackagekit=true -Dtests=false -Dman=false -Dfwupd=false \
		-Dflatpak=false -Dmalcontent=false -Dwebapps=false \
		-Dhardcoded_foss_webapps=false -Dhardcoded_proprietary_webapps=false \
		-Dgudev=false -Dgtk_doc=false -Dsysprof=disabled
GLIB_SCHEMAS=	org.gnome.software.gschema.xml

.include <bsd.port.mk>
