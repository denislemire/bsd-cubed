PORTNAME=	bobby
DISTVERSION=	51.0.2
CATEGORIES=	databases gnome
USE_GITHUB=	yes
GH_ACCOUNT=	hbons
GH_PROJECT=	Bobby
GH_TAGNAME=	v51.0.2

MAINTAINER=	denis@lemire.name
COMMENT=	Browse SQLite databases
WWW=		https://apps.gnome.org/Bobby/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE.txt

USES=		cargo desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
CARGO_CRATES=	autocfg-1.5.1 \
		bitflags-2.13.2 \
		cairo-rs-0.22.9 \
		cairo-sys-rs-0.22.9 \
		cc-1.6.0 \
		cfg-expr-0.20.10 \
		equivalent-1.0.2 \
		fallible-iterator-0.3.0 \
		fallible-streaming-iterator-0.1.9 \
		field-offset-0.3.6 \
		find-msvc-tools-0.1.14 \
		foldhash-0.1.5 \
		futures-channel-0.3.34 \
		futures-core-0.3.34 \
		futures-executor-0.3.34 \
		futures-io-0.3.34 \
		futures-macro-0.3.34 \
		futures-task-0.3.34 \
		futures-util-0.3.34 \
		gdk-pixbuf-0.22.0 \
		gdk-pixbuf-sys-0.22.9 \
		gdk4-0.11.5 \
		gdk4-sys-0.11.5 \
		gio-0.22.10 \
		gio-sys-0.22.9 \
		glib-0.22.10 \
		glib-macros-0.22.9 \
		glib-sys-0.22.9 \
		gobject-sys-0.22.9 \
		graphene-rs-0.22.8 \
		graphene-sys-0.22.9 \
		gsk4-0.11.5 \
		gsk4-sys-0.11.5 \
		gtk4-0.11.5 \
		gtk4-macros-0.11.5 \
		gtk4-sys-0.11.5 \
		hashbrown-0.15.5 \
		hashbrown-0.17.1 \
		hashlink-0.10.0 \
		heck-0.5.0 \
		indexmap-2.14.2 \
		libadwaita-0.9.2 \
		libadwaita-sys-0.9.2 \
		libc-0.2.190 \
		libsqlite3-sys-0.35.0 \
		memchr-2.8.3 \
		memoffset-0.9.1 \
		pango-0.22.9 \
		pango-sys-0.22.9 \
		pin-project-lite-0.2.17 \
		pkg-config-0.3.34 \
		proc-macro-crate-3.5.0 \
		proc-macro2-1.0.107 \
		quote-1.0.47 \
		rusqlite-0.37.0 \
		rustc_version-0.4.1 \
		semver-1.0.28 \
		serde_core-1.0.229 \
		serde_derive-1.0.229 \
		serde_spanned-1.1.1 \
		shlex-2.0.1 \
		slab-0.4.12 \
		smallvec-1.16.2 \
		syn-3.0.6 \
		system-deps-7.0.8 \
		system-deps-9.0.0 \
		target-lexicon-0.13.5 \
		toml-1.1.6+spec-1.1.0 \
		toml_datetime-1.1.1+spec-1.1.0 \
		toml_edit-0.25.15+spec-1.1.0 \
		toml_parser-1.1.3+spec-1.1.0 \
		toml_writer-1.1.2+spec-1.1.0 \
		unicode-ident-1.0.26 \
		vcpkg-0.2.15 \
		version-compare-0.2.1 \
		windows-link-0.2.1 \
		windows-sys-0.61.2 \
		winnow-1.0.4
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}
GLIB_SCHEMAS=	studio.planetpeanut.Bobby.gschema.xml

.include <bsd.port.mk>
