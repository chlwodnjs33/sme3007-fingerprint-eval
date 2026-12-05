// FpEval: 지문인식 알고리즘 성능 평가 프로그램 (Qt 6 GUI)
//
//   FpEval.exe                         일반 실행
//   FpEval.exe --screenshot <폴더> [--dll <dll>] [--db <폴더>] [--itype <n>] [--error-dll <dll>]
//                                      빈 상태 · 검증 실패 · 정상 평가 · 오류 감지 화면을 모두 PNG로 찍고 끝낸다
//                                      (디자인 확인, 발표 자료용. --size 1280x720 처럼 창 크기를 줄 수 있다)
#include <QApplication>
#include <QSettings>
#include <QStyleFactory>
#include <QStyleHints>

#include "MainWindow.h"
#include "ScreenshotTour.h"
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
    const bool screenshot = args.contains("--screenshot");
    QApplication::setOrganizationName("SME3007");
    // 자동 화면 찍기는 설정을 따로 저장해 사용자의 마지막 경로를 덮어쓰지 않는다
    QApplication::setApplicationName(screenshot ? "FpEvalScreenshot" : "FpEval");
    if (screenshot) QSettings().clear();  // 매번 처음 실행한 상태(빈 상태)에서 시작
    QApplication::setApplicationVersion("1.0.0");
    // Windows가 어두운 모드여도 밝은 화면으로 고정한다. 그렇지 않으면 Qt가 입력칸 · 체크 상자를 어둡게 그려
    // 흰 문서 위에서 글자가 보이지 않는다.
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QApplication::setPalette(Theme::palette());
    QApplication::setFont(Theme::loadFonts());  // Pretendard (실행 파일 안의 글꼴)
    app.setStyleSheet(Theme::styleSheet());      // 화면 모양은 resources/theme.qss 한 파일에 있다

    MainWindow window;
    window.show();
    if (screenshot) {
        const QStringList size = argumentValue(args, "--size").split('x');
        window.resize(size.size() == 2 ? size[0].toInt() : 1280, size.size() == 2 ? size[1].toInt() : 800);
        ScreenshotTour tour(window, argumentValue(args, "--screenshot"), argumentValue(args, "--dll"), argumentValue(args, "--db"),
                            argumentValue(args, "--itype").toInt(), argumentValue(args, "--error-dll"));
        tour.run();
        return 0;
    }
    return app.exec();
}
