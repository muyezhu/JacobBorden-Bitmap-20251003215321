#include "bitmap_conversion.hpp"

#include "format_internal_helpers.hpp"
#include "../bitmapfile/bitmap_file.h"
#include "../simd_utils.hpp"

namespace BmpTool {
namespace Detail {

Result<Bitmap, BitmapError> fromBitmapFile(const ::Bitmap::File& file)
{
    Matrix::Matrix<::Pixel> image_matrix = ::CreateMatrixFromBitmap(file);

    if (image_matrix.cols() == 0 || image_matrix.rows() == 0) {
        return BitmapError::InvalidImageData;
    }

    Bitmap result;
    result.w = image_matrix.cols();
    result.h = image_matrix.rows();
    result.bpp = 32;
    result.data.resize(static_cast<size_t>(result.w) * result.h * 4);

    for (uint32_t y = 0; y < result.h; ++y) {
        const ::Pixel* src_row = &image_matrix[y][0];
        uint8_t* dest_row = result.data.data() + static_cast<size_t>(y) * result.w * 4;
        internal_swizzle_bgra_to_rgba_simd(src_row, dest_row, result.w);
    }

    return result;
}

Result<::Bitmap::File, BitmapError> toBitmapFile(const Bitmap& bitmap)
{
    if (bitmap.w == 0 || bitmap.h == 0) {
        return BitmapError::InvalidImageData;
    }

    if (bitmap.bpp != 32) {
        return BitmapError::UnsupportedBpp;
    }

    const size_t expected_size = static_cast<size_t>(bitmap.w) * bitmap.h * 4;
    if (bitmap.data.size() < expected_size) {
        return BitmapError::InvalidImageData;
    }

    Matrix::Matrix<::Pixel> image_matrix(bitmap.h, bitmap.w);

    for (uint32_t y = 0; y < bitmap.h; ++y) {
        const uint8_t* src_row = bitmap.data.data() + static_cast<size_t>(y) * bitmap.w * 4;
        ::Pixel* dest_row = &image_matrix[y][0];
        internal_swizzle_rgba_to_bgra_simd(src_row, dest_row, bitmap.w);
    }

    ::Bitmap::File file = ::CreateBitmapFromMatrix(image_matrix);
    if (!file.IsValid()) {
        return BitmapError::UnknownError;
    }

    return file;
}

} // namespace Detail
} // namespace BmpTool

