// 8/24/32비트 비압축 BMP 읽기. 컬러는 흑백으로 바꾼다.
#pragma once
#include "eval/ImageReader.h"

namespace fpe {

class BmpReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;

private:
    static uint8_t luminance(uint8_t r, uint8_t g, uint8_t b);  // 흑백 변환 (ITU-R BT.601 가중치)
};

}  // namespace fpe
