#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
# Use the release's decoders inside glycin-builtin on FreeBSD.
set -eu
files=$(dirname "$0")
src=$1
cd "$2"
cat >> Cargo.toml <<'TOML'

[dependencies.cairo-rs]
version = "0.22"
[dependencies.gio]
version = "0.22"
[dependencies.gdk-pixbuf]
version = "0.22"
[dependencies.glycin-common]
version = "2"
[dependencies.gufo-svg]
version = "0.5"
[dependencies.rsvg]
package = "librsvg-rebind"
version = "0.3"
[dependencies.libheif-rs]
version = "2.7"
default-features = false
features = ["v1_20"]
[dependencies.safe-transmute]
version = "0.11"
TOML

cp "$files/formats.rs" "$files/heif.rs" src/
# Take the still image and color conversion routines, omitting IPC and animation.
sed -n '/^fn rgb_chroma(/,/^fn animated_worker(/{ /^fn animated_worker(/!p; }
    /^fn decode</,$p' "$src/glycin-heif/src/main.rs" >> src/heif.rs
# Keep XML limits and avoid granting external resource access. Reject oversized
# requests instead of leaving the caller waiting on the frame channel.
cp "$src/glycin-svg/src/bin/glycin-svg.rs" src/svg.rs
patch -F 0 -p0 < "$files/builtin.patch"

sed '/^ExposeBaseDir/d' "$src/glycin-svg/glycin-svg.conf" >> glycin-image-rs.conf
sed '/^\[editor:/,$d' "$src/glycin-jxl/glycin-jxl.conf" >> glycin-image-rs.conf
cat >> glycin-image-rs.conf <<'CONF'

[loader:image/heif]
Exec=@EXEC@
Identifiers=4:ftypheic;4:ftypheix;4:ftyphevc;4:ftyphevx;4:ftypmif1;4:ftypmsf1;
Extension=heic

[loader:image/avif]
Exec=@EXEC@
Identifiers=4:ftypavif;4:ftypavis;
Extension=avif
CONF
