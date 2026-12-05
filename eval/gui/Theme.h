// 화면 색과 스타일시트를 한곳에서 관리한다.
//
// 색 이름(Role)과 값은 이 클래스에만 있다. 스타일시트 파일(FpEval.qss)에는 색 대신 @accent 같은 이름을 쓰고,
// styleSheet()가 읽을 때 실제 색으로 바꾼다. 코드에서 글자색이 필요할 때도 Theme::hex()를 쓴다.
// 그래서 색을 바꾸려면 Theme.cpp의 표 한 곳만 고치면 된다.
//
// [static 멤버 함수만 있는 클래스] 상태가 없으므로 객체를 만들지 않고 Theme::color(...) 처럼 쓴다.
#pragma once
#include <QColor>
#include <QPalette>
#include <QString>

class Theme {
public:
    enum class Role {
        Ink,          // 사이드바 바탕
        InkRaised,    // 사이드바 선택 항목
        InkText,      // 사이드바 글자
        InkMuted,     // 사이드바 보조 글자, 잠긴 단계
        Surface,      // 페이지 바탕
        Card,         // 카드 바탕
        Line,         // 테두리
        Text,         // 본문 글자
        Muted,        // 보조 글자
        Accent,       // 강조 (주요 버튼, 현재 단계, EER)
        AccentSoft,   // 강조색의 옅은 바탕
        Ok,           // 정상, 완료
        Warning,      // 주의 (시간 초과, 부분 평가)
        Error,        // 오류 (충돌, 출력 불일치)
        Genuine,      // 본인 비교
        Impostor,     // 타인 비교
    };

    Theme() = delete;
    static QColor color(Role role);
    static QString hex(Role role) { return color(role).name(); }
    static QString styleSheet();  // FpEval.qss를 읽어 @색이름을 실제 색으로 바꾼 문자열
    // 입력칸·체크 상자·비활성 상태처럼 스타일시트가 다루지 않는 부분의 색.
    // Windows가 어두운 모드여도 같은 밝은 화면이 되도록 프로그램 시작 때 QApplication::setPalette()로 적용한다.
    static QPalette palette();
};
