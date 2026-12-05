// 디자인 토큰(색 · 글자 크기 · 여백 · 모서리)을 한곳에서 관리한다.
//
// 값은 이 클래스(Theme.cpp의 표)에만 있다. 스타일시트(resources/theme.qss)에는 값 대신 @accent, @fontBody 같은
// 이름을 쓰고, styleSheet()가 읽을 때 실제 값으로 바꾼다. 코드에서 여백이나 색이 필요할 때도 Theme를 거친다.
// 그래서 디자인을 바꾸려면 Theme.cpp의 표 한 곳만 고치면 된다.
//
// 디자인 방향 "시험 성적서": 흰 문서 위에 구획선과 여백으로 묶고, 강조색(짙은 남색)은 주 버튼 · 현재 단계 · EER에만 쓴다.
// 상태색(통과 · 주의 · 오류)은 늘 아이콘이나 기호와 함께 쓴다 (색만으로 구분하지 않는다).
//
// [static 멤버 함수만 있는 클래스] 상태가 없으므로 객체를 만들지 않고 Theme::color(...) 처럼 쓴다.
#pragma once
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QString>

class Theme {
public:
    enum class Role {
        Surface,     // 문서 뒤 바탕 (왼쪽 단계 목록이 놓이는 곳)
        Card,        // 문서(흰 종이) 바탕
        Field,       // 잠긴 입력칸 바탕
        Line,        // 테두리, 표 머리 아래 선
        Hair,        // 구획 사이 가는 선
        Text,        // 본문 글자
        Muted,       // 보조 글자 (흰 바탕 대비 5.8 : 1)
        Faint,       // 아직 갈 수 없는 단계
        Accent,      // 강조 (주 버튼, 현재 단계, EER)
        AccentSoft,  // 강조색의 옅은 바탕
        Ok,          // 통과, 완료
        Warning,     // 주의 (표본 부족, 시간 초과)
        Error,       // 오류 (충돌, 미달, 무효)
        ErrorSoft,   // 잘못된 입력칸 바탕
        Genuine,     // 본인 비교 (그래프와 같은 파랑)
        Impostor,    // 타인 비교 (그래프와 같은 주황)
    };
    // 여백: 4의 배수 단계만 쓴다
    enum class Space { XS = 4, S = 8, M = 12, L = 16, XL = 24, XXL = 32 };
    // 글자 크기 (px)
    enum class Size { Small = 12, Body = 13, Section = 14, Value = 20, Title = 24, Hero = 28 };

    Theme() = delete;
    static QColor color(Role role);
    static QString hex(Role role) { return color(role).name(); }
    static constexpr int space(Space s) { return static_cast<int>(s); }
    static constexpr int px(Size s) { return static_cast<int>(s); }
    static constexpr int kRadius = 4;      // 입력칸 · 버튼 모서리
    static constexpr int kPaperRadius = 6;  // 문서 모서리

    static QString styleSheet();  // theme.qss를 읽어 @이름을 실제 값으로 바꾼 문자열
    // 입력칸 · 체크 상자 · 비활성 상태처럼 스타일시트가 다루지 않는 부분의 색.
    // Windows가 어두운 모드여도 같은 밝은 화면이 되도록 프로그램 시작 때 QApplication::setPalette()로 적용한다.
    static QPalette palette();
    // Pretendard(실행 파일 안의 글꼴)를 등록하고 본문 글꼴을 돌려준다. 숫자는 고정폭(tnum)이라 표의 자릿수가 맞는다.
    static QFont loadFonts();
};
