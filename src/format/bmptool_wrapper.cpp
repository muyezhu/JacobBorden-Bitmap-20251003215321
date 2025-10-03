// BmpTool wrapper implementation - provides a clean API on top of existing bitmap functionality
#include "../../include/bitmap.hpp"
#include "../bitmap/bitmap.h"
#include "../bitmapfile/bitmap_file.h"
#include "../matrix/matrix.h"
#include "../simd_utils.hpp"
#include "format_internal_helpers.hpp"
#include <cstring>
#include <algorithm>

namespace BmpTool {

// Helper function to convert an array of ::Pixel (BGRA order) to an array of uint8_t (RGBA order)
void internal_swizzle_bgra_to_rgba_simd(const ::Pixel* src_bgra_pixels, uint8_t* dest_rgba_data, size_t num_pixels) {
    size_t current_pixel_idx = 0;
    size_t num_pixels_to_process = num_pixels;

#if defined(__AVX2__)
    const size_t pixels_per_step = 8; // 8 pixels = 32 bytes
    __m256i shuffle_mask_bgra_to_rgba = _mm256_setr_epi8(
        2, 1, 0, 3,  6, 5, 4, 7,  10, 9, 8, 11,  14,13,12,15, // First 4 pixels (16 bytes)
        18,17,16,19, 22,21,20,23, 26,25,24,27, 30,29,28,31  // Next 4 pixels (16 bytes)
    );
    while (num_pixels_to_process >= pixels_per_step) {
        __m256i bgra_pixels_loaded = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src_bgra_pixels + current_pixel_idx));
        __m256i rgba_pixels = _mm256_shuffle_epi8(bgra_pixels_loaded, shuffle_mask_bgra_to_rgba);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dest_rgba_data + current_pixel_idx * 4), rgba_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#elif defined(__SSSE3__) // _mm_shuffle_epi8 requires SSSE3
    const size_t pixels_per_step = 4; // 4 pixels = 16 bytes
    __m128i shuffle_mask_bgra_to_rgba = _mm_setr_epi8(
        2, 1, 0, 3,  6, 5, 4, 7,  10, 9, 8, 11,  14,13,12,15
    );
    while (num_pixels_to_process >= pixels_per_step) {
        __m128i bgra_pixels_loaded = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src_bgra_pixels + current_pixel_idx));
        __m128i rgba_pixels = _mm_shuffle_epi8(bgra_pixels_loaded, shuffle_mask_bgra_to_rgba);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dest_rgba_data + current_pixel_idx * 4), rgba_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#elif defined(__ARM_NEON) || defined(__ARM_NEON__)
    const size_t pixels_per_step = 4; // 4 pixels = 16 bytes using uint8x16_t
    const uint8_t shuffle_coeffs_array[] = {2,1,0,3, 6,5,4,7, 10,9,8,11, 14,13,12,15};
    uint8x16_t neon_shuffle_mask = vld1q_u8(shuffle_coeffs_array);

    while (num_pixels_to_process >= pixels_per_step) {
        uint8x16_t bgra_pixels_loaded = vld1q_u8(reinterpret_cast<const uint8_t*>(src_bgra_pixels + current_pixel_idx));
        uint8x16_t rgba_pixels = vqtbl1q_u8(bgra_pixels_loaded, neon_shuffle_mask);
        vst1q_u8(dest_rgba_data + current_pixel_idx * 4, rgba_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#endif
    // Scalar fallback for remaining pixels in the row
    for (size_t i = 0; i < num_pixels_to_process; ++i) {
        const ::Pixel& src_pixel = *(src_bgra_pixels + current_pixel_idx + i);
        uint8_t* dest_pixel_ptr = dest_rgba_data + (current_pixel_idx + i) * 4;
        dest_pixel_ptr[0] = src_pixel.red;   // R
        dest_pixel_ptr[1] = src_pixel.green; // G
        dest_pixel_ptr[2] = src_pixel.blue;  // B
        dest_pixel_ptr[3] = src_pixel.alpha; // A
    }
}

// Helper function to convert an array of uint8_t (RGBA order) to an array of ::Pixel (BGRA order)
void internal_swizzle_rgba_to_bgra_simd(const uint8_t* src_rgba_data, ::Pixel* dest_bgra_pixels, size_t num_pixels) {
    size_t current_pixel_idx = 0;
    size_t num_pixels_to_process = num_pixels;

#if defined(__AVX2__)
    const size_t pixels_per_step = 8; // 8 pixels = 32 bytes
    __m256i shuffle_mask_rgba_to_bgra = _mm256_setr_epi8(
        2, 1, 0, 3,  6, 5, 4, 7,  10, 9, 8, 11,  14,13,12,15,
        18,17,16,19, 22,21,20,23, 26,25,24,27, 30,29,28,31
    );
    while (num_pixels_to_process >= pixels_per_step) {
        __m256i rgba_pixels_loaded = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src_rgba_data + current_pixel_idx * 4));
        __m256i bgra_pixels = _mm256_shuffle_epi8(rgba_pixels_loaded, shuffle_mask_rgba_to_bgra);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dest_bgra_pixels + current_pixel_idx), bgra_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#elif defined(__SSSE3__) // _mm_shuffle_epi8 requires SSSE3
    const size_t pixels_per_step = 4; // 4 pixels = 16 bytes
    __m128i shuffle_mask_rgba_to_bgra = _mm_setr_epi8(
        2, 1, 0, 3,  6, 5, 4, 7,  10, 9, 8, 11,  14,13,12,15
    );
    while (num_pixels_to_process >= pixels_per_step) {
        __m128i rgba_pixels_loaded = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src_rgba_data + current_pixel_idx * 4));
        __m128i bgra_pixels = _mm_shuffle_epi8(rgba_pixels_loaded, shuffle_mask_rgba_to_bgra);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dest_bgra_pixels + current_pixel_idx), bgra_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#elif defined(__ARM_NEON) || defined(__ARM_NEON__)
    const size_t pixels_per_step = 4; // 4 pixels = 16 bytes
    const uint8_t shuffle_coeffs_array[] = {2,1,0,3, 6,5,4,7, 10,9,8,11, 14,13,12,15};
    uint8x16_t neon_shuffle_mask = vld1q_u8(shuffle_coeffs_array);

    while (num_pixels_to_process >= pixels_per_step) {
        uint8x16_t rgba_pixels_loaded = vld1q_u8(src_rgba_data + current_pixel_idx * 4);
        uint8x16_t bgra_pixels = vqtbl1q_u8(rgba_pixels_loaded, neon_shuffle_mask);
        vst1q_u8(reinterpret_cast<uint8_t*>(dest_bgra_pixels + current_pixel_idx), bgra_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#endif
    // Scalar fallback for remaining pixels in the row
    for (size_t i = 0; i < num_pixels_to_process; ++i) {
        const uint8_t* src_pixel_ptr = src_rgba_data + (current_pixel_idx + i) * 4;
        ::Pixel& dest_pixel = *(dest_bgra_pixels + current_pixel_idx + i);
        
        dest_pixel.red   = src_pixel_ptr[0]; // R
        dest_pixel.green = src_pixel_ptr[1]; // G
        dest_pixel.blue  = src_pixel_ptr[2]; // B
        dest_pixel.alpha = src_pixel_ptr[3]; // A
    }
}

// Internal helper to convert Bitmap::File to BmpTool::Bitmap
static Bitmap ConvertFromBitmapFile(const ::Bitmap::File& bmpFile) {
    Bitmap result;
    result.w = static_cast<uint32_t>(std::abs(bmpFile.bitmapInfoHeader.biWidth));
    result.h = static_cast<uint32_t>(std::abs(bmpFile.bitmapInfoHeader.biHeight));
    result.bpp = bmpFile.bitmapInfoHeader.biBitCount;
    
    // Convert the data to RGBA format
    if (result.bpp == 32) {
        // For 32-bit, convert from BGRA to RGBA
        result.data.resize(bmpFile.bitmapData.size());
        for (size_t i = 0; i < bmpFile.bitmapData.size(); i += 4) {
            result.data[i] = bmpFile.bitmapData[i + 2];     // R
            result.data[i + 1] = bmpFile.bitmapData[i + 1]; // G
            result.data[i + 2] = bmpFile.bitmapData[i];     // B
            result.data[i + 3] = bmpFile.bitmapData[i + 3]; // A
        }
    } else if (result.bpp == 24) {
        // For 24-bit, convert from BGR to RGBA
        result.bpp = 32; // Convert to 32-bit RGBA
        size_t pixelCount = static_cast<size_t>(result.w) * result.h;
        result.data.resize(pixelCount * 4);
        
        // Calculate padding for source data
        uint32_t srcRowBytes = result.w * 3;
        uint32_t srcRowPadding = (4 - (srcRowBytes % 4)) % 4;
        uint32_t srcRowStride = srcRowBytes + srcRowPadding;
        
        for (uint32_t y = 0; y < result.h; ++y) {
            for (uint32_t x = 0; x < result.w; ++x) {
                size_t srcIdx = y * srcRowStride + x * 3;
                size_t dstIdx = (y * result.w + x) * 4;
                
                if (srcIdx + 2 < bmpFile.bitmapData.size()) {
                    result.data[dstIdx] = bmpFile.bitmapData[srcIdx + 2];     // R
                    result.data[dstIdx + 1] = bmpFile.bitmapData[srcIdx + 1]; // G
                    result.data[dstIdx + 2] = bmpFile.bitmapData[srcIdx];     // B
                    result.data[dstIdx + 3] = 255;                             // A
                }
            }
        }
    }
    
    return result;
}

// Internal helper to convert BmpTool::Bitmap to Bitmap::File
static ::Bitmap::File ConvertToBitmapFile(const Bitmap& bmp) {
    ::Bitmap::File result;
    
    // Set up the headers
    result.bitmapInfoHeader.biSize = sizeof(BITMAPINFOHEADER);
    result.bitmapInfoHeader.biWidth = bmp.w;
    result.bitmapInfoHeader.biHeight = bmp.h;
    result.bitmapInfoHeader.biPlanes = 1;
    result.bitmapInfoHeader.biBitCount = 32; // Always save as 32-bit
    result.bitmapInfoHeader.biCompression = 0; // BI_RGB
    result.bitmapInfoHeader.biSizeImage = bmp.w * bmp.h * 4;
    result.bitmapInfoHeader.biXPelsPerMeter = 0;
    result.bitmapInfoHeader.biYPelsPerMeter = 0;
    result.bitmapInfoHeader.biClrUsed = 0;
    result.bitmapInfoHeader.biClrImportant = 0;
    
    result.bitmapFileHeader.bfType = 0x4D42; // 'BM'
    result.bitmapFileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    result.bitmapFileHeader.bfSize = result.bitmapFileHeader.bfOffBits + result.bitmapInfoHeader.biSizeImage;
    result.bitmapFileHeader.bfReserved1 = 0;
    result.bitmapFileHeader.bfReserved2 = 0;
    
    // Convert RGBA to BGRA
    result.bitmapData.resize(bmp.data.size());
    for (size_t i = 0; i < bmp.data.size(); i += 4) {
        result.bitmapData[i] = bmp.data[i + 2];     // B
        result.bitmapData[i + 1] = bmp.data[i + 1]; // G
        result.bitmapData[i + 2] = bmp.data[i];     // R
        result.bitmapData[i + 3] = bmp.data[i + 3]; // A
    }
    
    result.SetValid();
    return result;
}

// Load implementation using existing bitmap functionality
Result<Bitmap, BitmapError> load(std::span<const uint8_t> bmp_data) {
    // Create a temporary file-like structure from the span
    if (bmp_data.size() < sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)) {
        return BitmapError::InvalidFileHeader;
    }
    
    ::Bitmap::File bmpFile;
    
    // Parse the headers
    std::memcpy(&bmpFile.bitmapFileHeader, bmp_data.data(), sizeof(BITMAPFILEHEADER));
    std::memcpy(&bmpFile.bitmapInfoHeader, bmp_data.data() + sizeof(BITMAPFILEHEADER), sizeof(BITMAPINFOHEADER));
    
    // Validate headers
    if (bmpFile.bitmapFileHeader.bfType != 0x4D42) {
        return BitmapError::NotABmp;
    }
    
    if (bmpFile.bitmapInfoHeader.biCompression != 0) {
        return BitmapError::UnsupportedBpp;
    }
    
    if (bmpFile.bitmapInfoHeader.biBitCount != 24 && bmpFile.bitmapInfoHeader.biBitCount != 32) {
        return BitmapError::UnsupportedBpp;
    }
    
    if (bmpFile.bitmapInfoHeader.biWidth <= 0 || bmpFile.bitmapInfoHeader.biHeight == 0) {
        return BitmapError::InvalidImageHeader;
    }
    
    // Calculate expected data size
    uint32_t bytesPerPixel = bmpFile.bitmapInfoHeader.biBitCount / 8;
    uint32_t rowBytesUnpadded = std::abs(bmpFile.bitmapInfoHeader.biWidth) * bytesPerPixel;
    uint32_t rowBytesPadded = (rowBytesUnpadded + 3) & ~3;
    uint32_t expectedDataSize = rowBytesPadded * std::abs(bmpFile.bitmapInfoHeader.biHeight);
    
    if (bmpFile.bitmapFileHeader.bfOffBits + expectedDataSize > bmp_data.size()) {
        return BitmapError::InvalidImageData;
    }
    
    // Copy the pixel data
    bmpFile.bitmapData.resize(expectedDataSize);
    std::memcpy(bmpFile.bitmapData.data(), 
                bmp_data.data() + bmpFile.bitmapFileHeader.bfOffBits, 
                expectedDataSize);
    bmpFile.SetValid();
    
    // Convert to BmpTool::Bitmap
    Bitmap result = ConvertFromBitmapFile(bmpFile);
    return result;
}

// Save implementation using existing bitmap functionality
Result<void, BitmapError> save(const Bitmap& bitmap, std::span<uint8_t> out_bmp_buffer) {
    if (bitmap.w == 0 || bitmap.h == 0) {
        return BitmapError::InvalidImageData;
    }
    
    if (bitmap.bpp != 32) {
        return BitmapError::UnsupportedBpp;
    }
    
    // Convert to Bitmap::File
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    
    // Calculate total size needed
    size_t totalSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + bmpFile.bitmapData.size();
    
    if (out_bmp_buffer.size() < totalSize) {
        return BitmapError::OutputBufferTooSmall;
    }
    
    // Write to buffer
    uint8_t* ptr = out_bmp_buffer.data();
    std::memcpy(ptr, &bmpFile.bitmapFileHeader, sizeof(BITMAPFILEHEADER));
    ptr += sizeof(BITMAPFILEHEADER);
    std::memcpy(ptr, &bmpFile.bitmapInfoHeader, sizeof(BITMAPINFOHEADER));
    ptr += sizeof(BITMAPINFOHEADER);
    std::memcpy(ptr, bmpFile.bitmapData.data(), bmpFile.bitmapData.size());
    
    return Success{};
}

// Image manipulation wrapper functions
namespace ImageOperations {

Bitmap invertColors(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::InvertImageColors(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap applySepiaTone(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ApplySepiaTone(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap applyBoxBlur(const Bitmap& bitmap, int blurRadius) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ApplyBoxBlur(bmpFile, blurRadius);
    return ConvertFromBitmapFile(result);
}

Bitmap greyscale(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::GreyscaleImage(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap changeBrightness(const Bitmap& bitmap, float brightness) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageBrightness(bmpFile, brightness);
    return ConvertFromBitmapFile(result);
}

Bitmap changeContrast(const Bitmap& bitmap, float contrast) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageContrast(bmpFile, contrast);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturation(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturation(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap rotateClockwise(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::RotateImageClockwise(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap rotateCounterClockwise(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::RotateImageCounterClockwise(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap mirror(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::MirrorImage(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap flip(const Bitmap& bitmap) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::FlipImage(bmpFile);
    return ConvertFromBitmapFile(result);
}

Bitmap shrink(const Bitmap& bitmap, int scaleFactor) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ShrinkImage(bmpFile, scaleFactor);
    return ConvertFromBitmapFile(result);
}

// Color channel specific saturation adjustments
Bitmap changeSaturationBlue(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationBlue(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturationGreen(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationGreen(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturationRed(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationRed(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturationMagenta(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationMagenta(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturationYellow(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationYellow(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

Bitmap changeSaturationCyan(const Bitmap& bitmap, float saturation) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageSaturationCyan(bmpFile, saturation);
    return ConvertFromBitmapFile(result);
}

// Color channel specific luminance adjustments
Bitmap changeLuminanceBlue(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceBlue(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

Bitmap changeLuminanceGreen(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceGreen(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

Bitmap changeLuminanceRed(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceRed(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

Bitmap changeLuminanceMagenta(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceMagenta(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

Bitmap changeLuminanceYellow(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceYellow(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

Bitmap changeLuminanceCyan(const Bitmap& bitmap, float luminance) {
    ::Bitmap::File bmpFile = ConvertToBitmapFile(bitmap);
    ::Bitmap::File result = ::ChangeImageLuminanceCyan(bmpFile, luminance);
    return ConvertFromBitmapFile(result);
}

} // namespace ImageOperations

} // namespace BmpTool