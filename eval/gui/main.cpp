// FpEval: 지문인식 알고리즘 성능 평가 프로그램 (Qt 6 GUI)
//
//   FpEval.exe                         일반 실행
//   FpEval.exe --capture <폴더> [--dll <dll>] [--db <폴더>] [--itype <n>] [--autorun]
//                                      화면을 자동으로 캡처 (발표 자료, 동작 확인용)
#include <QApplication>
#include <QFont>
#include <QStyleFactory>
#include <QStyleHints>

#include "MainWindow.h"
#include "Theme.h"

namespace {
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
    // Windows가 어두운 모드여도 밝은 화면으로 고정한다. 그렇지 않으면 Qt가 입력칸 · 체크 상자를 어둡게 그려
    // 스타일시트의 밝은 카드 위에서 글자가 보이지 않는다.
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QApplication::setPalette(Theme::palette());
    QApplication::setFont(QFont("Malgun Gothic", 9));
    app.setStyleSheet(Theme::styleSheet());  // 화면 모양은 FpEval.qss 한 파일에 있다

    MainWindow window;
    window.show();
    if (capture) {
        window.resize(1280, 820);  // 캡처는 화면 크기와 관계없이 같은 크기로
        window.captureScreens(argumentValue(args, "--capture"), argumentValue(args, "--dll"), argumentValue(args, "--db"),
                              argumentValue(args, "--itype").toInt(), args.contains("--autorun"));
    }
    return app.exec();
}
