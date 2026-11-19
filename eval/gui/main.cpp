// FpEval: 지문인식 알고리즘 성능 평가 프로그램 (Qt 6 GUI)
//
//   FpEval.exe                         일반 실행
//   FpEval.exe --capture <폴더> [--dll <dll>] [--db <폴더>] [--itype <n>] [--autorun]
//                                      화면을 자동으로 캡처 (발표 자료, 동작 확인용)
#include <QApplication>
#include <QFont>
#include <QStyleFactory>

#include "MainWindow.h"

namespace {
// 화면 모양 (Qt 스타일시트: CSS와 비슷한 문법)
const char* kStyleSheet = R"(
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

// 명령줄에서 "--이름 값" 의 값을 찾는다
QString argumentValue(const QStringList& args, const char* name) {
    const int i = static_cast<int>(args.indexOf(name));
    return i > 0 && i + 1 < args.size() ? args[i + 1] : QString();
}
}  // namespace

int main(int argc, char** argv) {
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    const QStringList args = app.arguments();
    const bool capture = args.contains("--capture");
    QApplication::setOrganizationName("SME3007");
    // 자동 캡처는 설정을 따로 저장해 사용자의 마지막 경로를 덮어쓰지 않는다
    QApplication::setApplicationName(capture ? "FpEvalCapture" : "FpEval");
    QApplication::setApplicationVersion("1.0.0");
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QApplication::setFont(QFont("Malgun Gothic", 9));
    app.setStyleSheet(kStyleSheet);

    MainWindow window;
    window.show();
    if (capture) {
        window.resize(1280, 820);
        window.captureScreens(argumentValue(args, "--capture"), argumentValue(args, "--dll"), argumentValue(args, "--db"),
                              argumentValue(args, "--itype").toInt(), args.contains("--autorun"));
    }
    return app.exec();
}
