// Small reusable widgets: path selector, SVG chart view, section card, status badge.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QSvgRenderer>
#include <QToolButton>
#include <QWidget>

// Line edit + "찾아보기" button for a file or a folder.
class PathEdit : public QWidget {
    Q_OBJECT
public:
    enum class Mode { OpenFile, Folder, SaveFile };
    PathEdit(Mode mode, const QString& filter = {}, QWidget* parent = nullptr);
    QString path() const { return edit_->text(); }
    void setPath(const QString& p);
    void setPlaceholder(const QString& t) { edit_->setPlaceholderText(t); }

signals:
    void pathChanged(const QString& path);  // after browsing or editing finished

private:
    void browse();
    Mode mode_;
    QString filter_;
    QLineEdit* edit_;
    QToolButton* button_;
};

// Renders an SVG document (our charts) keeping its aspect ratio.
class ChartView : public QWidget {
    Q_OBJECT
public:
    explicit ChartView(QWidget* parent = nullptr);
    void setSvg(const QByteArray& svg);
    void clear();
    QSize sizeHint() const override { return {640, 480}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w * 3 / 4; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QSvgRenderer renderer_;
    bool empty_ = true;
};

// Titled white card used to group settings.
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(const QString& title, QWidget* parent = nullptr);
    QWidget* body() const { return body_; }

private:
    QWidget* body_;
};

// Coloured status text (ok / warning / error / neutral).
class StatusLabel : public QLabel {
    Q_OBJECT
public:
    enum class Kind { Neutral, Ok, Warning, Error };
    explicit StatusLabel(QWidget* parent = nullptr);
    void show(const QString& text, Kind kind);
};

QString formatDuration(double seconds);
