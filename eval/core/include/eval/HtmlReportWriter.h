// HTML 리포트 작성기: report.html 한 파일 (그래프는 SVG로 문서 안에 포함, 인쇄용 CSS 포함).
#pragma once
#include "eval/ReportWriter.h"

namespace fpe {

class HtmlReportWriter final : public ReportWriter {
public:
    using ReportWriter::ReportWriter;
    const char* fileName() const override { return "report.html"; }
    void write(const ReportDocument& doc, const fs::path& file) const override;
};

}  // namespace fpe
