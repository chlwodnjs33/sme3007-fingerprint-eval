# 지문인식 알고리즘 평가 프로그램 (Windows, MSVC)
#   evalcore  : 평가 엔진 라이브러리 (GUI와 명령줄 프로그램이 함께 사용)
#   AlgoHost  : 알고리즘 DLL을 격리해서 실행하는 프로세스 (AlgoHost32.exe / AlgoHost64.exe)
#   FpEvalCli : 명령줄 평가 프로그램 (Windows는 파일 이름 대소문자를 구분하지 않으므로 GUI FpEval.exe와 다른 이름)
#   evaltests : 단위 테스트
#   FpEval    : Qt GUI 평가 프로그램 (gui/)
# 평가 프로그램은 Qt 때문에 CRT를 동적 링크(/MD)하고, AlgoHost와 테스트 DLL은 정적 링크(/MT)해서
# 재배포 패키지가 없는 PC에서도 실행되게 한다.
set(FPE_DYNAMIC_CRT "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

add_library(evalcore STATIC
  # 기본 도구
  core/src/Util.cpp
  core/src/Csv.cpp
  core/src/CsvLine.cpp
  core/src/CsvRow.cpp
  core/src/IniFile.cpp
  core/src/Sha256.cpp
  core/src/DllFile.cpp
  core/src/PatternTranslator.cpp
  core/src/TextMarkup.cpp
  core/src/ReportDocument.cpp
  core/src/StatusCounts.cpp
  core/src/KoreanMessageTranslator.cpp
  # 테스트 DB와 시험 계획
  core/src/Image.cpp
  core/src/ImageReader.cpp
  core/src/TiffReader.cpp
  core/src/BmpReader.cpp
  core/src/PgmReader.cpp
  core/src/RawReader.cpp
  core/src/Database.cpp
  core/src/Rng.cpp
  core/src/Plan.cpp
  core/src/EnrollRule.cpp
  core/src/GenuineRule.cpp
  core/src/ImpostorRule.cpp
  core/src/PlanGenerator.cpp
  core/src/PlanFile.cpp
  # 알고리즘 실행
  core/src/CallRecord.cpp
  core/src/CancelToken.cpp
  core/src/AlgoWorker.cpp
  core/src/RunResult.cpp
  core/src/LogFile.cpp
  core/src/RunLogger.cpp
  core/src/RunFolder.cpp
  core/src/Evaluation.cpp
  # 성능 지표
  core/src/EerEstimator.cpp
  core/src/FvcEerEstimator.cpp
  core/src/InterpolatedEerEstimator.cpp
  core/src/MetricsCalculator.cpp
  core/src/RunStats.cpp
  # 그래프
  core/src/SvgCanvas.cpp
  core/src/PdfCanvas.cpp
  core/src/EmfCanvas.cpp
  core/src/Chart.cpp
  core/src/DetChart.cpp
  core/src/ScoreDistributionChart.cpp
  core/src/ErrorRateChart.cpp
  core/src/RocChart.cpp
  # 리포트
  core/src/ZipWriter.cpp
  core/src/ReportBuilder.cpp
  core/src/HtmlReportWriter.cpp
  core/src/DocxReportWriter.cpp
  core/src/ReportGenerator.cpp
)
target_include_directories(evalcore PUBLIC core/include)
target_compile_definitions(evalcore PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
set_target_properties(evalcore PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# 호스트는 DLL과 비트 수가 같아야 한다: Win32 빌드는 AlgoHost32.exe, x64 빌드는 AlgoHost64.exe
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(FPE_HOST_NAME AlgoHost64)
else()
  set(FPE_HOST_NAME AlgoHost32)
endif()
add_executable(AlgoHost
  host/main.cpp
  host/AlgorithmHost.cpp
  host/GuardedBuffer.cpp
  host/PipeChannel.cpp
  host/SafeCall.cpp
)
target_include_directories(AlgoHost PRIVATE core/include)
target_compile_definitions(AlgoHost PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
set_target_properties(AlgoHost PROPERTIES OUTPUT_NAME ${FPE_HOST_NAME})
fp_add_version_info(AlgoHost FILE ${FPE_HOST_NAME}.exe PRODUCT "FpEval 지문인식 성능 평가"
  DESCRIPTION "FpEval 알고리즘 실행 호스트 (DLL 격리 실행)")

add_executable(FpEvalCli cli/main.cpp cli/CommandLine.cpp)
target_link_libraries(FpEvalCli PRIVATE evalcore)
set_target_properties(FpEvalCli PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})
fp_add_version_info(FpEvalCli FILE FpEvalCli.exe PRODUCT "FpEval 지문인식 성능 평가" DESCRIPTION "FpEval 명령줄 평가 프로그램")

add_executable(evaltests tests/test_main.cpp)
target_link_libraries(evaltests PRIVATE evalcore)
set_target_properties(evaltests PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# 일부러 잘못 동작하는 시험용 알고리즘 DLL들 (오류 감지 기능 검증용)
foreach(kind OK CRASH HANG EXIT FAIL BADSCORE PRECISION OVERFLOW GUARD OVERREAD)
  string(TOLOWER ${kind} lower)
  add_library(dummy_${lower} SHARED tests/dummy_algo.cpp)
  target_compile_definitions(dummy_${lower} PRIVATE DUMMY_${kind})
  set_target_properties(dummy_${lower} PROPERTIES PREFIX "" FOLDER "test-dlls")
  fp_add_version_info(dummy_${lower} FILE dummy_${lower}.dll PRODUCT "FpEval 지문인식 성능 평가"
    DESCRIPTION "FpEval 오류 감지 시험용 DLL (${kind})")
endforeach()

# Qt GUI (x64 전용, Qt 6 필요: -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  find_package(Qt6 6.5 QUIET COMPONENTS Widgets Svg)
  if(Qt6_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/gui/CMakeLists.txt)
    add_subdirectory(gui)
  endif()
endif()
