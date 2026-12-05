// 디자인 확인용 자동 화면 찍기:  FpEval.exe --screenshot <폴더> [--dll <dll>] [--db <폴더>] [--itype <n>] [--error-dll <dll>]
//
// 각 단계 화면을 상태별로 채운 뒤 QWidget::grab()으로 PNG를 저장하고 프로그램을 끝낸다.
//   1) 빈 상태      DLL·DB를 고르기 전
//   2) 검증 실패    DLL이 아닌 파일, 영상이 없는 폴더
//   3) 정상 평가    우리 DLL + FVC2002 DB3로 평가 → 결과 → 리포트
//   4) 오류 감지    일부러 죽는 시험용 DLL(dummy_crash)로 평가
// --dll / --db / --error-dll을 주지 않으면 실행 파일 위쪽 폴더에서 저장소의 기본 위치(build-x64, data)를 찾는다.
// 사용자 설정을 건드리지 않도록 main.cpp가 별도 이름(FpEvalScreenshot)의 설정을 쓴다.
#pragma once
#include <QString>
#include <functional>

class MainWindow;

class ScreenshotTour {
public:
    ScreenshotTour(MainWindow& window, const QString& folder, const QString& dll, const QString& database, int iType,
                   const QString& errorDll);
    void run();  // 모든 화면을 찍는다 (끝날 때까지 돌아오지 않음)

private:
    void shot(int step, const QString& name);                        // 단계로 이동해 찍기
    void waitUntil(const std::function<bool()>& done, int timeoutMs);  // 조건이 될 때까지 이벤트 처리
    void runEvaluation(const QString& progressShot);                  // 평가를 시작하고 끝날 때까지 기다린다
    QString findInRepository(const QString& relativePath) const;      // 실행 파일 위쪽 폴더들에서 찾기

    MainWindow& m_window;
    QString m_folder, m_dll, m_database, m_errorDll;
    int m_iType;
};
