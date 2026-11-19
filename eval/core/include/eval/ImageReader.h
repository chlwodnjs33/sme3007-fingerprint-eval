// 영상 파일 형식별 읽기 클래스.
//
// [가상 함수 / 인터페이스 클래스] 파일 형식마다 해석 방법이 다르므로 공통 인터페이스 ImageReader를 두고,
// 형식별 파생 클래스가 read()를 재정의(override)한다. 호출하는 쪽은 ImageReader* 하나로 모든 형식을 읽는다.
//
//   ImageReader (추상)
//     ├ TiffReader   비압축 8비트 흑백 TIFF (FVC DB)
//     ├ BmpReader    8/24/32비트 BMP
//     ├ PgmReader    이진 PGM (P5)
//     └ RawReader    머리말 없는 화소 배열 (크기는 센서 정보로)
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "eval/Image.h"

namespace fpe {

class ImageReader {
public:
    virtual ~ImageReader() = default;  // [가상 소멸자] 기반 클래스 포인터로 지워도 파생 객체가 올바르게 소멸
    virtual GrayImage read(const std::vector<uint8_t>& bytes) const = 0;  // [순수 가상 함수] 실패하면 ImageError

    // 확장자(소문자, 점 포함)에 맞는 객체를 만든다. 지원하지 않는 형식이면 nullptr.
    static std::unique_ptr<ImageReader> create(const std::string& extension, int rawWidth, int rawHeight);
};

class TiffReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;
};

class BmpReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;
};

class PgmReader final : public ImageReader {
public:
    GrayImage read(const std::vector<uint8_t>& bytes) const override;
};

class RawReader final : public ImageReader {
public:
    RawReader(int width, int height) : m_width(width), m_height(height) {}
    GrayImage read(const std::vector<uint8_t>& bytes) const override;

private:
    int m_width, m_height;
};

}  // namespace fpe
