// 다섯 단계 화면(시험 설정 · 시험 규칙 · 실행 · 결과 · 리포트)의 추상 기반 클래스.
//
// 모든 화면은 "머리말(단계 · 제목 · 설명 한 줄) → 내용 → 아래 이전/다음" 의 같은 틀에 놓인다.
// 틀은 MainWindow가 한 번만 만들고, 화면마다 다른 부분(제목, 설명, 다음 버튼 이름, 화면 전용 버튼)은
// 파생 클래스가 가상 함수를 재정의해서 알려 준다.
//
// [추상 클래스 + 가상 함수] title() / description()은 순수 가상 함수, 나머지는 기본 동작이 있는 가상 함수.
#pragma once
#include <QList>
#include <QWidget>

class StepPage : public QWidget {
    Q_OBJECT
public:
    explicit StepPage(QWidget* parent = nullptr) : QWidget(parent) {}

    virtual QString title() const = 0;        // 머리말 제목 ("시험 설정")
    virtual QString description() const = 0;  // 이 단계에서 하는 일 한 줄
    virtual QString nextLabel() const { return {}; }  // 아래 다음 버튼 ("다음: 시험 규칙"). 비면 다음 버튼이 없다
    // 다음 버튼이 이 화면의 주 버튼인지. 화면에 따로 주 동작(평가 시작, 리포트 만들기)이 있으면 false로 해서
    // 주 버튼(남색)이 한 화면에 하나만 보이게 한다.
    virtual bool nextIsPrimary() const { return true; }
    virtual QList<QWidget*> headerActions() { return {}; }  // 머리말 오른쪽에 놓을 버튼 (예: 이전 결과 불러오기)
    virtual QList<QWidget*> footerActions() { return {}; }  // 아래쪽 다음 버튼 왼쪽에 놓을 버튼 (예: 리포트 만들기)
};
