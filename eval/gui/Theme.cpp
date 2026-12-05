#include "Theme.h"

#include <QFile>
#include <QFontDatabase>
#include <algorithm>
#include <vector>

namespace {
// 색 표: (스타일시트에서 쓰는 이름, 역할, 값). 대비는 흰 바탕 기준 WCAG AA(4.5 : 1) 이상.
struct ColorEntry {
    const char* name;
    Theme::Role role;
    const char* value;
};
const ColorEntry kColors[] = {
    {"surface", Theme::Role::Surface, "#e9ecf0"},
    {"card", Theme::Role::Card, "#ffffff"},
    {"field", Theme::Role::Field, "#f4f5f7"},
    {"line", Theme::Role::Line, "#d5dae1"},
    {"hair", Theme::Role::Hair, "#e6e9ee"},
    {"text", Theme::Role::Text, "#1b1f24"},         // 16.6 : 1
    {"muted", Theme::Role::Muted, "#5d6673"},       // 5.8 : 1
    {"faint", Theme::Role::Faint, "#8a929e"},       // 3.1 : 1 — 잠긴 단계 · 비활성 버튼에만 (WCAG 대비 기준 예외)
    {"accent", Theme::Role::Accent, "#1e3a8a"},     // 10.4 : 1
    {"accentSoft", Theme::Role::AccentSoft, "#e8edf8"},
    {"ok", Theme::Role::Ok, "#1d7a3a"},             // 5.4 : 1
    {"warning", Theme::Role::Warning, "#9a5b00"},   // 5.4 : 1
    {"error", Theme::Role::Error, "#b42318"},       // 6.6 : 1
    {"errorSoft", Theme::Role::ErrorSoft, "#fdf1f0"},
    {"genuine", Theme::Role::Genuine, "#2a7fc1"},   // 본인·타인: 그래프와 같은 파랑·주황 (적록 색각 이상에서도 구분)
    {"impostor", Theme::Role::Impostor, "#d95f02"},
};

// 크기 표: 스타일시트의 @이름 → 값
struct SizeEntry {
    const char* name;
    QString value;
};
std::vector<SizeEntry> sizeEntries() {
    auto px = [](int v) { return QString::number(v) + "px"; };
    using S = Theme::Space;
    using F = Theme::Size;
    return {
        {"space4", px(Theme::space(S::XS))},  {"space8", px(Theme::space(S::S))},    {"space12", px(Theme::space(S::M))},
        {"space16", px(Theme::space(S::L))},  {"space24", px(Theme::space(S::XL))},  {"space32", px(Theme::space(S::XXL))},
        {"fontSmall", px(Theme::px(F::Small))}, {"fontBody", px(Theme::px(F::Body))}, {"fontSection", px(Theme::px(F::Section))},
        {"fontValue", px(Theme::px(F::Value))}, {"fontTitle", px(Theme::px(F::Title))}, {"fontHero", px(Theme::px(F::Hero))},
        {"radiusPaper", px(Theme::kPaperRadius)}, {"radius", px(Theme::kRadius)},
    };
}
}  // namespace

QColor Theme::color(Role role) {
    for (const ColorEntry& e : kColors)
        if (e.role == role) return QColor(e.value);
    return QColor(Qt::black);
}

QString Theme::styleSheet() {
    QFile file(":/theme.qss");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    QString text = QString::fromUtf8(file.readAll());
    // 이름이 긴 것부터 바꾼다 (@accentSoft를 @accent보다 먼저)
    std::vector<std::pair<QString, QString>> tokens;
    for (const ColorEntry& e : kColors) tokens.emplace_back(QString("@") + e.name, QString(e.value));
    for (const SizeEntry& e : sizeEntries()) tokens.emplace_back(QString("@") + e.name, e.value);
    std::sort(tokens.begin(), tokens.end(), [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
    for (const auto& [name, value] : tokens) text.replace(name, value);
    return text;
}

QPalette Theme::palette() {
    QPalette p;
    const QColor surface = color(Role::Surface), card = color(Role::Card), text = color(Role::Text), muted = color(Role::Muted);
    const QColor line = color(Role::Line), accent = color(Role::Accent), field = color(Role::Field);
    // 모든 상태(활성 / 비활성 창)에 같은 색
    p.setColor(QPalette::Window, card);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, card);  // 입력칸, 표, 체크 상자 바탕
    p.setColor(QPalette::AlternateBase, field);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::PlaceholderText, muted);
    p.setColor(QPalette::Button, card);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, card);
    p.setColor(QPalette::Highlight, accent);  // 선택 영역, 체크 표시
    p.setColor(QPalette::HighlightedText, card);
    p.setColor(QPalette::ToolTipBase, card);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Link, accent);
    p.setColor(QPalette::Light, card);
    p.setColor(QPalette::Midlight, surface);
    p.setColor(QPalette::Mid, line);
    p.setColor(QPalette::Dark, line.darker(120));
    p.setColor(QPalette::Shadow, line.darker(160));
    // 비활성(실행 중 잠긴 입력칸 등): 옅은 회색 바탕에 읽을 수 있는 회색 글자
    p.setColor(QPalette::Disabled, QPalette::Base, field);
    p.setColor(QPalette::Disabled, QPalette::Button, field);
    for (QPalette::ColorRole role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) p.setColor(QPalette::Disabled, role, muted);
    p.setColor(QPalette::Disabled, QPalette::Highlight, muted);
    return p;
}

QFont Theme::loadFonts() {
    QString family;
    for (const char* file : {":/fonts/Pretendard-Regular.otf", ":/fonts/Pretendard-SemiBold.otf", ":/fonts/Pretendard-Bold.otf"}) {
        const int id = QFontDatabase::addApplicationFont(file);
        if (id >= 0 && family.isEmpty()) family = QFontDatabase::applicationFontFamilies(id).value(0);
    }
    QFont font(family.isEmpty() ? QString("Malgun Gothic") : family);  // 글꼴을 못 읽으면 Windows 기본 한글 글꼴
    font.setPixelSize(px(Size::Body));
    font.setFeature(QFont::Tag("tnum"), 1);  // 숫자 폭을 같게 (표와 지표의 자릿수 정렬)
    font.setHintingPreference(QFont::PreferNoHinting);
    return font;
}
