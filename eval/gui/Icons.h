// 단색 SVG 아이콘 (resources/icons, 실행 파일 안에 들어 있다).
//
// 아이콘은 검은 선으로 그려 두고, 쓸 때 원하는 색으로 칠해서 돌려준다. 그래서 같은 아이콘을 버튼(글자색),
// 주 버튼(흰색), 상태 표시(통과 초록 · 오류 빨강)에 함께 쓴다. 화면 배율이 커져도 SVG라 선명하다.
//
// [static 멤버 함수만 있는 클래스] Icons::make(Icons::Kind::Play) 처럼 쓴다.
#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>

class Icons {
public:
    enum class Kind {
        Play, Stop, Folder, Check, Retry, Save, Load, Document, Next, Prev,  // 동작
        Ok, Fail, Timeout, Crash, Mismatch, Process, Info,                    // 상태 (색과 함께 쓴다)
    };

    Icons() = delete;
    // color를 주지 않으면 본문 글자색. 비활성 버튼에서는 Qt가 아이콘을 자동으로 흐리게 그린다.
    static QIcon make(Kind kind, const QColor& color = QColor());
    // 글자 옆에 붙이는 작은 그림 (logicalSize는 화면 배율 1 기준 크기)
    static QPixmap pixmap(Kind kind, const QColor& color, int logicalSize, qreal devicePixelRatio = 1.0);
};
