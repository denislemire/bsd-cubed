// SPDX-License-Identifier: BSD-2-Clause
// In-process image readers for the FreeBSD build of Glycin.
use gdk_pixbuf::{PixbufLoader, prelude::*};
use glycin_utils::*;
use std::io::Read;

#[path = "heif.rs"]
mod heif;
#[path = "svg.rs"]
mod svg;

pub(crate) enum Reader {
    Svg(svg::ImgDecoder),
    Still(Option<Frame<LocalMemory>>),
}

impl Reader {
    pub fn load<B: ByteData, R: Read + Send + 'static>(
        mut stream: R,
        mime: String,
        details: InitializationDetails,
    ) -> Result<(Self, ImageDetails<B>), ProcessError> {
        if matches!(mime.as_str(), "image/svg+xml" | "image/svg+xml-compressed") {
            let (svg, info) = svg::ImgDecoder::load(stream, mime, details)?;
            return Ok((Self::Svg(svg), info));
        }

        let mut data = Vec::new();
        stream.read_to_end(&mut data).expected_error()?;
        let (frame, info) = if mime == "image/jxl" {
            jpeg_xl(&data)?
        } else {
            heif::still(&data, &mime)?
        };
        Ok((Self::Still(Some(frame)), info))
    }

    pub fn frame<B: ByteData>(&mut self, request: FrameRequest) -> Result<Frame<B>, ProcessError> {
        match self {
            Self::Svg(svg) => svg.specific_frame(request),
            Self::Still(frame) => frame
                .take()
                .ok_or(ProcessError::NoMoreFrames)?
                .into_other()
                .expected_error(),
        }
    }
}

fn jpeg_xl<B: ByteData>(buf: &[u8]) -> Result<(Frame<LocalMemory>, ImageDetails<B>), ProcessError> {
    let loader = PixbufLoader::with_type("jxl").expected_error()?;
    let write = loader.write(buf);
    let close = loader.close();
    write.expected_error()?;
    close.expected_error()?;
    let image = loader.pixbuf().expected_error()?;
    let width = u32::try_from(image.width()).expected_error()?;
    let height = u32::try_from(image.height()).expected_error()?;
    let alpha = image.has_alpha();
    let format = if alpha {
        MemoryFormat::R8g8b8a8
    } else {
        MemoryFormat::R8g8b8
    };
    // Pixbuf may omit padding on the last line. Pack each row for Glycin.
    let stride = usize::try_from(image.rowstride()).expected_error()?;
    let row = width as usize * image.n_channels() as usize;
    let bytes = image.read_pixel_bytes();
    let mut pixels = Vec::with_capacity(bytes.len());
    for line in bytes.chunks(stride).take(height as usize) {
        pixels.extend_from_slice(line.get(..row).expected_error()?);
    }
    let mut frame = Frame::new(width, height, format, LocalMemory::from(pixels))?;
    frame.details.info_alpha_channel = Some(alpha);
    let mut info = ImageDetails::new(width, height);
    info.info_format_name = Some("JPEG XL".into());
    Ok((frame, info))
}
