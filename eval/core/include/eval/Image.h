// 지문 영상(8비트 흑백)과 센서 정보(iType → 영상 크기).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "eval/Util.h"

namespace fpe {

// [구조체] 데이터만 담는 단순한 묶음: 가로·세로와 화소 배열(왼쪽 위부터 한 줄씩, 화소당 1바이트)
struct GrayImage {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;
};

// KISA API는 영상 크기를 넘기지 않는다. DLL은 iType 번호만 보고 크기를 알아야 하므로 표로 정해 둔다.
struct SensorProfile {
    int iType;
    int width, height;
    const char* name;
    const char* description;

    // [static 멤버 함수] 센서 표 전체와 검색 기능 (객체 없이 SensorProfile::find(2) 처럼 쓴다)
    static const std::vector<SensorProfile>& all();
    static const SensorProfile* find(int iType);             // 없으면 nullptr
    static const SensorProfile* findBySize(int w, int h);    // 영상 크기로 센서 추정
};

// 확장자에 맞는 ImageReader로 영상을 읽는다. (TIFF, BMP, PGM, RAW)
// RAW 파일에는 머리말이 없으므로 rawWidth/rawHeight(센서 크기)를 알려 주어야 한다.
// 실패하면 ImageError.
GrayImage loadImage(const fs::path& path, int rawWidth = 0, int rawHeight = 0);

bool isImageExtension(const std::string& extensionLower);  // ".tif" 처럼 점 포함, 소문자

}  // namespace fpe
