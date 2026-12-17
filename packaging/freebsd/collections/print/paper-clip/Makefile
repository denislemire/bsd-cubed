PORTNAME=	paper-clip
DISTVERSION=	5.5
CATEGORIES=	print gnome
USE_GITHUB=	yes
GH_ACCOUNT=	Diego-Ivan
GH_PROJECT=	Paper-Clip
GH_TAGNAME=	c4db98e0bc2b8921d78c9e3fbf3d85ad2a124bd0

MAINTAINER=	denis@lemire.name
COMMENT=	Edit PDF metadata
WWW=		https://apps.gnome.org/PdfMetadataEditor/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/COPYING

LIB_DEPENDS=	libexempi.so:textproc/exempi \
		libpoppler-glib.so:graphics/poppler-glib

USES=		desktop-file-utils gettext gnome meson pkgconfig vala:build
USE_GNOME=	glib20 gtk40 libadwaita
GLIB_SCHEMAS=	io.github.diegoivan.pdf_metadata_editor.gschema.xml

.include <bsd.port.mk>
