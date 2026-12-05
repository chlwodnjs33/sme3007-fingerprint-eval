// 버튼 아이콘을 코드로 그린다 (외부 그림 파일 없이, 화면 배율이 커져도 선명하게).
//
// 모든 아이콘이 같은 굵기의 선과 Theme 색을 쓰므로 모양이 통일된다.
//
// [static 멤버 함수만 있는 클래스] Icons::make(Icons::Kind::Play) 처럼 쓴다.
#pragma once
#include <QColor>
#include <QIcon>

class Icons {
public:
    enum class Kind { Play, Stop, Folder, Check, Retry, Save, Load, Document, Next };

    Icons() = delete;
    // color를 주지 않으면 본문 글자색. 비활성 버튼에서는 Qt가 아이콘을 자동으로 흐리게 그린다.
    static QIcon make(Kind kind, const QColor& color = QColor());
};
