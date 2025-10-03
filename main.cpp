#include "include/bitmap.hpp" // BmpTool API header
#include <iostream>     // For std::cout, std::cerr
#include <fstream>      // For file I/O
#include <vector>       // For std::vector

// Helper function to read a file into a vector
std::vector<uint8_t> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file) {
        return {};
    }
    
    size_t size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::vector<uint8_t> buffer(size);
    file.read(reinterpret_cast<char*>(buffer.data()), size);
    
    return buffer;
}

// Helper function to write a vector to a file
bool writeFile(const std::string& filename, const std::vector<uint8_t>& data, size_t actualSize) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), actualSize);
    return file.good();
}

// Helper function to calculate the size needed for a BMP file
size_t calculateBmpSize(uint32_t width, uint32_t height) {
    // BMP header size + pixel data (32-bit RGBA)
    return sizeof(uint16_t) * 2 + sizeof(uint32_t) * 3 + // BITMAPFILEHEADER
           sizeof(uint32_t) * 3 + sizeof(int32_t) * 2 + sizeof(uint16_t) * 2 + sizeof(uint32_t) * 4 + // BITMAPINFOHEADER
           width * height * 4; // Pixel data
}

int main() {
    const char* inputFilename = "test.bmp";

    std::cout << "BmpTool API Demo - Improved Integration" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Attempting to load image: " << inputFilename << std::endl;

    // Read the file into memory
    std::vector<uint8_t> fileData = readFile(inputFilename);
    if (fileData.empty()) {
        std::cerr << "********************************************************************************" << std::endl;
        std::cerr << "Error: Could not read '" << inputFilename << "'." << std::endl;
        std::cerr << "Please ensure this file exists in the same directory as the executable." << std::endl;
        std::cerr << "You can copy any BMP image (e.g., from Windows, or download one) and rename it to 'test.bmp'." << std::endl;
        std::cerr << "A common source of BMP files is MS Paint (save as BMP)." << std::endl;
        std::cerr << "********************************************************************************" << std::endl;
        return 1;
    }

    // Load the bitmap using BmpTool API
    auto loadResult = BmpTool::load(fileData);
    if (!loadResult.isSuccess()) {
        std::cerr << "Error: Failed to load BMP file. Error code: " << static_cast<int>(loadResult.error()) << std::endl;
        return 1;
    }

    BmpTool::Bitmap originalBitmap = loadResult.value();
    std::cout << "Image loaded successfully: " << originalBitmap.w << "x" << originalBitmap.h 
              << " (" << originalBitmap.bpp << " bpp)" << std::endl << std::endl;

    // --- Example 1: Invert Colors ---
    std::cout << "Processing: Invert Colors..." << std::endl;
    BmpTool::Bitmap invertedBitmap = BmpTool::ImageOperations::invertColors(originalBitmap);
    
    // Save inverted image
    std::vector<uint8_t> outputBuffer(calculateBmpSize(invertedBitmap.w, invertedBitmap.h));
    auto saveResult = BmpTool::save(invertedBitmap, outputBuffer);
    if (saveResult.isSuccess()) {
        // Find actual size used
        size_t actualSize = 54 + invertedBitmap.w * invertedBitmap.h * 4; // Header + pixel data
        if (writeFile("output_inverted.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_inverted.bmp" << std::endl;
        } else {
            std::cerr << "Error: Failed to write output_inverted.bmp" << std::endl;
        }
    } else {
        std::cerr << "Error: Failed to save inverted bitmap" << std::endl;
    }
    std::cout << std::endl;

    // --- Example 2: Apply Sepia Tone ---
    std::cout << "Processing: Apply Sepia Tone..." << std::endl;
    BmpTool::Bitmap sepiaBitmap = BmpTool::ImageOperations::applySepiaTone(originalBitmap);
    
    outputBuffer.resize(calculateBmpSize(sepiaBitmap.w, sepiaBitmap.h));
    saveResult = BmpTool::save(sepiaBitmap, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + sepiaBitmap.w * sepiaBitmap.h * 4;
        if (writeFile("output_sepia.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_sepia.bmp" << std::endl;
        } else {
            std::cerr << "Error: Failed to write output_sepia.bmp" << std::endl;
        }
    }
    std::cout << std::endl;

    // --- Example 3: Apply Box Blur and then change contrast ---
    std::cout << "Processing: Box Blur (Radius 2) then Contrast (Factor 1.5)..." << std::endl;
    BmpTool::Bitmap processedBitmap = BmpTool::ImageOperations::applyBoxBlur(originalBitmap, 2);
    std::cout << "Step 1: Box blur applied." << std::endl;
    
    processedBitmap = BmpTool::ImageOperations::changeContrast(processedBitmap, 1.5f);
    std::cout << "Step 2: Contrast increased." << std::endl;
    
    outputBuffer.resize(calculateBmpSize(processedBitmap.w, processedBitmap.h));
    saveResult = BmpTool::save(processedBitmap, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + processedBitmap.w * processedBitmap.h * 4;
        if (writeFile("output_blurred_contrasted.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_blurred_contrasted.bmp" << std::endl;
        }
    }
    std::cout << std::endl;

    // --- Example 4: Demonstrate Shrink Image & Grayscale ---
    std::cout << "Processing: Shrink Image (Factor 2) then Grayscale..." << std::endl;
    BmpTool::Bitmap shrunkBitmap = BmpTool::ImageOperations::shrink(originalBitmap, 2);
    std::cout << "Step 1: Image shrunk to " << shrunkBitmap.w << "x" << shrunkBitmap.h << std::endl;
    
    shrunkBitmap = BmpTool::ImageOperations::greyscale(shrunkBitmap);
    std::cout << "Step 2: Greyscale applied." << std::endl;
    
    outputBuffer.resize(calculateBmpSize(shrunkBitmap.w, shrunkBitmap.h));
    saveResult = BmpTool::save(shrunkBitmap, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + shrunkBitmap.w * shrunkBitmap.h * 4;
        if (writeFile("output_shrunk_greyscale.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_shrunk_greyscale.bmp" << std::endl;
        }
    }
    std::cout << std::endl;

    // --- Example 5: Demonstrate color channel specific operations ---
    std::cout << "Processing: Color Channel Adjustments..." << std::endl;
    
    // Increase red saturation
    BmpTool::Bitmap redSaturated = BmpTool::ImageOperations::changeSaturationRed(originalBitmap, 2.0f);
    outputBuffer.resize(calculateBmpSize(redSaturated.w, redSaturated.h));
    saveResult = BmpTool::save(redSaturated, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + redSaturated.w * redSaturated.h * 4;
        if (writeFile("output_red_saturated.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_red_saturated.bmp (Red saturation x2)" << std::endl;
        }
    }
    
    // Adjust cyan luminance
    BmpTool::Bitmap cyanLuminance = BmpTool::ImageOperations::changeLuminanceCyan(originalBitmap, 1.5f);
    outputBuffer.resize(calculateBmpSize(cyanLuminance.w, cyanLuminance.h));
    saveResult = BmpTool::save(cyanLuminance, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + cyanLuminance.w * cyanLuminance.h * 4;
        if (writeFile("output_cyan_luminance.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_cyan_luminance.bmp (Cyan luminance x1.5)" << std::endl;
        }
    }
    std::cout << std::endl;

    // --- Example 6: Chain multiple operations ---
    std::cout << "Processing: Complex transformation chain..." << std::endl;
    BmpTool::Bitmap complexBitmap = originalBitmap;
    
    // Apply multiple transformations
    complexBitmap = BmpTool::ImageOperations::changeBrightness(complexBitmap, 1.2f);
    std::cout << "  - Brightness adjusted (+20%)" << std::endl;
    
    complexBitmap = BmpTool::ImageOperations::changeSaturation(complexBitmap, 1.3f);
    std::cout << "  - Saturation increased (+30%)" << std::endl;
    
    complexBitmap = BmpTool::ImageOperations::rotateClockwise(complexBitmap);
    std::cout << "  - Rotated clockwise" << std::endl;
    
    complexBitmap = BmpTool::ImageOperations::mirror(complexBitmap);
    std::cout << "  - Mirrored horizontally" << std::endl;
    
    outputBuffer.resize(calculateBmpSize(complexBitmap.w, complexBitmap.h));
    saveResult = BmpTool::save(complexBitmap, outputBuffer);
    if (saveResult.isSuccess()) {
        size_t actualSize = 54 + complexBitmap.w * complexBitmap.h * 4;
        if (writeFile("output_complex_transform.bmp", outputBuffer, actualSize)) {
            std::cout << "Saved: output_complex_transform.bmp" << std::endl;
        }
    }
    std::cout << std::endl;

    std::cout << "========================================" << std::endl;
    std::cout << "BmpTool API demonstration complete!" << std::endl;
    std::cout << "Check for output_*.bmp files in the current directory." << std::endl;
    std::cout << std::endl;
    std::cout << "The BmpTool API provides a clean, single-header interface" << std::endl;
    std::cout << "built on top of the existing bitmap processing functionality." << std::endl;
    std::cout << "All image operations are now accessible through the" << std::endl;
    std::cout << "BmpTool::ImageOperations namespace." << std::endl;
    
    return 0;
}