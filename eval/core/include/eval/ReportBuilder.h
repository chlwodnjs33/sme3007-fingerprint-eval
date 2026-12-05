// 평가 결과로 리포트 문서(ReportDocument)의 내용을 채운다. 형식(HTML, Word)과는 상관없는 내용만 정한다.
//   첫 쪽 요약 카드   1. 평가 개요   2. 성능 평가 결과(+ K-NBTC 기준, 시도 횟수)   3. 성능 그래프   4. 오류 및 이상 동작
//   부록. 적용 수식
//
// 평가 엔진이 남긴 영어 설명(DB 구성, 시험 규칙, 실행 호스트, 판단 근거)은 번역기(MessageTranslator)로 바꿔 넣는다.
// [추상 클래스 참조] 번역기는 기반 클래스 참조로 받으므로, 다른 언어의 번역기를 넘겨도 이 클래스는 그대로다.
#pragma once
#include "eval/Database.h"
#include "eval/KoreanMessageTranslator.h"
#include "eval/MessageTranslator.h"
#include "eval/Plan.h"
#include "eval/ReportDocument.h"
#include "eval/ReportOptions.h"
#include "eval/RunResult.h"

namespace fpe {

class ReportBuilder {
public:
    ReportBuilder(const Database& db, const Plan& plan, const RunResult& run, const Metrics& metrics,
                  const MessageTranslator& translator = KoreanMessageTranslator::instance());

    ReportDocument build(const ReportOptions& options) const;

    // 결과 표 (항목, 값, 비고): 리포트와 GUI 결과 화면이 함께 쓴다. 글자에 "_{...}" 아래첨자 표기가 있을 수 있다.
    Table resultTable(const ReportItems& items = {}) const;

private:
    void addSummary(ReportDocument& doc) const;  // 첫 쪽 핵심 지표 카드
    void addOverview(ReportDocument& doc) const;
    void addResults(ReportDocument& doc, const ReportItems& items) const;
    void addCharts(ReportDocument& doc, const ReportItems& items) const;
    void addFailures(ReportDocument& doc, size_t maxRows) const;
    void addFormulas(ReportDocument& doc) const;
    std::string translate(const std::string& text) const { return m_translator.translate(text); }

    const Database& m_db;
    const Plan& m_plan;
    const RunResult& m_run;
    const Metrics& m_metrics;
    const MessageTranslator& m_translator;
};

}  // namespace fpe
