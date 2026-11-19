#include "eval/Image.h"

#include "eval/Errors.h"
#include "eval/ImageReader.h"

namespace fpe {

const std::vector<SensorProfile>& SensorProfile::all() {
    static const std::vector<SensorProfile> profiles = {
        {1, 448, 478, "FVC2000_DB3", "FVC2000 DB3 (capacitive, 500 dpi)"},
        {2, 300, 300, "FVC2002_DB3", "FVC2002 DB3 (capacitive, 500 dpi)"},
        {3, 640, 480, "FVC2004_DB1", "FVC2004 DB1 (optical, 500 dpi)"},
        {5, 280, 320, "DIG00", "K-NBTC IZZIX FD-100"},
        {7, 292, 525, "PER00", "K-NBTC UareU (Digital Persona)"},
        {8, 248, 292, "NIT00", "K-NBTC EyeD Hamster (NITGEN)"},
        {9, 288, 320, "HUN00", "K-NBTC Magic Secure2500"},
    };
    return profiles;
}

const SensorProfile* SensorProfile::find(int iType) {
    for (const SensorProfile& p : all())
        if (p.iType == iType) return &p;
    return nullptr;
}

const SensorProfile* SensorProfile::findBySize(int w, int h) {
    for (const SensorProfile& p : all())
        if (p.width == w && p.height == h) return &p;
    return nullptr;
}

bool isImageExtension(const std::string& e) {
    return e == ".tif" || e == ".tiff" || e == ".bmp" || e == ".pgm" || e == ".raw";
}

GrayImage loadImage(const fs::path& path, int rawWidth, int rawHeight) {
    std::vector<uint8_t> bytes;
    try {
        bytes = readFile(path);
    } catch (const FileError&) {
        throw ImageError("cannot read file");  // 파일 오류를 영상 오류로 바꾸어 다시 던진다
    }
    const std::string extension = toLower(toUtf8(path.extension()));
    std::unique_ptr<ImageReader> reader = ImageReader::create(extension, rawWidth, rawHeight);
    if (!reader) throw ImageError("unsupported image format: " + extension);
    return reader->read(bytes);  // [동적 바인딩] 실제 객체(TiffReader, BmpReader ...)의 read()가 호출된다
}

}  // namespace fpe
