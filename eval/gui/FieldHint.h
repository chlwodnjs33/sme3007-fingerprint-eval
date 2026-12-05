// 입력칸이나 카드 아래에 붙는 회색 설명 글 ("이 칸은 무엇이고, 바꾸면 무엇이 달라지는지").
//
// [상속] StatusLabel을 상속해 줄바꿈 높이 계산(카드가 세로로 늘어나지 않게)을 그대로 쓰고,
// 글자 모양만 스타일시트의 #fieldHint 로 바꾼다.
#pragma once
#include "StatusLabel.h"

class FieldHint : public StatusLabel {
    Q_OBJECT
public:
    explicit FieldHint(const QString& text, QWidget* parent = nullptr);
};
