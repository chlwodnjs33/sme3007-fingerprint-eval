// 화면에 숫자를 보여 줄 때 쓰는 표기 (시간, 백분율, 개수).
//
// [static 멤버 함수만 있는 클래스] 전역 함수 대신 한 클래스에 모아 둔다. TextFormat::duration(65) → "1분 5초"
#pragma once
#include <QString>

class TextFormat {
public:
    TextFormat() = delete;
    static QString duration(double seconds);                // "1분 5초" (음수면 "-")
    static QString percent(double ratio, int decimals = 3);  // 0.02183 → "2.183 %", NaN → "N/A"
    static QString count(size_t n);                          // 18960 → "18,960"
};
