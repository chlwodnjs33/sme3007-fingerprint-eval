// 리포트 만들기의 전체 흐름을 맡는다.
//   1) 그래프를 SVG / PDF / EMF 파일로 따로 저장 (명세: 벡터 형식 그림 별도 저장)
//   2) 지표·오류 곡선 데이터를 CSV로 저장
//   3) ReportBuilder로 문서 내용을 만들고, 고른 형식의 ReportWriter들로 저장 (HTML, Word)
#pragma once
#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/ReportOptions.h"
#include "eval/RunResult.h"

namespace fpe {

class ReportGenerator {
public:
    ReportGenerator(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics);

    ReportFiles generate(const ReportOptions& options) const;  // 실패하면 ReportError 또는 FileError

private:
    void saveFigures(const fs::path& dir, const ReportOptions& options, ReportFiles& files) const;
    void saveData(const fs::path& dir, ReportFiles& files) const;

    const Database& m_db;
    const Plan& m_plan;
    const RunResult& m_run;
    const Metrics& m_metrics;
};

}  // namespace fpe
