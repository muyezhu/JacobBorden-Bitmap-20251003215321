#include "format_internal_helpers.hpp"

#include "../simd_utils.hpp"

namespace BmpTool {

void internal_swizzle_bgra_to_rgba_simd(const ::Pixel* src_bgra_pixels, uint8_t* dest_rgba_data, size_t num_pixels)
{
    size_t current_pixel_idx = 0;
    size_t num_pixels_to_process = num_pixels;

#if defined(__AVX2__)
    const size_t pixels_per_step = 8; // 8 pixels = 32 bytes
    __m256i shuffle_mask_bgra_to_rgba = _mm256_setr_epi8(
        2, 1, 0, 3,  6, 5, 4, 7,  10, 9, 8, 11,  14,13,12,15,
        18,17,16,19, 22,21,20,23, 26,25,24,27, 30,29,28,31
    );
    while (num_pixels_to_process >= pixels_per_step) {
        __m256i bgra_pixels_loaded = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src_bgra_pixels + current_pixel_idx));
        __m256i rgba_pixels = _mm256_shuffle_epi8(bgra_pixels_loaded, shuffle_mask_bgra_to_rgba);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dest_rgba_data + current_pixel_idx * 4), rgba_pixels);
        current_pixel_idx += pixels_per_step;
        num_pixels_to_process -= pixels_per_step;
    }
#elif defined(__SSSE3__)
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

    for (size_t i = 0; i < num_pixels_to_process; ++i) {
        const ::Pixel& src_pixel = *(src_bgra_pixels + current_pixel_idx + i);
        uint8_t* dest_pixel_ptr = dest_rgba_data + (current_pixel_idx + i) * 4;
        dest_pixel_ptr[0] = src_pixel.red;
        dest_pixel_ptr[1] = src_pixel.green;
        dest_pixel_ptr[2] = src_pixel.blue;
        dest_pixel_ptr[3] = src_pixel.alpha;
    }
}

void internal_swizzle_rgba_to_bgra_simd(const uint8_t* src_rgba_data, ::Pixel* dest_bgra_pixels, size_t num_pixels)
{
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
#elif defined(__SSSE3__)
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

    for (size_t i = 0; i < num_pixels_to_process; ++i) {
        const uint8_t* src_pixel_ptr = src_rgba_data + (current_pixel_idx + i) * 4;
        ::Pixel& dest_pixel = *(dest_bgra_pixels + current_pixel_idx + i);

        dest_pixel.red   = src_pixel_ptr[0];
        dest_pixel.green = src_pixel_ptr[1];
        dest_pixel.blue  = src_pixel_ptr[2];
        dest_pixel.alpha = src_pixel_ptr[3];
    }
}

} // namespace BmpTool

