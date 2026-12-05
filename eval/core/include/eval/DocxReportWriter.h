// MS-Word 리포트 작성기: report.docx (OOXML을 직접 만들어 ZIP으로 묶는다. 그래프는 EMF 벡터 그림).
#pragma once
#include "eval/ReportWriter.h"

namespace fpe {

class DocxReportWriter final : public ReportWriter {
public:
    using ReportWriter::ReportWriter;
    const char* fileName() const override { return "report.docx"; }
    void write(const ReportDocument& doc, const fs::path& file) const override;
};

}  // namespace fpe
