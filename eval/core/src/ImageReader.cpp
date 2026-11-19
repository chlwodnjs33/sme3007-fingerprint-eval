#include "eval/ImageReader.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "eval/Errors.h"

namespace fpe {

std::unique_ptr<ImageReader> ImageReader::create(const std::string& extension, int rawWidth, int rawHeight) {
    if (extension == ".tif" || extension == ".tiff") return std::make_unique<TiffReader>();
    if (extension == ".bmp") return std::make_unique<BmpReader>();
    if (extension == ".pgm") return std::make_unique<PgmReader>();
    if (extension == ".raw") return std::make_unique<RawReader>(rawWidth, rawHeight);
    return nullptr;
}

namespace {
// 바이트 배열에서 16/32비트 정수를 읽는다 (리틀/빅 엔디언). 범위를 벗어나면 0.
class ByteReader {
public:
    ByteReader(const std::vector<uint8_t>& bytes, bool littleEndian) : m_bytes(bytes), m_little(littleEndian) {}
    uint32_t u16(size_t o) const {
        if (o + 2 > m_bytes.size()) return 0;
        const auto& b = m_bytes;
        return m_little ? (b[o] | b[o + 1] << 8) : (b[o] << 8 | b[o + 1]);
    }
    uint32_t u32(size_t o) const {
        if (o + 4 > m_bytes.size()) return 0;
        const auto& b = m_bytes;
        return m_little ? (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | uint32_t(b[o + 3]) << 24)
                        : (uint32_t(b[o]) << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]);
    }

private:
    const std::vector<uint8_t>& m_bytes;
    bool m_little;
};

// 흑백 변환 (ITU-R BT.601 가중치)
uint8_t luminance(uint8_t r, uint8_t g, uint8_t b) { return static_cast<uint8_t>((r * 299 + g * 587 + b * 114 + 500) / 1000); }
}  // namespace

// ------------------------------------------------------------------ TIFF
GrayImage TiffReader::read(const std::vector<uint8_t>& b) const {
    if (b.size() < 8) throw ImageError("file too small");
    const ByteReader r(b, b[0] == 'I');
    if (!((b[0] == 'I' && b[1] == 'I') || (b[0] == 'M' && b[1] == 'M')) || r.u16(2) != 42) throw ImageError("not a TIFF file");

    // IFD(태그 목록)에서 필요한 태그만 읽는다
    const size_t ifd = r.u32(4);
    const uint32_t tagCount = r.u16(ifd);
    uint32_t width = 0, height = 0, bitsPerSample = 8, compression = 1, photometric = 1, samplesPerPixel = 1, rowsPerStrip = 0;
    std::vector<uint32_t> stripOffsets;
    for (uint32_t i = 0; i < tagCount; ++i) {
        const size_t entry = ifd + 2 + i * 12;
        const uint32_t tag = r.u16(entry), type = r.u16(entry + 2), count = r.u32(entry + 4);
        const size_t valueSize = type == 3 ? 2 : 4;  // SHORT 또는 LONG
        const size_t valuePos = count * valueSize <= 4 ? entry + 8 : r.u32(entry + 8);
        std::vector<uint32_t> values;
        for (uint32_t k = 0; k < count && k < 65536; ++k)
            values.push_back(valueSize == 2 ? r.u16(valuePos + k * 2) : r.u32(valuePos + k * 4));
        const uint32_t first = values.empty() ? 0 : values[0];
        switch (tag) {
            case 256: width = first; break;
            case 257: height = first; break;
            case 258: bitsPerSample = first; break;
            case 259: compression = first; break;
            case 262: photometric = first; break;
            case 273: stripOffsets = values; break;
            case 277: samplesPerPixel = first; break;
            case 278: rowsPerStrip = first; break;
        }
    }
    if (!width || !height || width > 20000 || height > 20000) throw ImageError("invalid TIFF dimensions");
    if (bitsPerSample != 8 || compression != 1 || samplesPerPixel != 1 || stripOffsets.empty())
        throw ImageError("unsupported TIFF (only uncompressed 8-bit grayscale)");
    if (!rowsPerStrip) rowsPerStrip = height;

    GrayImage image;
    image.width = static_cast<int>(width);
    image.height = static_cast<int>(height);
    image.pixels.assign(size_t(width) * height, 0);
    size_t filled = 0;
    for (size_t s = 0; s < stripOffsets.size() && filled < image.pixels.size(); ++s) {
        const size_t length = std::min<size_t>(size_t(rowsPerStrip) * width, image.pixels.size() - filled);
        if (stripOffsets[s] + length > b.size()) throw ImageError("truncated TIFF strip");
        std::copy_n(b.begin() + stripOffsets[s], length, image.pixels.begin() + filled);
        filled += length;
    }
    if (photometric == 0)  // 0 = 흰색이 0인 영상: 반전해서 저장
        for (uint8_t& p : image.pixels) p = static_cast<uint8_t>(255 - p);
    return image;
}

// ------------------------------------------------------------------ BMP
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

// ------------------------------------------------------------------ PGM
GrayImage PgmReader::read(const std::vector<uint8_t>& b) const {
    if (b.size() < 8 || b[0] != 'P' || b[1] != '5') throw ImageError("not a binary PGM (P5)");
    size_t i = 2;
    // 머리말의 숫자 하나 읽기 (공백과 # 주석은 건너뛴다)
    auto nextNumber = [&](long& value) {
        for (;;) {
            while (i < b.size() && std::isspace(b[i])) ++i;
            if (i < b.size() && b[i] == '#') {
                while (i < b.size() && b[i] != '\n') ++i;
                continue;
            }
            break;
        }
        value = 0;
        bool any = false;
        while (i < b.size() && std::isdigit(b[i])) value = value * 10 + (b[i++] - '0'), any = true;
        return any;
    };
    long width = 0, height = 0, maxValue = 0;
    if (!nextNumber(width) || !nextNumber(height) || !nextNumber(maxValue) || width <= 0 || height <= 0 || maxValue <= 0 ||
        maxValue > 255)
        throw ImageError("unsupported PGM header");
    ++i;  // 최댓값 뒤의 공백 한 글자
    if (i + size_t(width) * height > b.size()) throw ImageError("truncated PGM");
    GrayImage image;
    image.width = static_cast<int>(width);
    image.height = static_cast<int>(height);
    image.pixels.assign(b.begin() + i, b.begin() + i + size_t(width) * height);
    return image;
}

// ------------------------------------------------------------------ RAW
GrayImage RawReader::read(const std::vector<uint8_t>& b) const {
    if (m_width <= 0 || m_height <= 0) throw ImageError("RAW image needs a sensor size (select iType)");
    if (b.size() != size_t(m_width) * m_height)
        throw ImageError("RAW size " + std::to_string(b.size()) + " bytes does not match " + std::to_string(m_width) + "x" +
                         std::to_string(m_height));
    GrayImage image;
    image.width = m_width;
    image.height = m_height;
    image.pixels = b;
    return image;
}

}  // namespace fpe
