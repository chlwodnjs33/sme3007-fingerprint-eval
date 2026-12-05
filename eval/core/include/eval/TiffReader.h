// 비압축 8비트 흑백 TIFF 읽기 (FVC DB의 영상 형식).
#pragma once
#include "eval/ImageReader.h"

namespace fpe {

class TiffReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;
};

}  // namespace fpe
