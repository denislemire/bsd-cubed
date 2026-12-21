// SPDX-License-Identifier: BSD-2-Clause
use glycin_utils::safe_math::*;
use glycin_utils::*;
use gufo_common::cicp::Cicp;
use libheif_rs::{
    ColorProfile, ColorProfileNCLX, ColorProfileRaw, ColorSpace, HeifContext, ImageHandle, LibHeif,
    RgbChroma,
};

// Decode the primary still image. libheif already applies the container orientation.
pub fn still<B: ByteData>(
    data: &[u8],
    mime: &str,
) -> Result<(Frame<LocalMemory>, ImageDetails<B>), ProcessError> {
    let context = HeifContext::read_from_bytes(data).expected_error()?;
    let handle = context.primary_image_handle().expected_error()?;
    let mut info = ImageDetails::new(handle.width(), handle.height());
    info.metadata_exif = exif(&handle)
        .map(B::try_from_vec)
        .transpose()
        .expected_error()?;
    info.transformation_ignore_exif = true;
    info.info_format_name = Some(if mime == "image/avif" { "AVIF" } else { "HEIF" }.into());
    Ok((decode(context, mime)?, info))
}
