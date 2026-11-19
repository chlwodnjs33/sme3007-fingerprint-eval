// 정렬된 두 템플릿의 특징점 짝짓기와 정렬 후보 찾기.
#pragma once
#include <vector>

#include "Alignment.h"
#include "fp/Params.h"
#include "fp/PreparedTemplate.h"

namespace fp {

// 짝지은 결과: 짝의 수와 각 짝의 A, B 위치
struct PairResult {
    int count = 0;
    std::vector<Point2> pointsA, pointsB;
};

// [static 멤버 함수만 있는 클래스]
class MinutiaPairing {
public:
    MinutiaPairing() = delete;

    // 강체 변환 T로 B를 A에 겹친 뒤, 가까운 순서로 1:1 짝을 짓는다.
    // 기준점(anchor)에서 멀수록 거리 허용치가 커진다 (피부 늘어남 대비).
    static PairResult rigid(const std::vector<Minutia>& A, const std::vector<Minutia>& B, const RigidTransform& T, Point2 anchor,
                            const Params& p);
    // 탄성 정렬로 A를 B에 옮긴 뒤, 일정한(좁은) 허용치로 1:1 짝을 짓는다.
    static PairResult elastic(const std::vector<Minutia>& A, const std::vector<Minutia>& B, const ElasticAlignmentMap& aToB,
                              float tolerance, float angleTolerance);

    // 일반화 Hough 변환: 종류가 맞는 모든 특징점 쌍이 (회전, 이동)에 투표하고, 표가 몰린 곳을 정렬 후보로 낸다.
    static std::vector<RigidTransform> houghCandidates(const PreparedTemplate& A, const PreparedTemplate& B, const Params& p);

private:
    struct Candidate {
        float distance;
        int i, j;
    };
    // 거리 순으로 정렬한 후보에서 아직 쓰지 않은 특징점끼리 짝을 짓는다
    static PairResult greedyPairs(std::vector<Candidate>& candidates, const std::vector<Minutia>& A,
                                  const std::vector<Minutia>& B);
};

}  // namespace fp
