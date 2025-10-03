#include "bitmap_file.h"
#include <fstream>
#include <vector>
#include <cmath>   // For std::abs
#include <iostream> // For debugging, remove later
#include <span>
#include <variant>
#include <limits>
#include <cstring>
#include <algorithm>
#include <optional>

Bitmap::File::File() : isValid(false)
{
}

Bitmap::File::File(std::string filename) : isValid(false)
{
    Open(filename);
}

Bitmap::File::~File()
{
}

bool Bitmap::File::Save()
{
    if (!isValid) {
        return false;
    }
    if (bitmapFilename.empty()) {
        return false; 
    }
    // Basic validation for image properties that affect saving
    if (bitmapInfoHeader.biWidth <= 0 || bitmapInfoHeader.biHeight == 0 || 
        (bitmapInfoHeader.biBitCount != 24 && bitmapInfoHeader.biBitCount != 32)) {
        // std::cerr << "Save error: Invalid image dimensions or bit count for saving." << std::endl;
        return false; 
    }


    std::ofstream file(bitmapFilename, std::ios::binary);
    if (!file) {
        return false;
    }

    uint32_t bytesPerPixel = bitmapInfoHeader.biBitCount / 8;
    // This check is technically redundant due to the one at the start of the function, but kept for safety.
    if (bytesPerPixel == 0) { 
        return false;
    }

    uint32_t rowBytesUnpadded = bitmapInfoHeader.biWidth * bytesPerPixel;
    uint32_t rowBytesPadded = (rowBytesUnpadded + 3) & ~3; 
    uint32_t paddingPerRow = rowBytesPadded - rowBytesUnpadded;

    // Prepare headers for writing
    BITMAPFILEHEADER writeFileHeader = bitmapFileHeader;
    BITMAPINFOHEADER writeInfoHeader = bitmapInfoHeader;

    writeInfoHeader.biSizeImage = rowBytesPadded * std::abs(writeInfoHeader.biHeight);
    writeFileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    writeFileHeader.bfSize = writeFileHeader.bfOffBits + writeInfoHeader.biSizeImage;
    writeFileHeader.bfType = 0x4D42; // 'BM'
    writeFileHeader.bfReserved1 = 0;
    writeFileHeader.bfReserved2 = 0;


    file.write(reinterpret_cast<const char*>(&writeFileHeader), sizeof(BITMAPFILEHEADER));
    if (!file) { return false; }

    file.write(reinterpret_cast<const char*>(&writeInfoHeader), sizeof(BITMAPINFOHEADER));
    if (!file) { return false; }

    const unsigned char* current_pixel_data = bitmapData.data();
    uint64_t required_data_size = static_cast<uint64_t>(std::abs(writeInfoHeader.biHeight)) * rowBytesUnpadded;
    
    if (static_cast<uint64_t>(bitmapData.size()) < required_data_size) {
        // std::cerr << "Save error: bitmapData size is insufficient for declared dimensions." << std::endl;
        return false;
    }
    // Ensure bitmapData has enough data for what headers claim
    if (bitmapData.size() < std::abs(writeInfoHeader.biHeight) * rowBytesUnpadded) {
        // std::cerr << "Save error: bitmapData size is insufficient for declared dimensions." << std::endl;
        return false;
    }

    unsigned char padding_bytes[3] = {0,0,0}; 

    for (int i = 0; i < std::abs(writeInfoHeader.biHeight); ++i) {
        file.write(reinterpret_cast<const char*>(current_pixel_data), rowBytesUnpadded);
        if (!file) { return false; }
        
        if (paddingPerRow > 0) {
            file.write(reinterpret_cast<const char*>(padding_bytes), paddingPerRow); 
            if (!file) { return false; }
        }
        current_pixel_data += rowBytesUnpadded;
    }

    file.close();
    return true;
}

bool Bitmap::File::SaveAs(std::string filename)
{
    Bitmap::File::bitmapFilename = filename;
    return Bitmap::File::Save(); 
}

bool Bitmap::File::Open(std::string filename)
{
    isValid = false; 
    Bitmap::File::bitmapFilename = filename;
    std::ifstream file(bitmapFilename, std::ios::binary);
    if (!file) {
        return false;
    }

    file.read(reinterpret_cast<char*>(&bitmapFileHeader), sizeof(BITMAPFILEHEADER));
    if (!file || file.gcount() != sizeof(BITMAPFILEHEADER)) {
        file.close(); return false;
    }

    if (bitmapFileHeader.bfType != 0x4D42) { 
        file.close(); return false;
    }

    file.read(reinterpret_cast<char*>(&bitmapInfoHeader), sizeof(BITMAPINFOHEADER));
    if (!file || file.gcount() != sizeof(BITMAPINFOHEADER)) {
        file.close(); return false;
    }

    if (bitmapInfoHeader.biWidth <= 0 || bitmapInfoHeader.biHeight == 0 || 
        (bitmapInfoHeader.biBitCount != 24 && bitmapInfoHeader.biBitCount != 32)) { 
        file.close(); return false;
    }
    
    uint32_t bytesPerPixel = bitmapInfoHeader.biBitCount / 8;

    uint32_t rowBytesUnpadded = bitmapInfoHeader.biWidth * bytesPerPixel;
    uint32_t rowBytesPadded = (rowBytesUnpadded + 3) & ~3;
    uint32_t paddingPerRow = rowBytesPadded - rowBytesUnpadded; 

    uint32_t expectedBiSizeImage = rowBytesPadded * std::abs(bitmapInfoHeader.biHeight);
    if (bitmapInfoHeader.biCompression == 0 ) { 
        if (bitmapInfoHeader.biSizeImage == 0) {
            bitmapInfoHeader.biSizeImage = expectedBiSizeImage;
        } else if (bitmapInfoHeader.biSizeImage != expectedBiSizeImage) {
            // Discrepancy. This could be an issue.
            // For now, we'll trust calculated actualPixelDataSize for resizing bitmapData.
        }
    }
   
    // Optional: More robust check for bfSize against expected values
    // if (bitmapFileHeader.bfSize != bitmapFileHeader.bfOffBits + bitmapInfoHeader.biSizeImage) {
    //     // Potentially problematic.
    // }

    uint32_t actualPixelDataSize = std::abs(bitmapInfoHeader.biHeight) * rowBytesUnpadded;
    bitmapData.resize(actualPixelDataSize);
    
    if (actualPixelDataSize == 0) { 
        // This handles images with 0 width or 0 height correctly.
        // An "empty" image (0 pixels) can be considered valid.
        isValid = true; 
        file.close();
        return true;
    }

    file.seekg(bitmapFileHeader.bfOffBits, std::ios::beg);
    if (!file) {
        bitmapData.clear(); file.close(); return false;
    }

    unsigned char* currentRowDest = bitmapData.data();
    unsigned char padding_buffer[3] = {0,0,0}; 

    for (int i = 0; i < std::abs(bitmapInfoHeader.biHeight); ++i) {
        file.read(reinterpret_cast<char*>(currentRowDest), rowBytesUnpadded);
        if (!file || file.gcount() != rowBytesUnpadded) {
            bitmapData.clear(); file.close(); return false;
        }
        
        if (paddingPerRow > 0) { 
             file.read(reinterpret_cast<char*>(padding_buffer), paddingPerRow);
             // EOF is only okay if it's the very last read of the file.
             // gcount() != paddingPerRow could be true if EOF was hit mid-padding.
             if (file.gcount() != paddingPerRow && !file.eof()) { 
                 bitmapData.clear(); file.close(); return false;
             }
             // If gcount is less than paddingPerRow but it is EOF, it implies a truncated file.
             // This might be an error condition depending on strictness. For now, accept if pixels are read.
             if (file.gcount() < paddingPerRow && file.eof() && i < (std::abs(bitmapInfoHeader.biHeight) -1) ){
                 // If EOF hit during padding but it's not the last row, file is truncated.
                 bitmapData.clear(); file.close(); return false;
             }
        }
        currentRowDest += rowBytesUnpadded;
    }

    file.close();
    isValid = true;
    return true;
}

void Bitmap::File::Rename(std::string filename)
{
    Bitmap::File::bitmapFilename = filename;
}

std::string Bitmap::File::Filename() // Removed const
{
    return Bitmap::File::bitmapFilename;
}

bool Bitmap::File::IsValid() // Removed const
{
    return Bitmap::File::isValid;
}

void Bitmap::File::SetValid()
{
    Bitmap::File::isValid = true;
}

namespace {
constexpr DWORD BI_RGB_LOCAL = 0;

std::optional<Bitmap::MemoryLoadError> validate_info_header(const BITMAPINFOHEADER& info_header) {
    if (info_header.biPlanes != 1) {
        return Bitmap::MemoryLoadError::InvalidInfoHeader;
    }

    if (info_header.biWidth <= 0 || info_header.biHeight == 0) {
        return Bitmap::MemoryLoadError::InvalidInfoHeader;
    }

    if (info_header.biBitCount != 24 && info_header.biBitCount != 32) {
        return Bitmap::MemoryLoadError::UnsupportedFormat;
    }

    if (info_header.biCompression != BI_RGB_LOCAL) {
        return Bitmap::MemoryLoadError::UnsupportedFormat;
    }

    if (static_cast<uint64_t>(std::abs(static_cast<long long>(info_header.biHeight))) *
            static_cast<uint64_t>(info_header.biWidth) == 0) {
        return Bitmap::MemoryLoadError::InvalidInfoHeader;
    }

    return std::nullopt;
}

uint32_t calculate_row_padding(uint64_t row_bytes_unpadded) {
    return static_cast<uint32_t>((4 - (row_bytes_unpadded % 4)) % 4);
}
} // namespace

std::variant<Bitmap::File, Bitmap::MemoryLoadError> Bitmap::LoadFromSpan(std::span<const uint8_t> data)
{
    if (data.size() < sizeof(BITMAPFILEHEADER)) {
        return Bitmap::MemoryLoadError::BufferTooSmall;
    }

    BITMAPFILEHEADER file_header;
    std::memcpy(&file_header, data.data(), sizeof(BITMAPFILEHEADER));

    if (file_header.bfType != 0x4D42) {
        return Bitmap::MemoryLoadError::InvalidSignature;
    }

    if (data.size() < sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)) {
        return Bitmap::MemoryLoadError::BufferTooSmall;
    }

    BITMAPINFOHEADER info_header;
    std::memcpy(&info_header, data.data() + sizeof(BITMAPFILEHEADER), sizeof(BITMAPINFOHEADER));

    if (auto header_validation = validate_info_header(info_header)) {
        return *header_validation;
    }

    uint32_t bytes_per_pixel = static_cast<uint32_t>(info_header.biBitCount) / 8;
    uint64_t row_bytes_unpadded_u64 = static_cast<uint64_t>(info_header.biWidth) * bytes_per_pixel;
    if (row_bytes_unpadded_u64 > std::numeric_limits<uint32_t>::max()) {
        return Bitmap::MemoryLoadError::PixelDataTooSmall;
    }
    uint32_t row_bytes_unpadded = static_cast<uint32_t>(row_bytes_unpadded_u64);
    uint32_t padding_per_row = calculate_row_padding(row_bytes_unpadded);
    uint32_t row_bytes_padded = row_bytes_unpadded + padding_per_row;

    uint64_t abs_height = static_cast<uint64_t>(std::abs(static_cast<long long>(info_header.biHeight)));

    if (row_bytes_unpadded == 0 || abs_height == 0) {
        return Bitmap::MemoryLoadError::InvalidInfoHeader;
    }

    uint64_t pixel_data_with_padding = abs_height * row_bytes_padded;
    if (pixel_data_with_padding > std::numeric_limits<size_t>::max()) {
        return Bitmap::MemoryLoadError::PixelDataTooSmall;
    }

    if (file_header.bfOffBits > data.size()) {
        return Bitmap::MemoryLoadError::InvalidInfoHeader;
    }

    if (static_cast<uint64_t>(file_header.bfOffBits) + pixel_data_with_padding > data.size()) {
        return Bitmap::MemoryLoadError::PixelDataOverrun;
    }

    Bitmap::File file;
    file.bitmapFileHeader = file_header;
    file.bitmapInfoHeader = info_header;

    uint64_t pixel_data_size = abs_height * row_bytes_unpadded;
    if (pixel_data_size > std::numeric_limits<size_t>::max()) {
        return Bitmap::MemoryLoadError::PixelDataTooSmall;
    }

    file.bitmapData.resize(static_cast<size_t>(pixel_data_size));

    const uint8_t* src_row = data.data() + file_header.bfOffBits;
    uint8_t* dest_row = file.bitmapData.data();

    for (uint64_t row = 0; row < abs_height; ++row) {
        std::memcpy(dest_row, src_row, row_bytes_unpadded);
        dest_row += row_bytes_unpadded;
        src_row += row_bytes_unpadded + padding_per_row;
    }

    file.SetValid();
    return file;
}

size_t Bitmap::CalculateSerializedSize(const File& file)
{
    const BITMAPINFOHEADER& info_header = file.bitmapInfoHeader;
    uint32_t bytes_per_pixel = static_cast<uint32_t>(info_header.biBitCount) / 8;
    uint64_t row_bytes_unpadded = static_cast<uint64_t>(info_header.biWidth) * bytes_per_pixel;
    uint32_t padding_per_row = calculate_row_padding(row_bytes_unpadded);
    uint64_t row_bytes_padded = row_bytes_unpadded + padding_per_row;
    uint64_t abs_height = static_cast<uint64_t>(std::abs(static_cast<long long>(info_header.biHeight)));

    uint64_t total_size = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    total_size += abs_height * row_bytes_padded;
    return static_cast<size_t>(total_size);
}

std::variant<size_t, Bitmap::MemoryWriteError> Bitmap::WriteToSpan(const File& file, std::span<uint8_t> out_buffer)
{
    const BITMAPINFOHEADER& info_header = file.bitmapInfoHeader;

    if (info_header.biWidth <= 0 || info_header.biHeight == 0) {
        return Bitmap::MemoryWriteError::InvalidImage;
    }

    if (info_header.biBitCount != 24 && info_header.biBitCount != 32) {
        return Bitmap::MemoryWriteError::InvalidImage;
    }

    uint32_t bytes_per_pixel = static_cast<uint32_t>(info_header.biBitCount) / 8;
    uint64_t row_bytes_unpadded = static_cast<uint64_t>(info_header.biWidth) * bytes_per_pixel;
    uint32_t padding_per_row = calculate_row_padding(row_bytes_unpadded);
    uint64_t row_bytes_padded = row_bytes_unpadded + padding_per_row;
    uint64_t abs_height = static_cast<uint64_t>(std::abs(static_cast<long long>(info_header.biHeight)));

    size_t row_bytes_unpadded_sz = static_cast<size_t>(row_bytes_unpadded);
    uint64_t required_pixel_data = abs_height * row_bytes_unpadded;
    if (required_pixel_data > file.bitmapData.size()) {
        return Bitmap::MemoryWriteError::InvalidImage;
    }

    size_t total_required_size = CalculateSerializedSize(file);
    if (out_buffer.size() < total_required_size) {
        return Bitmap::MemoryWriteError::BufferTooSmall;
    }

    BITMAPFILEHEADER file_header = file.bitmapFileHeader;
    BITMAPINFOHEADER info_header_copy = info_header;

    info_header_copy.biSizeImage = static_cast<DWORD>(abs_height * row_bytes_padded);
    file_header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    file_header.bfSize = file_header.bfOffBits + info_header_copy.biSizeImage;
    file_header.bfType = 0x4D42;
    file_header.bfReserved1 = 0;
    file_header.bfReserved2 = 0;

    uint8_t* buffer_ptr = out_buffer.data();
    std::memcpy(buffer_ptr, &file_header, sizeof(BITMAPFILEHEADER));
    buffer_ptr += sizeof(BITMAPFILEHEADER);

    std::memcpy(buffer_ptr, &info_header_copy, sizeof(BITMAPINFOHEADER));
    buffer_ptr += sizeof(BITMAPINFOHEADER);

    const uint8_t* src_row = file.bitmapData.data();

    for (uint64_t row = 0; row < abs_height; ++row) {
        std::memcpy(buffer_ptr, src_row, row_bytes_unpadded_sz);
        buffer_ptr += row_bytes_unpadded_sz;
        src_row += row_bytes_unpadded_sz;

        if (padding_per_row > 0) {
            std::fill(buffer_ptr, buffer_ptr + padding_per_row, 0);
            buffer_ptr += padding_per_row;
        }
    }

    return total_required_size;
}
