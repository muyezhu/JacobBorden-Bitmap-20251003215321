#pragma once // Use pragma once for include guard

#include <cstdint> // For uint32_t, uint8_t
#include <vector>   // For std::vector
#include <variant>  // For std::variant in Result, std::monostate
#include <string>   // For error messages if needed (though enum is primary)
#include <span>     // For std::span (will be used by load/save)
#include <stdexcept> // For std::runtime_error, std::bad_variant_access

#include "bitmap/bitmap.h"

namespace BmpTool {

/**
 * @brief Represents errors that can occur during Bitmap operations.
 */
enum class BitmapError {
    Ok,
    InvalidFileHeader,
    InvalidImageHeader,
    UnsupportedBpp,
    InvalidImageData,
    OutputBufferTooSmall,
    IoError,
    NotABmp,
    UnknownError
};

struct Success {};

template <typename T, typename E>
class Result {
public:
    Result(T value) : m_data(value) {}
    Result(E error) : m_data(error) {}
    bool isSuccess() const { return std::holds_alternative<T>(m_data); }
    bool isError() const { return std::holds_alternative<E>(m_data); }
    T value() const { return std::get<T>(m_data); }
    E error() const { return std::get<E>(m_data); }
    explicit operator bool() const { return isSuccess(); }
private:
    std::variant<T, E> m_data;
};

template <typename E>
class Result<void, E> {
public:
    Result(Success = Success{}) : m_data(Success{}) {}
    Result(E error) : m_data(error) {}
    bool isSuccess() const { return std::holds_alternative<Success>(m_data); }
    bool isError() const { return std::holds_alternative<E>(m_data); }
    E error() const { return std::get<E>(m_data); }
    explicit operator bool() const { return isSuccess(); }
private:
    std::variant<Success, E> m_data;
};

struct Bitmap; // Forward declaration

// Declaration of helper functions
inline ::Bitmap::File convertToBitmapFile(const Bitmap& bmp);
inline Bitmap convertFromFile(const ::Bitmap::File& file);


/**
 * @brief Represents a bitmap image.
 */
struct Bitmap {
    uint32_t w;
    uint32_t h;
    uint32_t bpp;
    std::vector<uint8_t> data;

    Bitmap invertColors() const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::InvertImageColors(legacy_bmp);
        return convertFromFile(result_legacy_bmp);
    }

    Bitmap applySepiaTone() const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::ApplySepiaTone(legacy_bmp);
        return convertFromFile(result_legacy_bmp);
    }

    Bitmap applyBoxBlur(int blurRadius = 1) const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::ApplyBoxBlur(legacy_bmp, blurRadius);
        return convertFromFile(result_legacy_bmp);
    }

    Bitmap changeContrast(float contrast) const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::ChangeImageContrast(legacy_bmp, contrast);
        return convertFromFile(result_legacy_bmp);
    }

    Bitmap shrink(int scaleFactor) const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::ShrinkImage(legacy_bmp, scaleFactor);
        return convertFromFile(result_legacy_bmp);
    }

    Bitmap greyscale() const {
        ::Bitmap::File legacy_bmp = convertToBitmapFile(*this);
        ::Bitmap::File result_legacy_bmp = ::GreyscaleImage(legacy_bmp);
        return convertFromFile(result_legacy_bmp);
    }
};

// Implementation of helper functions
inline ::Bitmap::File convertToBitmapFile(const Bitmap& bmp) {
    ::Bitmap::File file;
    file.SetValid();

    file.bitmapInfoHeader.biSize = sizeof(BITMAPINFOHEADER);
    file.bitmapInfoHeader.biWidth = bmp.w;
    file.bitmapInfoHeader.biHeight = bmp.h;
    file.bitmapInfoHeader.biPlanes = 1;
    file.bitmapInfoHeader.biBitCount = 32;
    file.bitmapInfoHeader.biCompression = 0;
    file.bitmapInfoHeader.biSizeImage = bmp.w * bmp.h * 4;
    file.bitmapInfoHeader.biXPelsPerMeter = 2835;
    file.bitmapInfoHeader.biYPelsPerMeter = 2835;
    file.bitmapInfoHeader.biClrUsed = 0;
    file.bitmapInfoHeader.biClrImportant = 0;

    file.bitmapFileHeader.bfType = 0x4D42;
    file.bitmapFileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    file.bitmapFileHeader.bfSize = file.bitmapFileHeader.bfOffBits + file.bitmapInfoHeader.biSizeImage;
    file.bitmapFileHeader.bfReserved1 = 0;
    file.bitmapFileHeader.bfReserved2 = 0;

    file.bitmapData.resize(bmp.data.size());
    for (size_t i = 0; i < bmp.data.size(); i += 4) {
        file.bitmapData[i]     = bmp.data[i + 2]; // Blue
        file.bitmapData[i + 1] = bmp.data[i + 1]; // Green
        file.bitmapData[i + 2] = bmp.data[i];     // Red
        file.bitmapData[i + 3] = bmp.data[i + 3]; // Alpha
    }

    return file;
}

inline Bitmap convertFromFile(const ::Bitmap::File& file) {
    Bitmap bmp;
    bmp.w = file.bitmapInfoHeader.biWidth;
    bmp.h = file.bitmapInfoHeader.biHeight;
    bmp.bpp = file.bitmapInfoHeader.biBitCount;
    
    const auto& src_data = file.bitmapData;
    bmp.data.resize(src_data.size());

    if (bmp.bpp == 32) {
        for (size_t i = 0; i < src_data.size(); i += 4) {
            bmp.data[i]     = src_data[i + 2];
            bmp.data[i + 1] = src_data[i + 1];
            bmp.data[i + 2] = src_data[i];
            bmp.data[i + 3] = src_data[i + 3];
        }
    } else if (bmp.bpp == 24) {
        bmp.data.resize(bmp.w * bmp.h * 4);
        size_t src_idx = 0;
        size_t dest_idx = 0;
        for (uint32_t y = 0; y < bmp.h; ++y) {
            for (uint32_t x = 0; x < bmp.w; ++x) {
                bmp.data[dest_idx]     = src_data[src_idx + 2];
                bmp.data[dest_idx + 1] = src_data[src_idx + 1];
                bmp.data[dest_idx + 2] = src_data[src_idx];
                bmp.data[dest_idx + 3] = 255;
                src_idx += 3;
                dest_idx += 4;
            }
        }
        bmp.bpp = 32;
    }
    return bmp;
}


Result<Bitmap, BitmapError> load(std::span<const uint8_t> bmp_data);
Result<void, BitmapError> save(const Bitmap& bitmap, std::span<uint8_t> out_bmp_buffer);

} // namespace BmpTool