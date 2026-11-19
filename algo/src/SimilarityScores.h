// 정렬된 두 템플릿의 전역 유사도 (0..1).
//   방향장 유사도 : 겹친 블록끼리 융선 방향이 얼마나 같은가
//   융선 상관     : 축소 융선 영상을 블록마다 조금씩 밀어 보며 구한 정규화 상관
// 어떤 정렬(강체/탄성)이든 AlignmentMap으로 받으므로 같은 함수를 쓴다. [동적 바인딩]
#pragma once
#include "Alignment.h"
#include "fp/Params.h"
#include "fp/PreparedTemplate.h"

namespace fp {

// overlapFraction: 겹친 블록 비율 (진단용, 필요할 때만)
double orientationSimilarity(const PreparedTemplate& A, const PreparedTemplate& B, const AlignmentMap& aToB, const Params& p,
                             double* overlapFraction = nullptr);
// shift: 블록별 이동 탐색 반지름 (축소 영상 px)
double ridgeSimilarity(const PreparedTemplate& A, const PreparedTemplate& B, const AlignmentMap& aToB, const Params& p, int shift);

}  // namespace fp
