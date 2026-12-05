// 명세에서 "적용 수식 선택"이 필요한 두 항목(EER 계산, FTA 처리)을 고르는 상자.
//
// 결과 화면과 리포트 화면에 같은 상자가 하나씩 있다. 둘 다 AppState의 같은 값을 바꾸고,
// AppState가 지표를 다시 계산하면(metricsChanged) 두 상자가 모두 그 값으로 맞춰진다.
// 그래서 한쪽에서 바꾸면 다른 쪽 화면과 리포트에도 같은 수식이 쓰인다.
//
// [클래스로 묶어 재사용] 같은 콤보 상자 두 개와 연결 코드를 화면마다 다시 쓰지 않는다.
#pragma once
#include <QComboBox>
#include <QWidget>

#include "AppState.h"

class MetricOptionsBox : public QWidget {
    Q_OBJECT
public:
    explicit MetricOptionsBox(AppState* state, QWidget* parent = nullptr);

private:
    void apply();  // 화면에서 고른 수식 → AppState (지표 다시 계산)
    void sync();   // AppState → 화면

    AppState* m_state;
    QComboBox *m_eerMethod, *m_probeFailure;
};
