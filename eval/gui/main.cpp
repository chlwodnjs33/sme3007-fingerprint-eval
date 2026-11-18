// FpEval: fingerprint algorithm evaluation program (Qt 6 GUI).
#include <QApplication>
#include <QFont>
#include <QStyleFactory>

#include "MainWindow.h"

namespace {
const char* kStyle = R"(
QWidget { color: #1d2330; }
QMainWindow, #pages { background: #f3f5f9; }
#sidebar { background: #16233d; }
#brand { color: white; font-size: 20px; font-weight: 700; padding-left: 20px; }
#brandSub { color: #9fb0cc; padding-left: 20px; }
#nav { background: transparent; border: none; color: #cfd8e8; font-size: 14px; outline: 0; }
#nav::item { padding: 11px 18px; border-left: 3px solid transparent; }
#nav::item:selected { background: #22355a; color: white; border-left: 3px solid #5b8def; }
#nav::item:hover:!selected { background: #1c2c4a; }
#nav::item:disabled { color: #5a6782; }
#card { background: white; border: 1px solid #dde3ec; border-radius: 8px; }
#cardTitle { font-size: 14px; font-weight: 700; color: #1f4fa8; }
#hint { color: #6b7485; }
#summary { font-size: 13px; padding: 4px 0 8px 0; }
#headline { font-size: 15px; }
#phase { font-size: 14px; font-weight: 600; }
#preview { background: #eef1f6; border-radius: 6px; }
#log { font-family: Consolas, 'Malgun Gothic'; font-size: 12px; background: #fbfcfe; }
QPushButton { padding: 6px 14px; border: 1px solid #c5cdda; border-radius: 5px; background: #ffffff; }
QPushButton:hover { background: #f0f4fb; }
QPushButton:disabled { color: #a3abb8; background: #f5f6f8; }
QPushButton#primary { background: #1f4fa8; color: white; border: 1px solid #1f4fa8; font-weight: 600; }
QPushButton#primary:hover { background: #2a5fc4; }
QPushButton#primary:disabled { background: #9db1d8; border-color: #9db1d8; }
QPushButton#danger { color: #c4320a; border-color: #e6b3a3; }
QProgressBar { border: 1px solid #c5cdda; border-radius: 5px; height: 20px; text-align: center; background: #f3f5f9; }
QProgressBar::chunk { background: #2f6fd6; border-radius: 4px; }
QTableWidget { gridline-color: #e3e8f0; alternate-background-color: #f8fafd; selection-background-color: #dce8fb; selection-color: #1d2330; }
QHeaderView::section { background: #eef2f8; border: none; border-bottom: 1px solid #d5dce8; padding: 5px; font-weight: 600; }
QTabWidget::pane { border: 1px solid #dde3ec; background: white; border-radius: 6px; }
QTabBar::tab { padding: 7px 16px; }
QTabBar::tab:selected { font-weight: 600; color: #1f4fa8; }
)";
}

int main(int argc, char** argv) {
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    QApplication::setOrganizationName("SME3007");
    // capture/automation runs keep their own settings so they never overwrite the user's last paths
    QApplication::setApplicationName(QCoreApplication::arguments().contains("--capture") ? "FpEvalCapture" : "FpEval");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QFont f("Malgun Gothic", 9);
    QApplication::setFont(f);
    app.setStyleSheet(kStyle);
    MainWindow w;
    w.show();
    // FpEval --capture <dir> [--dll <dll>] [--db <folder>] [--itype <n>] [--autorun]
    const QStringList args = app.arguments();
    if (const int i = static_cast<int>(args.indexOf("--capture")); i > 0 && i + 1 < args.size()) {
        auto value = [&](const char* key) {
            const int k = static_cast<int>(args.indexOf(key));
            return k > 0 && k + 1 < args.size() ? args[k + 1] : QString();
        };
        w.resize(1280, 820);
        w.captureScreens(args[i + 1], value("--dll"), value("--db"), value("--itype").toInt(), args.contains("--autorun"));
    }
    return app.exec();
}
