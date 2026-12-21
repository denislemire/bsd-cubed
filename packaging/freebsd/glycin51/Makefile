PORTNAME=	glycin
DISTVERSION=	2.2.6
PORTREVISION=	1
CATEGORIES=	graphics gnome
MASTER_SITES=	GNOME
DISTFILES=	${DISTNAME}${EXTRACT_SUFX}
DIST_SUBDIR=	gnome

MAINTAINER=	gnome@FreeBSD.org
COMMENT=	Image loading and metadata libraries for GNOME
WWW=		https://gitlab.gnome.org/GNOME/glycin

LICENSE=	LGPL21+ MPL20
LICENSE_COMB=	dual

PATCHELF?=	${LOCALBASE}/bin/patchelf
BUILD_DEPENDS=	${PATCHELF}:sysutils/patchelf
LIB_DEPENDS=	libheif.so:graphics/libheif

RUN_DEPENDS=	${LOCALBASE}/lib/gdk-pixbuf-2.0/${GTK2_VERSION}/loaders/libpixbufloader-jxl.so:graphics/libjxl

USES=		cargo gnome meson pkgconfig tar:xz vala:build
USE_GNOME=	glib20 gtk40 librsvg2 introspection:build
USE_LDCONFIG=	yes

# The release selects glycin-builtin on FreeBSD through its Cargo manifest.
MESON_ARGS=	-Dglycin-loaders=false -Dglycin-thumbnailer=false \
		-Dlto=false -Dtests=false -Dcapi_docs=false -Dpython_tests=false
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}

# FreeBSD selects glycin-builtin. Loupe links its own copy of this crate.
BSD3_SERIES?=	${.CURDIR}/../gnome51

post-patch:
	${SH} ${BSD3_SERIES}/image-loaders/prepare.sh \
		${WRKSRC}/glycin-loaders ${CARGO_VENDOR_DIR}/glycin-image-rs-2.2.4

# Rust cdylibs need a SONAME for pkg to register both providers.
post-install:
.for lib in libglycin-2.so.0 libglycin-gtk4-2.so.0
	${PATCHELF} --set-soname ${lib} ${STAGEDIR}${PREFIX}/lib/${lib}
.endfor

.include <bsd.port.mk>
