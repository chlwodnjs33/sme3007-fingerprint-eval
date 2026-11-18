// Fingerprint image loading (8-bit grayscale) and sensor profiles (iType -> image size).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eval/util.h"

namespace fpe {

struct GrayImage {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;  // row-major, top-left first, 1 byte per pixel
};

// Sensor / database profiles. The KISA API passes no image size: the DLL derives it from iType.
struct SensorProfile {
    int iType;
    int width, height;
    const char* name;
    const char* description;
};
const std::vector<SensorProfile>& sensorProfiles();
const SensorProfile* findSensor(int iType);

// Loads TIFF (uncompressed 8-bit gray), BMP (8/24/32-bit), PGM (P5) or RAW.
// RAW files carry no header: rawWidth/rawHeight must be given (taken from the sensor profile).
bool loadImage(const fs::path& path, GrayImage& out, std::string* error, int rawWidth = 0, int rawHeight = 0);

// Supported image file extensions (lowercase, with dot).
bool isImageExtension(const std::string& extLower);

}  // namespace fpe
