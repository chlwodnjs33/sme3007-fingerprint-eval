// 평가 결과로 리포트 문서(ReportDocument)의 내용을 채운다.
//   1. 평가 개요   2. 성능 평가 결과(+ K-NBTC 기준, 시도 횟수)   3. 성능 그래프   4. 오류 및 이상 동작   부록. 적용 수식
#pragma once
#include "eval/Database.h"
#include "eval/Plan.h"
#include "eval/ReportDocument.h"
#include "eval/ReportOptions.h"
#include "eval/RunResult.h"

namespace fpe {

class ReportBuilder {
public:
    ReportBuilder(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics);

    ReportDocument build(const ReportOptions& options) const;

    // 결과 표 (항목, 값, 비고): 리포트와 GUI 결과 화면이 함께 쓴다
    Table resultTable(const ReportItems& items = {}) const;

private:
    void addOverview(ReportDocument& doc) const;
    void addResults(ReportDocument& doc, const ReportItems& items) const;
    void addCharts(ReportDocument& doc, const ReportItems& items) const;
    void addFailures(ReportDocument& doc, size_t maxRows) const;
    void addFormulas(ReportDocument& doc) const;

    const Database& m_db;
    const Plan& m_plan;
    const RunResult& m_run;
    const Metrics& m_metrics;
};

}  // namespace fpe
