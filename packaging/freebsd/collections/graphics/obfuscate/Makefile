PORTNAME=	obfuscate
DISTVERSION=	0.0.10
CATEGORIES=	graphics gnome
MASTER_SITES=	https://gitlab.gnome.org/World/obfuscate/-/archive/0.0.10/
DISTNAME=	obfuscate-0.0.10
DISTFILES=	${DISTNAME}${EXTRACT_SUFX}

MAINTAINER=	denis@lemire.name
COMMENT=	Censor private information in images
WWW=		https://apps.gnome.org/Obfuscate/

LICENSE=	GPLv3+
LICENSE_FILE=	${WRKSRC}/LICENSE.md

USES=		cargo desktop-file-utils gettext gnome meson pkgconfig
USE_GNOME=	glib20 gtk40 libadwaita
CARGO_CRATES=	aho-corasick-1.1.3 \
		anyhow-1.0.81 \
		autocfg-1.1.0 \
		bitflags-2.5.0 \
		block-0.1.6 \
		cairo-rs-0.19.2 \
		cairo-sys-rs-0.19.2 \
		cc-1.0.90 \
		cfg-expr-0.15.7 \
		env_logger-0.10.2 \
		equivalent-1.0.1 \
		field-offset-0.3.6 \
		futures-channel-0.3.30 \
		futures-core-0.3.30 \
		futures-executor-0.3.30 \
		futures-io-0.3.30 \
		futures-macro-0.3.30 \
		futures-task-0.3.30 \
		futures-util-0.3.30 \
		gdk-pixbuf-0.19.2 \
		gdk-pixbuf-sys-0.19.0 \
		gdk4-0.8.1 \
		gdk4-sys-0.8.1 \
		gettext-rs-0.7.0 \
		gettext-sys-0.21.3 \
		gio-0.19.3 \
		gio-sys-0.19.0 \
		glib-0.19.3 \
		glib-macros-0.19.3 \
		glib-sys-0.19.0 \
		gobject-sys-0.19.0 \
		graphene-rs-0.19.2 \
		graphene-sys-0.19.0 \
		gsk4-0.8.1 \
		gsk4-sys-0.8.1 \
		gtk4-0.8.1 \
		gtk4-macros-0.8.1 \
		gtk4-sys-0.8.1 \
		hashbrown-0.14.3 \
		heck-0.5.0 \
		hermit-abi-0.3.9 \
		humantime-2.1.0 \
		indexmap-2.2.6 \
		is-terminal-0.4.12 \
		lazy_static-1.4.0 \
		libadwaita-0.6.0 \
		libadwaita-sys-0.6.0 \
		libc-0.2.153 \
		locale_config-0.3.0 \
		log-0.4.21 \
		malloc_buf-0.0.6 \
		memchr-2.7.1 \
		memoffset-0.9.0 \
		objc-0.2.7 \
		objc-foundation-0.1.1 \
		objc_id-0.1.1 \
		pango-0.19.3 \
		pango-sys-0.19.0 \
		pin-project-lite-0.2.13 \
		pin-utils-0.1.0 \
		pkg-config-0.3.30 \
		pretty_env_logger-0.5.0 \
		proc-macro-crate-3.1.0 \
		proc-macro-error-1.0.4 \
		proc-macro-error-attr-1.0.4 \
		proc-macro2-1.0.79 \
		quote-1.0.35 \
		regex-1.10.4 \
		regex-automata-0.4.6 \
		regex-syntax-0.8.2 \
		rustc_version-0.4.0 \
		semver-1.0.22 \
		serde-1.0.197 \
		serde_derive-1.0.197 \
		serde_spanned-0.6.5 \
		slab-0.4.9 \
		smallvec-1.13.2 \
		syn-1.0.109 \
		syn-2.0.55 \
		system-deps-6.2.2 \
		target-lexicon-0.12.14 \
		temp-dir-0.1.13 \
		termcolor-1.4.1 \
		thiserror-1.0.58 \
		thiserror-impl-1.0.58 \
		toml-0.8.12 \
		toml_datetime-0.6.5 \
		toml_edit-0.21.1 \
		toml_edit-0.22.9 \
		unicode-ident-1.0.12 \
		version-compare-0.2.0 \
		version_check-0.9.4 \
		winapi-0.3.9 \
		winapi-i686-pc-windows-gnu-0.4.0 \
		winapi-util-0.1.6 \
		winapi-x86_64-pc-windows-gnu-0.4.0 \
		windows-sys-0.52.0 \
		windows-targets-0.52.4 \
		windows_aarch64_gnullvm-0.52.4 \
		windows_aarch64_msvc-0.52.4 \
		windows_i686_gnu-0.52.4 \
		windows_i686_msvc-0.52.4 \
		windows_x86_64_gnu-0.52.4 \
		windows_x86_64_gnullvm-0.52.4 \
		windows_x86_64_msvc-0.52.4 \
		winnow-0.5.40 \
		winnow-0.6.5
CARGO_BUILD=	no
CARGO_INSTALL=	no
CARGO_TEST=	no
MAKE_ENV=	${CARGO_ENV}
GLIB_SCHEMAS=	com.belmoussaoui.Obfuscate.gschema.xml

post-patch:
	@${REINPLACE_CMD} -e "s|meson.project_build_root() / 'cargo-home'|'${CARGO_HOME}'|" ${WRKSRC}/src/meson.build

.include <bsd.port.mk>
