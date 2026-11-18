// Vector charts of the report (DET curve, score distribution, FMR/FNMR vs threshold).
// The drawing code is written once against Canvas; backends emit SVG, PDF and EMF (Windows metafile for Word).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "eval/metrics.h"
#include "eval/util.h"

namespace fpe {

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};

enum class HAlign { Left, Center, Right };

class Canvas {
public:
    virtual ~Canvas() = default;
    virtual double width() const = 0;
    virtual double height() const = 0;
    virtual void line(double x1, double y1, double x2, double y2, Rgb c, double w, bool dashed = false) = 0;
    virtual void polyline(const std::vector<std::pair<double, double>>& pts, Rgb c, double w) = 0;
    virtual void fillRect(double x, double y, double w, double h, Rgb fill) = 0;
    virtual void strokeRect(double x, double y, double w, double h, Rgb c, double lw) = 0;
    virtual void fillCircle(double cx, double cy, double r, Rgb fill, Rgb stroke) = 0;
    // (x, y) is the text baseline anchor; rotated text runs bottom-to-top
    virtual void text(double x, double y, const std::string& utf8, double size, Rgb c, HAlign a, bool bold = false,
                      bool rotated = false) = 0;
};

class SvgCanvas : public Canvas {
public:
    SvgCanvas(double w, double h);
    double width() const override { return w_; }
    double height() const override { return h_; }
    void line(double, double, double, double, Rgb, double, bool) override;
    void polyline(const std::vector<std::pair<double, double>>&, Rgb, double) override;
    void fillRect(double, double, double, double, Rgb) override;
    void strokeRect(double, double, double, double, Rgb, double) override;
    void fillCircle(double, double, double, Rgb, Rgb) override;
    void text(double, double, const std::string&, double, Rgb, HAlign, bool, bool) override;
    std::string str() const;  // complete <svg> document

private:
    double w_, h_;
    std::string body_;
};

class PdfCanvas : public Canvas {
public:
    PdfCanvas(double w, double h);  // points; text must be Latin-1 (chart labels are ASCII)
    double width() const override { return w_; }
    double height() const override { return h_; }
    void line(double, double, double, double, Rgb, double, bool) override;
    void polyline(const std::vector<std::pair<double, double>>&, Rgb, double) override;
    void fillRect(double, double, double, double, Rgb) override;
    void strokeRect(double, double, double, double, Rgb, double) override;
    void fillCircle(double, double, double, Rgb, Rgb) override;
    void text(double, double, const std::string&, double, Rgb, HAlign, bool, bool) override;
    std::vector<uint8_t> bytes() const;  // complete single-page PDF

private:
    double w_, h_;
    std::string ops_;
};

// Windows Enhanced Metafile (vector, embeddable in .docx). Only available on Windows.
class EmfCanvas : public Canvas {
public:
    EmfCanvas(double w, double h, const fs::path& file);
    ~EmfCanvas() override;
    bool ok() const;
    bool finish();  // closes and writes the file
    double width() const override { return w_; }
    double height() const override { return h_; }
    void line(double, double, double, double, Rgb, double, bool) override;
    void polyline(const std::vector<std::pair<double, double>>&, Rgb, double) override;
    void fillRect(double, double, double, double, Rgb) override;
    void strokeRect(double, double, double, double, Rgb, double) override;
    void fillCircle(double, double, double, Rgb, Rgb) override;
    void text(double, double, const std::string&, double, Rgb, HAlign, bool, bool) override;

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
    double w_, h_;
};

enum class ChartKind { Det, ScoreDistribution, ErrorRates, Roc };
const char* chartFileStem(ChartKind k);  // "det_curve", "score_distribution", "fmr_fnmr"

struct ChartStyle {
    std::string subtitle;  // e.g. database name, appended to the title
    int histogramBins = 100;
};

void drawChart(Canvas& c, ChartKind kind, const Metrics& m, const ChartStyle& style);

// Convenience: render one chart to SVG text / PDF bytes / EMF file.
std::string chartSvg(ChartKind kind, const Metrics& m, const ChartStyle& style, double w = 640, double h = 480);
std::vector<uint8_t> chartPdf(ChartKind kind, const Metrics& m, const ChartStyle& style, double w = 640, double h = 480);
bool chartEmf(ChartKind kind, const Metrics& m, const ChartStyle& style, const fs::path& file, double w = 640, double h = 480);

}  // namespace fpe
