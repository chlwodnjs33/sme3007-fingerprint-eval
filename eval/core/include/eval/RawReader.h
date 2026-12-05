// 머리말 없는 8비트 화소 배열 읽기. 크기는 파일에 없으므로 센서 정보(iType)로 받는다.
#pragma once
#include "eval/ImageReader.h"

namespace fpe {

class RawReader final : public ImageReader {
public:
    RawReader(int width, int height) : m_width(width), m_height(height) {}
    GrayImage read(const std::vector<uint8_t>& bytes) const override;

private:
    int m_width, m_height;
};

}  // namespace fpe
