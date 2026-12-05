// 시험 계획 파일(CSV) 저장/불러오기.
//
// 저장한 파일에는 실행 순서가 그대로 들어 있어, 불러오면 같은 평가를 정확히 재현한다.
// 'enroll,probe' 두 열만 있는 비교쌍 목록 파일도 불러올 수 있다 (명세: 파일에 나열된 쌍만 부분 평가).
// 이런 목록은 실행 순서를 seed로 섞어서 실행한다.
//
// [static 멤버 함수만 있는 클래스] 상태가 없으므로 객체를 만들지 않고 PlanFile::save(...) 처럼 쓴다.
#pragma once
#include "eval/Database.h"
#include "eval/Plan.h"

namespace fpe {

class PlanFile {
public:
    PlanFile() = delete;  // [delete 함수] 객체를 만들 필요가 없는 클래스

    static void save(const Plan& plan, const Database& db, const fs::path& file);  // 실패하면 FileError

    // 형식이 잘못되었거나 DB에 없는 영상이 있으면 PlanError ("파일:줄: 이유").
    // 저장한 계획은 실행 순서를 그대로 재현하고, reshuffle이면 seed로 새로 섞는다.
    // seed 줄이 없는 비교쌍 목록은 항상 seed로 섞는다 (파일 순서가 알고리즘에 드러나지 않게).
    static Plan load(const Database& db, const fs::path& file, bool reshuffle = false, uint64_t seed = PlanRules::kDefaultSeed);
};

}  // namespace fpe
