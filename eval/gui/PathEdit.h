// 입력 칸 + "찾아보기" 버튼 (파일 열기 / 폴더 / 파일 저장).
//
// [상속] QWidget을 상속해 입력 칸과 버튼을 한 위젯으로 묶는다.
#pragma once
#include <QLineEdit>
#include <QToolButton>
#include <QWidget>

class PathEdit : public QWidget {
    Q_OBJECT
public:
    enum class Mode { OpenFile, Folder, SaveFile };
    PathEdit(Mode mode, const QString& filter = {}, QWidget* parent = nullptr);
    QString path() const { return m_edit->text(); }
    void setPath(const QString& path);  // 화면에는 Windows 경로 구분자(\)로 보여 준다
    void setPlaceholder(const QString& text) { m_edit->setPlaceholderText(text); }
    void setError(bool error);  // 잘못된 값이면 빨간 테두리 (이유는 아래 줄의 글로 보여 준다)

signals:
    void pathChanged(const QString& path);  // 찾아보기로 골랐거나 직접 입력을 마쳤을 때

private:
    void browse();
    Mode m_mode;
    QString m_filter;
    QLineEdit* m_edit;
    QToolButton* m_button;
};
