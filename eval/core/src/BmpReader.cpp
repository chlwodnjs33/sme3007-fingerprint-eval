#include "eval/BmpReader.h"

#include <cstdlib>

#include "eval/ByteReader.h"
#include "eval/Errors.h"

namespace fpe {

uint8_t BmpReader::luminance(uint8_t r, uint8_t g, uint8_t b) { return static_cast<uint8_t>((r * 299 + g * 587 + b * 114 + 500) / 1000); }

GrayImage BmpReader::read(const std::vector<uint8_t>& b) const {
    const ByteReader r(b, true);
    if (b.size() < 54 || b[0] != 'B' || b[1] != 'M') throw ImageError("not a BMP file");
    const uint32_t dataOffset = r.u32(10), headerSize = r.u32(14);
    const int32_t width = static_cast<int32_t>(r.u32(18)), rawHeight = static_cast<int32_t>(r.u32(22));
    const uint32_t bitsPerPixel = r.u16(28), compression = r.u32(30);
    if (width <= 0 || rawHeight == 0 || width > 20000 || std::abs(rawHeight) > 20000) throw ImageError("invalid BMP dimensions");
    if (compression != 0 && compression != 3) throw ImageError("compressed BMP not supported");
    if (bitsPerPixel != 8 && bitsPerPixel != 24 && bitsPerPixel != 32) throw ImageError("unsupported BMP bit depth");
    const bool bottomUp = rawHeight > 0;  // BMP는 보통 아래 줄부터 저장된다
    const int height = std::abs(rawHeight);
    const size_t stride = ((size_t(width) * bitsPerPixel + 31) / 32) * 4;  // 한 줄은 4바이트 단위로 채워짐
    if (dataOffset + stride * height > b.size()) throw ImageError("truncated BMP");

    uint8_t palette[256];  // 8비트 영상의 색상표 → 흑백 값
    for (int i = 0; i < 256; ++i) palette[i] = static_cast<uint8_t>(i);
    if (bitsPerPixel == 8) {
        const size_t paletteOffset = 14 + headerSize;
        uint32_t colors = r.u32(46);
        if (colors == 0) colors = 256;
        for (uint32_t i = 0; i < colors && i < 256 && paletteOffset + 4 * i + 3 <= b.size(); ++i) {
            const uint8_t* c = &b[paletteOffset + 4 * i];  // B G R 0
            palette[i] = luminance(c[2], c[1], c[0]);
        }
    }
    GrayImage image;
    image.width = width;
    image.height = height;
    image.pixels.assign(size_t(width) * height, 0);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = &b[dataOffset + stride * (bottomUp ? height - 1 - y : y)];
        uint8_t* out = &image.pixels[size_t(y) * width];
        for (int x = 0; x < width; ++x) {
            if (bitsPerPixel == 8) {
                out[x] = palette[row[x]];
            } else {
                const uint8_t* p = row + x * (bitsPerPixel / 8);
                out[x] = luminance(p[2], p[1], p[0]);
            }
        }
    }
    return image;
}

}  // namespace fpe
