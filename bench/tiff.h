#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct GrayImage {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;  // row-major, 8-bit, top-left first
};

// Minimal reader for uncompressed 8-bit grayscale TIFF (FVC databases).
bool readTiff(const std::string& path, GrayImage& out, std::string* err = nullptr);
