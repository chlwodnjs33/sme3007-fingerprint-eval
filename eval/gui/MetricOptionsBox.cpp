#include "MetricOptionsBox.h"

#include <QFormLayout>
#include <QSignalBlocker>

MetricOptionsBox::MetricOptionsBox(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* form = new QFormLayout(this);
    form->setContentsMargins(0, 0, 0, 0);
    m_eerMethod = new QComboBox(this);
    m_eerMethod->addItem(tr("FVC 추정 (t1, t2) — 명세 수식"), static_cast<int>(fpe::MetricOptions::EerMethod::FvcEstimate));
    m_eerMethod->addItem(tr("FMR · FNMR 교차점 선형 보간"), static_cast<int>(fpe::MetricOptions::EerMethod::Interpolated));
    m_eerMethod->setToolTip(tr("FVC 추정: FNMR ≤ FMR가 되는 두 임계값 t1, t2의 FMR·FNMR로 EER 구간을 잡고 가운데를 보고합니다 (명세 p8)."));
    m_probeFailure = new QComboBox(this);
    m_probeFailure->addItem(tr("인식 템플릿 실패 → N_EF (등록 실패와 같게)"), static_cast<int>(fpe::MetricOptions::ProbeFailure::AsEnrollFailure));
    m_probeFailure->addItem(tr("인식 템플릿 실패 → N_MF (매칭 실패로)"), static_cast<int>(fpe::MetricOptions::ProbeFailure::AsMatchFailure));
    m_probeFailure->setToolTip(tr("KISA_Attempt가 실패한 영상과의 비교를 어느 실패 횟수에 넣을지 정합니다. REJ와 EER*에 영향을 줍니다."));
    form->addRow(tr("EER 계산"), m_eerMethod);
    form->addRow(tr("FTA 처리"), m_probeFailure);

    connect(m_eerMethod, &QComboBox::currentIndexChanged, this, &MetricOptionsBox::apply);
    connect(m_probeFailure, &QComboBox::currentIndexChanged, this, &MetricOptionsBox::apply);
    connect(m_state, &AppState::metricsChanged, this, &MetricOptionsBox::sync);
    sync();
}

void MetricOptionsBox::apply() {
    fpe::MetricOptions options = m_state->metricOptions();
    options.eerMethod = static_cast<fpe::MetricOptions::EerMethod>(m_eerMethod->currentData().toInt());
    options.probeFailure = static_cast<fpe::MetricOptions::ProbeFailure>(m_probeFailure->currentData().toInt());
    m_state->setMetricOptions(options);
}

void MetricOptionsBox::sync() {
    const QSignalBlocker block1(m_eerMethod), block2(m_probeFailure);  // 맞추는 중에 apply()가 불리지 않게
    m_eerMethod->setCurrentIndex(m_eerMethod->findData(static_cast<int>(m_state->metricOptions().eerMethod)));
    m_probeFailure->setCurrentIndex(m_probeFailure->findData(static_cast<int>(m_state->metricOptions().probeFailure)));
}
