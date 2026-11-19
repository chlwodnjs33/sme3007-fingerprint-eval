// 작은 영상 처리 함수 모음: 가우시안 흐림, 상자 평균, 소벨 미분, 보간, 이진 형태학, 세선화, 거리 변환.
// 상태가 없는 수학 함수들이라 네임스페이스로 묶었다.
#pragma once
#include "Image.h"

namespace fp::imaging {  // [중첩 네임스페이스]

void gaussianBlur(FloatImage& image, float sigma);
void boxMean(const FloatImage& source, FloatImage& result, int radius);  // 경계는 영상 안쪽만 평균
void sobel(const FloatImage& source, FloatImage& gx, FloatImage& gy);
float bilinear(const FloatImage& image, float x, float y);

// 이진 영상(0/1) 처리
void dilate3(ByteImage& mask);  // 3x3 팽창
void erode3(ByteImage& mask);   // 3x3 침식
void keepLargestComponent(ByteImage& mask);
void fillHoles(ByteImage& mask);
void removeSmallComponents(ByteImage& mask, uint8_t value, int minSize);  // 8방향 연결
void zhangSuenThin(ByteImage& mask);  // 두께 1화소로 세선화
FloatImage chamferDistance(const ByteImage& mask);  // 가장 가까운 0까지의 거리 (영상 테두리 밖도 0)

}  // namespace fp::imaging
