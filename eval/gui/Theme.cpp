#include "Theme.h"

#include <QFile>
#include <utility>

namespace {
// 색 표: (스타일시트에서 쓰는 이름, 역할, 값)
struct Entry {
    const char* name;
    Theme::Role role;
    const char* value;
};
const Entry kPalette[] = {
    {"inkRaised", Theme::Role::InkRaised, "#22355a"},
    {"inkText", Theme::Role::InkText, "#d5ddeb"},
    {"inkMuted", Theme::Role::InkMuted, "#7f8eab"},
    {"ink", Theme::Role::Ink, "#16233d"},
    {"surface", Theme::Role::Surface, "#f3f5f9"},
    {"card", Theme::Role::Card, "#ffffff"},
    {"line", Theme::Role::Line, "#dde3ec"},
    {"text", Theme::Role::Text, "#1d2330"},
    {"muted", Theme::Role::Muted, "#667085"},
    {"accentSoft", Theme::Role::AccentSoft, "#e9effb"},
    {"accent", Theme::Role::Accent, "#1f4fa8"},
    {"ok", Theme::Role::Ok, "#18794e"},
    {"warning", Theme::Role::Warning, "#b25e09"},
    {"error", Theme::Role::Error, "#c4320a"},
    {"genuine", Theme::Role::Genuine, "#2a7fc1"},    // 본인·타인: 그래프와 같은 파랑·주황 (적록 색각 이상에서도 구분)
    {"impostor", Theme::Role::Impostor, "#d95f02"},
};
}  // namespace

QColor Theme::color(Role role) {
    for (const Entry& e : kPalette)
        if (e.role == role) return QColor(e.value);
    return QColor(Qt::black);
}

QString Theme::styleSheet() {
    QFile file(":/FpEval.qss");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    QString text = QString::fromUtf8(file.readAll());
    // 이름이 긴 것부터 바꾼다 (@inkText 를 @ink 보다 먼저): 표가 그 순서로 되어 있다
    for (const Entry& e : kPalette) text.replace(QString("@") + e.name, e.value);
    return text;
}

QPalette Theme::palette() {
    QPalette p;
    const QColor surface = color(Role::Surface), card = color(Role::Card), text = color(Role::Text), muted = color(Role::Muted);
    const QColor line = color(Role::Line), accent = color(Role::Accent);
    // 모든 상태(활성 / 비활성 창)에 같은 색
    p.setColor(QPalette::Window, surface);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, card);  // 입력칸, 표, 체크 상자 바탕
    p.setColor(QPalette::AlternateBase, surface);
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
    // 비활성(실행 중 잠긴 입력칸 등): 회색 바탕에 읽을 수 있는 회색 글자
    p.setColor(QPalette::Disabled, QPalette::Base, surface);
    p.setColor(QPalette::Disabled, QPalette::Button, surface);
    for (QPalette::ColorRole role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) p.setColor(QPalette::Disabled, role, muted);
    p.setColor(QPalette::Disabled, QPalette::Highlight, muted);
    return p;
}
