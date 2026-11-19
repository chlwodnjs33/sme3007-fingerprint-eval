// 지문 템플릿: 영상에서 뽑은 특징(특징점, 방향장, 축소 융선 영상)과 바이트 변환.
//
// KISA_Compare는 템플릿 길이를 받지 않으므로, 템플릿 바이트 맨 앞에 해석에 필요한 정보를 모두 넣는다.
//   "FPT1" | u16 버전 | u16 가로 | u16 세로 | u16 개수 | 개수 x 특징점
//   특징점 = u16 x | u16 y | u16 방향(0..65535 = 0..2pi) | u8 종류 | u8 품질
//   버전 2: + 블록 방향장   u8 블록 | u16 bw | u16 bh | bw*bh x (u8 방향 0..179도, 255 = 배경 | u8 품질)
//   버전 3: + 축소 융선 영상 u8 배율 | u16 rw | u16 rh | rw*rh x u8 (0 = 배경, 그 외 128 + 응답)
#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace fp {

enum MinutiaType : uint8_t { kEnding = 1, kBifurcation = 2 };  // 끝점, 분기점

// 특징점 하나
struct Minutia {
    float x = 0, y = 0;
    float theta = 0;      // 방향 (라디안, [0, 2pi)), 융선 몸통 쪽
    uint8_t type = 0;     // MinutiaType
    uint8_t quality = 0;  // 0..100
};

// 템플릿 바이트가 잘못되었을 때
class TemplateFormatError : public std::runtime_error {
public:
    explicit TemplateFormatError(const std::string& message) : std::runtime_error(message) {}
};

struct FingerprintTemplate {
    int width = 0, height = 0;
    std::vector<Minutia> minutiae;
    // 블록 방향장: ofDir는 도 단위 [0,180), 255 = 배경. ofQual = 융선 선명도 0..255
    int ofBlock = 0, ofW = 0, ofH = 0;
    std::vector<uint8_t> ofDir, ofQual;
    // 축소한 강화 융선 영상: 0 = 배경, 그 외 128 + 응답 (2..254)
    int rdScale = 0, rdW = 0, rdH = 0;
    std::vector<uint8_t> ridge;

    std::vector<uint8_t> toBytes() const;
    // 바이트에서 템플릿을 복원한다. maxLength를 넘어서 읽지 않는다. 형식이 틀리면 TemplateFormatError.
    static FingerprintTemplate fromBytes(const uint8_t* data, size_t maxLength);
};

}  // namespace fp
