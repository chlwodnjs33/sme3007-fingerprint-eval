// 리포트 문서를 파일로 저장하는 클래스들 (명세: MS-Word 형식, HTML 형식).
//
// [인터페이스 + 다형성] 같은 ReportDocument를 형식만 바꿔 저장한다. ReportGenerator는 사용자가 고른 형식의
// 작성기 객체들을 ReportWriter 포인터 목록에 담아 차례로 write()를 부른다.
//
//   ReportWriter (추상)
//     ├ HtmlReportWriter  report.html (그래프는 SVG로 문서 안에 포함)
//     └ DocxReportWriter  report.docx (그래프는 EMF 벡터 그림으로 포함)
#pragma once
#include <string>

#include "eval/Chart.h"
#include "eval/ReportDocument.h"

namespace fpe {

class ReportWriter {
public:
    ReportWriter(const Metrics& metrics, const ChartStyle& style) : m_metrics(metrics), m_style(style) {}
    virtual ~ReportWriter() = default;

    virtual const char* fileName() const = 0;                                         // "report.html"
    virtual void write(const ReportDocument& doc, const fs::path& file) const = 0;  // 실패하면 ReportError/FileError

protected:
    // 문서 안의 그래프를 그릴 때 필요한 정보 (파생 클래스가 함께 쓴다)
    const Metrics& m_metrics;
    ChartStyle m_style;
};

class HtmlReportWriter final : public ReportWriter {
public:
    using ReportWriter::ReportWriter;
    const char* fileName() const override { return "report.html"; }
    void write(const ReportDocument& doc, const fs::path& file) const override;
};

class DocxReportWriter final : public ReportWriter {
public:
    using ReportWriter::ReportWriter;
    const char* fileName() const override { return "report.docx"; }
    void write(const ReportDocument& doc, const fs::path& file) const override;
};

}  // namespace fpe
