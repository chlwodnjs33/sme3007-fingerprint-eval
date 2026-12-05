// 사이드바의 단계 표시: 설정 → 규칙 → 실행 → 결과 → 리포트.
//
// 단계마다 상태(대기 / 완료 / 잠김)와 한 줄 요약(예: "FpAlgo.dll · DB 80장")을 보여 줘서,
// 처음 쓰는 사람도 지금 어디까지 했고 다음에 무엇을 해야 하는지 알 수 있다. 그리는 일은 StepDelegate가 한다.
//
// [상속] QListWidget을 상속해 단계 전용 함수(addStep, setStep)를 더한다.
#pragma once
#include <QListWidget>

class StepList : public QListWidget {
    Q_OBJECT
public:
    enum class State { Pending, Done, Locked };  // 지금 보고 있는 단계는 선택 상태로 따로 표시된다
    enum Role { DetailRole = Qt::UserRole, StateRole, NumberRole };  // 항목에 붙이는 값의 이름

    explicit StepList(QWidget* parent = nullptr);
    void addStep(const QString& title);
    void setStep(int index, State state, const QString& detail);
};
