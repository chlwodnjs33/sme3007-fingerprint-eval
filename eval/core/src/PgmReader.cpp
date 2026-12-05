#include "eval/PgmReader.h"

#include <cctype>

#include "eval/Errors.h"

namespace fpe {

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

}  // namespace fpe
