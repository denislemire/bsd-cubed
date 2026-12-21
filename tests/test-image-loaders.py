#!/usr/bin/env python3.12
# SPDX-License-Identifier: BSD-2-Clause
"""Run on FreeBSD with Gly-2, PyGObject, ImageMagick, libheif and libjxl."""
import gzip
from pathlib import Path
import subprocess
import tempfile
import gi

gi.require_version('Gly', '2')
from gi.repository import Gio, GLib, Gly


def check(path, dimensions):
    image = Gly.Loader.new(Gio.File.new_for_path(str(path))).load()
    frame = image.next_frame()
    assert (frame.get_width(), frame.get_height()) == dimensions, path
    if path.suffix in ('.svg', '.svgz'):
        # Oversized requests must return an error and leave the renderer usable.
        request = Gly.FrameRequest.new()
        request.set_scale(44000, 44000)
        try:
            image.get_specific_frame(request)
        except GLib.Error as error:
            assert 'SVG dimensions exceed' in str(error), error
        else:
            raise AssertionError('oversized SVG accepted')
        for width in (640, 1280):
            request = Gly.FrameRequest.new()
            request.set_scale(width, width)
            frame = image.get_specific_frame(request)
            assert (frame.get_width(), frame.get_height()) == (width, width * 3 // 4)
    print('Decoded', path.name)


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    svg = b'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 240"><rect width="320" height="240" fill="red"/></svg>'
    (root / 'test.svg').write_bytes(svg)
    (root / 'test.svgz').write_bytes(gzip.compress(svg))
    for ext in ('svg', 'svgz'):
        check(root / ('test.' + ext), (320, 240))
    png = root / 'test.png'
    subprocess.run(['magick', '-size', '321x239', 'gradient:red-blue', '-depth', '8', png], check=True)
    for ext in ('heic', 'avif'):
        subprocess.run(['heif-enc', png, '-o', png.with_suffix('.' + ext)], check=True)
    png.with_suffix('.heif').write_bytes(png.with_suffix('.heic').read_bytes())
    subprocess.run(['cjxl', png, png.with_suffix('.jxl'), '-d', '0'], check=True)
    for ext in ('png', 'heic', 'heif', 'avif', 'jxl'):
        check(png.with_suffix('.' + ext), (321, 239))
