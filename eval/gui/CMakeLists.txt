# Qt 6 Widgets GUI 평가 프로그램 (FpEval.exe)
set(CMAKE_AUTOMOC ON)  # Q_OBJECT 클래스의 시그널/슬롯 코드를 Qt moc가 자동 생성
set(CMAKE_AUTORCC ON)  # resources/FpEval.qrc(스타일시트 · 글꼴 · 아이콘)를 실행 파일 안에 넣는다
add_executable(FpEval WIN32
  main.cpp
  QtConvert.h
  AppState.h AppState.cpp
  resources/FpEval.qrc resources/theme.qss
  Theme.h Theme.cpp
  Icons.h Icons.cpp
  TextFormat.h TextFormat.cpp
  PathEdit.h PathEdit.cpp
  ChartView.h ChartView.cpp
  Card.h Card.cpp
  FieldHint.h FieldHint.cpp
  StepPage.h
  PageHeader.h PageHeader.cpp
  PageFooter.h PageFooter.cpp
  EmptyState.h EmptyState.cpp
  StatusLabel.h StatusLabel.cpp
  MetricTile.h MetricTile.cpp
  StepDelegate.h StepDelegate.cpp
  StepList.h StepList.cpp
  DatabaseLoader.h DatabaseLoader.cpp
  MetricOptionsBox.h MetricOptionsBox.cpp
  EvaluationThread.h EvaluationThread.cpp
  SetupPage.h SetupPage.cpp
  RulesPage.h RulesPage.cpp
  RunPage.h RunPage.cpp
  ResultsPage.h ResultsPage.cpp
  ReportPage.h ReportPage.cpp
  MainWindow.h MainWindow.cpp
  ScreenshotTour.h ScreenshotTour.cpp
)
fp_add_version_info(FpEval FILE FpEval.exe PRODUCT "FpEval 지문인식 성능 평가"
  DESCRIPTION "FpEval 지문인식 알고리즘 성능 평가 프로그램" ICON "${CMAKE_CURRENT_SOURCE_DIR}/FpEval.ico")
target_link_libraries(FpEval PRIVATE evalcore Qt6::Widgets Qt6::Svg)
set_target_properties(FpEval PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# 빌드할 때마다 실행 파일 옆에 Qt 런타임 DLL을 복사한다 (windeployqt는 Qt에 들어 있다)
get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_qtbin "${_qmake}" DIRECTORY)
find_program(WINDEPLOYQT windeployqt HINTS "${_qtbin}")
if(WINDEPLOYQT)
  add_custom_command(TARGET FpEval POST_BUILD
    COMMAND "${WINDEPLOYQT}" --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime
            "$<TARGET_FILE:FpEval>" > nul
    COMMENT "windeployqt FpEval")
endif()

# GUI 옆에 AlgoHost64.exe (그리고 Win32 빌드의 AlgoHost32.exe)가 있어야 한다
add_dependencies(FpEval AlgoHost)
add_custom_command(TARGET FpEval POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:AlgoHost>" "$<TARGET_FILE_DIR:FpEval>")
set(FPE_HOST32_EXE "${CMAKE_SOURCE_DIR}/build-win32/eval/Release/AlgoHost32.exe" CACHE FILEPATH "AlgoHost32.exe from the Win32 build")
if(EXISTS "${FPE_HOST32_EXE}")
  add_custom_command(TARGET FpEval POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FPE_HOST32_EXE}" "$<TARGET_FILE_DIR:FpEval>")
endif()
