// 여러 화면에서 다시 쓰는 작은 위젯들: 경로 선택, SVG 그래프 표시, 설정 묶음 카드, 상태 표시 글자.
//
// [상속] 모두 Qt 위젯 클래스를 상속해서 필요한 기능만 더한다.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QSvgRenderer>
#include <QToolButton>
#include <QWidget>

// 입력 칸 + "찾아보기" 버튼 (파일 열기 / 폴더 / 파일 저장)
class PathEdit : public QWidget {
    Q_OBJECT
public:
    enum class Mode { OpenFile, Folder, SaveFile };
    PathEdit(Mode mode, const QString& filter = {}, QWidget* parent = nullptr);
    QString path() const { return m_edit->text(); }
    void setPath(const QString& path);
    void setPlaceholder(const QString& text) { m_edit->setPlaceholderText(text); }

signals:
    void pathChanged(const QString& path);  // 찾아보기로 골랐거나 직접 입력을 마쳤을 때

private:
    void browse();
    Mode m_mode;
    QString m_filter;
    QLineEdit* m_edit;
    QToolButton* m_button;
};

// SVG 문서(평가 엔진이 만든 그래프)를 비율을 유지하며 그린다
class ChartView : public QWidget {
    Q_OBJECT
public:
    explicit ChartView(QWidget* parent = nullptr);
    void setSvg(const QByteArray& svg);
    void clear();
    // [가상 함수 재정의] Qt 레이아웃이 부르는 함수들을 바꿔 4:3 비율을 유지한다
    QSize sizeHint() const override { return {640, 480}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w * 3 / 4; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QSvgRenderer m_renderer;
    bool m_empty = true;
};

// 제목이 있는 흰색 카드 (설정 묶음)
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(const QString& title, QWidget* parent = nullptr);
    QWidget* body() const { return m_body; }

private:
    QWidget* m_body;
};

// 색으로 상태를 보여 주는 글자 (정상 / 경고 / 오류 / 보통)
class StatusLabel : public QLabel {
    Q_OBJECT
public:
    enum class Kind { Neutral, Ok, Warning, Error };
    explicit StatusLabel(QWidget* parent = nullptr);
    void show(const QString& text, Kind kind);
};

QString formatDuration(double seconds);  // "1분 5초"
