// 이진 PGM (P5, 최댓값 255 이하) 읽기.
#pragma once
#include "eval/ImageReader.h"

namespace fpe {

class PgmReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;
};

}  // namespace fpe
