#include "eval/RawReader.h"

#include "eval/Errors.h"

namespace fpe {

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
