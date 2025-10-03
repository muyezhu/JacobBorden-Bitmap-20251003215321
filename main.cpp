#include "include/bitmap.hpp"
#include <iostream>
#include <fstream>
#include <vector>
#include <string>

// Helper function to read a whole file into a vector of bytes.
std::vector<uint8_t> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file) {
        return {};
    }
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(size);
    if (file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        return buffer;
    }
    return {};
}

// Helper function to save a BmpTool::Bitmap to a file.
bool saveBitmapToFile(const BmpTool::Bitmap& bmp, const std::string& filename) {
    // Calculate the required buffer size for the BMP file.
    // The BmpTool always saves as 32-bit BGRA.
    size_t fileSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + bmp.w * bmp.h * 4;
    std::vector<uint8_t> buffer(fileSize);

    // Use BmpTool::save to write to the buffer.
    auto saveResult = BmpTool::save(bmp, buffer);
    if (!saveResult) {
        std::cerr << "Error: BmpTool::save failed with code: " << static_cast<int>(saveResult.error()) << std::endl;
        return false;
    }

    // Write the buffer to a file.
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        std::cerr << "Error: Could not open '" << filename << "' for writing." << std::endl;
        return false;
    }
    file.write(reinterpret_cast<const char*>(buffer.data()), buffer.size());
    return true;
}


int main() {
    const std::string inputFilename = "test.bmp";

    std::cout << "Bitmap Processing Demo (BmpTool API)" << std::endl;
    std::cout << "------------------------------------" << std::endl;
    std::cout << "Attempting to load image: " << inputFilename << std::endl;

    // 1. Load the BMP file from disk into a buffer
    auto fileData = readFile(inputFilename);
    if (fileData.empty()) {
        std::cerr << "********************************************************************************" << std::endl;
        std::cerr << "Error: Could not read '" << inputFilename << "'." << std::endl;
        std::cerr << "Please ensure this file exists in the same directory as the executable." << std::endl;
        std::cerr << "You can copy any BMP image and rename it to 'test.bmp'." << std::endl;
        std::cerr << "********************************************************************************" << std::endl;
        return 1;
    }

    // 2. Use BmpTool::load to parse the buffer
    auto loadResult = BmpTool::load(fileData);
    if (!loadResult) {
        std::cerr << "Error: Failed to load bitmap data. Code: " << static_cast<int>(loadResult.error()) << std::endl;
        return 1;
    }
    BmpTool::Bitmap originalBitmap = loadResult.value();
    std::cout << "'" << inputFilename << "' loaded successfully." << std::endl << std::endl;


    // --- Example 1: Invert Colors ---
    std::cout << "Processing: Invert Colors..." << std::endl;
    BmpTool::Bitmap invertedBitmap = originalBitmap.invertColors();
    if (saveBitmapToFile(invertedBitmap, "output_inverted.bmp")) {
        std::cout << "Saved: output_inverted.bmp" << std::endl;
    } else {
        std::cerr << "Error: Failed to save output_inverted.bmp." << std::endl;
    }
    std::cout << std::endl;


    // --- Example 2: Apply Sepia Tone ---
    std::cout << "Processing: Apply Sepia Tone..." << std::endl;
    BmpTool::Bitmap sepiaBitmap = originalBitmap.applySepiaTone();
    if (saveBitmapToFile(sepiaBitmap, "output_sepia.bmp")) {
        std::cout << "Saved: output_sepia.bmp" << std::endl;
    } else {
        std::cerr << "Error: Failed to save output_sepia.bmp." << std::endl;
    }
    std::cout << std::endl;


    // --- Example 3: Apply Box Blur and then change contrast ---
    std::cout << "Processing: Box Blur (Radius 2) then Contrast (Factor 1.5)..." << std::endl;
    BmpTool::Bitmap processedBitmap = originalBitmap.applyBoxBlur(2);
    std::cout << "Step 1: Box blur applied." << std::endl;
    
    processedBitmap = processedBitmap.changeContrast(1.5f);
    std::cout << "Step 2: Contrast increased." << std::endl;

    if (saveBitmapToFile(processedBitmap, "output_blurred_contrasted.bmp")) {
        std::cout << "Saved: output_blurred_contrasted.bmp" << std::endl;
    } else {
        std::cerr << "Error: Failed to save output_blurred_contrasted.bmp." << std::endl;
    }
    std::cout << std::endl;
    

    // --- Example 4: Demonstrate Shrink Image & Grayscale ---
    std::cout << "Processing: Shrink Image (Factor 2) then Grayscale..." << std::endl;
    BmpTool::Bitmap shrunkBitmap = originalBitmap.shrink(2);
    std::cout << "Step 1: Image shrunk." << std::endl;

    shrunkBitmap = shrunkBitmap.greyscale();
    std::cout << "Step 2: Greyscale applied." << std::endl;

    if (saveBitmapToFile(shrunkBitmap, "output_shrunk_greyscale.bmp")) {
        std::cout << "Saved: output_shrunk_greyscale.bmp" << std::endl;
    } else {
        std::cerr << "Error: Failed to save output_shrunk_greyscale.bmp." << std::endl;
    }
    std::cout << std::endl;

    std::cout << "Main example processing complete. Check for output_*.bmp files." << std::endl;
    return 0;
}