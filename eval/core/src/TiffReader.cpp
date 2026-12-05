#include "eval/TiffReader.h"

#include <algorithm>

#include "eval/ByteReader.h"
#include "eval/Errors.h"

namespace fpe {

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

}  // namespace fpe
