// Standard library includes
#include <variant>
#include <limits>

// Own project includes
#include "../../include/bitmap.hpp"
#include "bitmap_conversion.hpp"
#include "bitmap_internal.hpp"

// External library includes (as per task)
#include "../bitmapfile/bitmap_file.h"

namespace {

BmpTool::BitmapError mapLoadError(::Bitmap::MemoryLoadError error)
{
    using ::Bitmap::MemoryLoadError;
    switch (error) {
        case MemoryLoadError::BufferTooSmall:
            return BmpTool::BitmapError::InvalidFileHeader;
        case MemoryLoadError::InvalidSignature:
            return BmpTool::BitmapError::NotABmp;
        case MemoryLoadError::InvalidInfoHeader:
            return BmpTool::BitmapError::InvalidImageHeader;
        case MemoryLoadError::UnsupportedFormat:
            return BmpTool::BitmapError::UnsupportedBpp;
        case MemoryLoadError::PixelDataTooSmall:
        case MemoryLoadError::PixelDataOverrun:
            return BmpTool::BitmapError::InvalidImageData;
    }
    return BmpTool::BitmapError::UnknownError;
}

BmpTool::BitmapError mapWriteError(::Bitmap::MemoryWriteError error)
{
    using ::Bitmap::MemoryWriteError;
    switch (error) {
        case MemoryWriteError::BufferTooSmall:
            return BmpTool::BitmapError::OutputBufferTooSmall;
        case MemoryWriteError::InvalidImage:
            return BmpTool::BitmapError::InvalidImageData;
    }
    return BmpTool::BitmapError::UnknownError;
}

} // namespace

namespace BmpTool {

// Namespace for internal helper functions and structures, kept for potential future use
// or if other parts of the library (not modified here) depend on them.
namespace Format {
namespace Internal {

constexpr uint16_t BMP_MAGIC_TYPE_CONST = 0x4D42; // 'BM'
constexpr uint32_t BI_RGB_CONST = 0; // No compression

bool validateHeaders(const InternalBitmapFileHeader& fileHeader, const InternalBitmapInfoHeader& infoHeader) {
    if (fileHeader.bfType != BMP_MAGIC_TYPE_CONST) {
        return false; 
    }
    if (infoHeader.biPlanes != 1) {
        return false; 
    }
    if (infoHeader.biCompression != BI_RGB_CONST) {
        return false; 
    }
    if (infoHeader.biBitCount != 24 && infoHeader.biBitCount != 32) {
        return false; 
    }
    if (infoHeader.biWidth <= 0 || infoHeader.biHeight == 0) { 
        return false; 
    }
    if (fileHeader.bfOffBits < (sizeof(InternalBitmapFileHeader) + infoHeader.biSize)) {
      // This check is simplified. A full check would also consider bfOffBits < fileHeader.bfSize
    }
    if((infoHeader.biWidth * infoHeader.biHeight) > std::numeric_limits<size_t>::max()) {
        return false; // Prevent overflow in size calculations
    }
    return true;
}

uint32_t calculateRowPadding(uint32_t width, uint16_t bpp) {
    uint32_t bytes_per_row_unpadded = (width * bpp) / 8;
    uint32_t remainder = bytes_per_row_unpadded % 4;
    if (remainder == 0) {
        return 0;
    }
    return 4 - remainder;
}

} // namespace Internal
} // namespace Format

Result<Bitmap, BitmapError> load(std::span<const uint8_t> bmp_data) {
    auto load_variant = ::Bitmap::LoadFromSpan(bmp_data);
    if (std::holds_alternative<::Bitmap::MemoryLoadError>(load_variant)) {
        return mapLoadError(std::get<::Bitmap::MemoryLoadError>(load_variant));
    }

    const ::Bitmap::File& bitmap_file = std::get<::Bitmap::File>(load_variant);
    auto converted = Detail::fromBitmapFile(bitmap_file);
    if (converted.isError()) {
        return converted.error();
    }
    return converted.value();
}

Result<void, BitmapError> save(const Bitmap& bitmap_in, std::span<uint8_t> out_bmp_buffer) {
    auto file_result = Detail::toBitmapFile(bitmap_in);
    if (file_result.isError()) {
        return file_result.error();
    }

    ::Bitmap::File bitmap_file = file_result.value();
    auto write_result = ::Bitmap::WriteToSpan(bitmap_file, out_bmp_buffer);
    if (std::holds_alternative<::Bitmap::MemoryWriteError>(write_result)) {
        return mapWriteError(std::get<::Bitmap::MemoryWriteError>(write_result));
    }

    return BmpTool::Success{};
}

} // namespace BmpTool
