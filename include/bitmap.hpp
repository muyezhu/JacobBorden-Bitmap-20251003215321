#pragma once // Use pragma once for include guard

#include <cstdint> // For uint32_t, uint8_t
#include <vector>   // For std::vector
#include <variant>  // For std::variant in Result, std::monostate
#include <string>   // For error messages if needed (though enum is primary)
#include <span>     // For std::span (will be used by load/save)
#include <stdexcept> // For std::runtime_error, std::bad_variant_access

/**
 * @brief BmpTool - A comprehensive bitmap manipulation API
 * 
 * This library provides a clean, single-header interface for loading, saving,
 * and manipulating bitmap images. It is built on top of robust underlying
 * bitmap processing functionality while presenting a simple, modern C++ API.
 * 
 * Key Features:
 * - Load and save BMP files from/to memory buffers
 * - Extensive image manipulation operations
 * - SIMD-optimized operations where available
 * - Error handling via Result type
 * 
 * Usage Example:
 * @code
 * std::vector<uint8_t> fileData = readFile("image.bmp");
 * auto result = BmpTool::load(fileData);
 * if (result.isSuccess()) {
 *     BmpTool::Bitmap bitmap = result.value();
 *     // Apply operations
 *     bitmap = BmpTool::ImageOperations::applySepiaTone(bitmap);
 *     bitmap = BmpTool::ImageOperations::changeBrightness(bitmap, 1.2f);
 *     
 *     // Save to buffer
 *     std::vector<uint8_t> output(bitmap.w * bitmap.h * 4 + 1024); // Overallocate
 *     auto saveResult = BmpTool::save(bitmap, output);
 * }
 * @endcode
 */

namespace BmpTool {

/**
 * @brief Represents errors that can occur during Bitmap operations.
 */
enum class BitmapError {
    Ok,                   ///< Operation completed successfully. (Note: Used by save for Result<void,E>)
    InvalidFileHeader,    ///< The BITMAPFILEHEADER is invalid or corrupted.
    InvalidImageHeader,   ///< The BITMAPINFOHEADER is invalid or corrupted.
    UnsupportedBpp,       ///< The bits-per-pixel value is not supported (e.g., not 24 or 32).
    InvalidImageData,     ///< The pixel data is corrupt or inconsistent with header information.
    OutputBufferTooSmall, ///< The provided output buffer (e.g., for saving) is too small.
    IoError,              ///< A generic error occurred during an I/O operation (e.g., reading/writing data).
    NotABmp,              ///< The file is not a BMP file (e.g., magic identifier is incorrect).
    UnknownError          ///< An unspecified error occurred.
};

/**
 * @brief A placeholder type to represent a successful operation 
 *        when a Result<void, E> is needed.
 */
struct Success {}; 

/**
 * @brief A template class to represent a result that can either be a value or an error.
 *
 * @tparam T The type of the value if the operation is successful.
 * @tparam E The type of the error if the operation fails.
 */
template <typename T, typename E>
class Result {
public:
    /**
     * @brief Constructs a Result with a success value.
     * @param value The value to store.
     */
    Result(T value) : m_data(value) {}

    /**
     * @brief Constructs a Result with an error.
     * @param error The error to store.
     */
    Result(E error) : m_data(error) {}

    /**
     * @brief Checks if the Result holds a success value.
     * @return True if it holds a value, false otherwise.
     */
    bool isSuccess() const {
        return std::holds_alternative<T>(m_data);
    }

    /**
     * @brief Checks if the Result holds an error.
     * @return True if it holds an error, false otherwise.
     */
    bool isError() const {
        return std::holds_alternative<E>(m_data);
    }

    /**
     * @brief Gets the success value.
     * @return The stored value.
     * @throw std::runtime_error if the Result holds an error or variant is valueless.
     */
    T value() const {
        if (!isSuccess()) { // Check if it's NOT a success
            throw std::runtime_error("Attempted to access value from an error Result or variant holds unexpected type.");
        }
        // isSuccess() being true implies std::holds_alternative<T>(m_data) is true.
        return std::get<T>(m_data);
    }

    /**
     * @brief Gets the error.
     * @return The stored error.
     * @throw std::runtime_error if the Result holds a success value or variant is valueless.
     */
    E error() const {
        if (!isError()) { // Check if it's NOT an error
            throw std::runtime_error("Attempted to access error from a success Result or variant holds unexpected type.");
        }
        // isError() being true implies std::holds_alternative<E>(m_data) is true.
        return std::get<E>(m_data);
    }

    // Operator bool for easy checking like if(result)
    explicit operator bool() const {
        return isSuccess();
    }

private:
    std::variant<T, E> m_data;
};


/**
 * @brief Specialization of Result for operations that return void on success.
 * @tparam E The error type.
 */
template <typename E>
class Result<void, E> {
public:
    /**
     * @brief Constructs a success Result (with no specific value).
     * @param success_tag Placeholder to indicate success.
     */
    Result(Success /*success_tag*/ = Success{}) : m_data(Success{}) {}

    /**
     * @brief Constructs an error Result.
     * @param error The error value.
     */
    Result(E error) : m_data(error) {}

    /**
     * @brief Checks if the result is a success.
     * @return True if the operation succeeded, false otherwise.
     */
    bool isSuccess() const {
        return std::holds_alternative<Success>(m_data);
    }

    /**
     * @brief Checks if the result is an error.
     * @return True if the operation failed, false otherwise.
     */
    bool isError() const {
        return std::holds_alternative<E>(m_data);
    }

    // No value() method for Result<void, E> as there's no value to return.

    /**
     * @brief Gets the error value.
     * @return The error value.
     * @throws std::runtime_error if called when not holding an error.
     */
    E error() const {
        if (!isError()) {
            throw std::runtime_error("Called error() on a success Result<void, E> or variant holds unexpected type.");
        }
        return std::get<E>(m_data);
    }
    
    // Operator bool for easy checking like if(result)
    explicit operator bool() const {
        return isSuccess();
    }

private:
    std::variant<Success, E> m_data;
};


/**
 * @brief Represents a bitmap image.
 */
struct Bitmap {
    uint32_t w;    ///< Width of the bitmap in pixels.
    uint32_t h;    ///< Height of the bitmap in pixels.
    uint32_t bpp;  ///< Bits per pixel (e.g., 24 for RGB, 32 for RGBA).
    std::vector<uint8_t> data; ///< Pixel data, typically in RGBA format.
};

/**
 * @brief Loads a bitmap from a memory span.
 *
 * Parses the BMP file data provided in the span and constructs a Bitmap object.
 *
 * @param bmp_data A span of constant uint8_t representing the raw BMP file data.
 * @return A Result object containing either a Bitmap on success or a BitmapError on failure.
 */
Result<Bitmap, BitmapError> load(std::span<const uint8_t> bmp_data);

/**
 * @brief Saves a Bitmap object to a memory span as BMP file data.
 *
 * Converts the Bitmap object into the BMP file format and writes it to the provided output buffer.
 *
 * @param bitmap The Bitmap object to save.
 * @param out_bmp_buffer A span of uint8_t where the BMP file data will be written.
 *                       The span must be large enough to hold the entire BMP file.
 * @return A Result object containing Success on success or a BitmapError on failure.
 */
Result<void, BitmapError> save(const Bitmap& bitmap, std::span<uint8_t> out_bmp_buffer);

/**
 * @namespace ImageOperations
 * @brief Provides image manipulation operations for BmpTool::Bitmap objects
 * 
 * This namespace contains all image processing functions that can be applied
 * to bitmap images. All functions take a const reference to a Bitmap and
 * return a new transformed Bitmap, following a functional programming style.
 */
namespace ImageOperations {

/**
 * @brief Inverts the colors of the image
 * @param bitmap The source bitmap
 * @return A new bitmap with inverted colors
 */
Bitmap invertColors(const Bitmap& bitmap);

/**
 * @brief Applies a sepia tone effect to the image
 * @param bitmap The source bitmap
 * @return A new bitmap with sepia tone applied
 */
Bitmap applySepiaTone(const Bitmap& bitmap);

/**
 * @brief Applies a box blur filter to the image
 * @param bitmap The source bitmap
 * @param blurRadius The radius of the blur (default: 1)
 * @return A new bitmap with blur applied
 */
Bitmap applyBoxBlur(const Bitmap& bitmap, int blurRadius = 1);

/**
 * @brief Converts the image to greyscale
 * @param bitmap The source bitmap
 * @return A new greyscale bitmap
 */
Bitmap greyscale(const Bitmap& bitmap);

/**
 * @brief Adjusts the brightness of the image
 * @param bitmap The source bitmap
 * @param brightness Brightness factor (1.0 = no change, >1.0 = brighter, <1.0 = darker)
 * @return A new bitmap with adjusted brightness
 */
Bitmap changeBrightness(const Bitmap& bitmap, float brightness);

/**
 * @brief Adjusts the contrast of the image
 * @param bitmap The source bitmap
 * @param contrast Contrast factor (1.0 = no change)
 * @return A new bitmap with adjusted contrast
 */
Bitmap changeContrast(const Bitmap& bitmap, float contrast);

/**
 * @brief Adjusts the saturation of the image
 * @param bitmap The source bitmap
 * @param saturation Saturation factor (1.0 = no change, >1.0 = more saturated, <1.0 = less saturated)
 * @return A new bitmap with adjusted saturation
 */
Bitmap changeSaturation(const Bitmap& bitmap, float saturation);

/**
 * @brief Rotates the image 90 degrees clockwise
 * @param bitmap The source bitmap
 * @return A new rotated bitmap
 */
Bitmap rotateClockwise(const Bitmap& bitmap);

/**
 * @brief Rotates the image 90 degrees counter-clockwise
 * @param bitmap The source bitmap
 * @return A new rotated bitmap
 */
Bitmap rotateCounterClockwise(const Bitmap& bitmap);

/**
 * @brief Mirrors the image horizontally
 * @param bitmap The source bitmap
 * @return A new mirrored bitmap
 */
Bitmap mirror(const Bitmap& bitmap);

/**
 * @brief Flips the image vertically
 * @param bitmap The source bitmap
 * @return A new flipped bitmap
 */
Bitmap flip(const Bitmap& bitmap);

/**
 * @brief Shrinks the image by a scale factor
 * @param bitmap The source bitmap
 * @param scaleFactor The factor by which to shrink (e.g., 2 for half size)
 * @return A new shrunken bitmap
 */
Bitmap shrink(const Bitmap& bitmap, int scaleFactor);

// Color channel specific operations

/**
 * @brief Adjusts the saturation of the blue channel
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for the blue channel
 * @return A new bitmap with adjusted blue saturation
 */
Bitmap changeSaturationBlue(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the saturation of the green channel
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for the green channel
 * @return A new bitmap with adjusted green saturation
 */
Bitmap changeSaturationGreen(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the saturation of the red channel
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for the red channel
 * @return A new bitmap with adjusted red saturation
 */
Bitmap changeSaturationRed(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the saturation of the magenta component (red and blue channels)
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for magenta
 * @return A new bitmap with adjusted magenta saturation
 */
Bitmap changeSaturationMagenta(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the saturation of the yellow component (red and green channels)
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for yellow
 * @return A new bitmap with adjusted yellow saturation
 */
Bitmap changeSaturationYellow(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the saturation of the cyan component (green and blue channels)
 * @param bitmap The source bitmap
 * @param saturation Saturation factor for cyan
 * @return A new bitmap with adjusted cyan saturation
 */
Bitmap changeSaturationCyan(const Bitmap& bitmap, float saturation);

/**
 * @brief Adjusts the luminance of the blue channel
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for the blue channel
 * @return A new bitmap with adjusted blue luminance
 */
Bitmap changeLuminanceBlue(const Bitmap& bitmap, float luminance);

/**
 * @brief Adjusts the luminance of the green channel
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for the green channel
 * @return A new bitmap with adjusted green luminance
 */
Bitmap changeLuminanceGreen(const Bitmap& bitmap, float luminance);

/**
 * @brief Adjusts the luminance of the red channel
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for the red channel
 * @return A new bitmap with adjusted red luminance
 */
Bitmap changeLuminanceRed(const Bitmap& bitmap, float luminance);

/**
 * @brief Adjusts the luminance of the magenta component
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for magenta
 * @return A new bitmap with adjusted magenta luminance
 */
Bitmap changeLuminanceMagenta(const Bitmap& bitmap, float luminance);

/**
 * @brief Adjusts the luminance of the yellow component
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for yellow
 * @return A new bitmap with adjusted yellow luminance
 */
Bitmap changeLuminanceYellow(const Bitmap& bitmap, float luminance);

/**
 * @brief Adjusts the luminance of the cyan component
 * @param bitmap The source bitmap
 * @param luminance Luminance factor for cyan
 * @return A new bitmap with adjusted cyan luminance
 */
Bitmap changeLuminanceCyan(const Bitmap& bitmap, float luminance);

} // namespace ImageOperations

} // namespace BmpTool
