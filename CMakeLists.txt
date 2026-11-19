cmake_minimum_required(VERSION 3.20)
project(FingerprintProject VERSION 1.0.0 LANGUAGES CXX)
include(cmake/VersionInfo.cmake)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
  add_compile_options(/W4 /utf-8)
  # Static CRT so the DLL runs on PCs without the VC++ redistributable.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
  add_compile_options(-Wall -Wextra -Wno-unused-parameter)
  # Static runtime so the DLL/EXE have no MinGW runtime dependencies.
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static -static-libgcc -static-libstdc++")
  set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -static -static-libgcc -static-libstdc++")
endif()

# ---- Fingerprint algorithm (core library) ----
add_library(fpcore STATIC
  # 공통
  algo/src/Geometry.cpp
  algo/src/Params.cpp
  algo/src/FingerprintTemplate.cpp
  algo/src/ImageProcessing.cpp
  # 특징 추출
  algo/src/GaborFilterBank.cpp
  algo/src/MinutiaDetector.cpp
  algo/src/FeatureExtractor.cpp
  # 매칭
  algo/src/PreparedTemplate.cpp
  algo/src/Alignment.cpp
  algo/src/MinutiaPairing.cpp
  algo/src/SimilarityScores.cpp
  algo/src/Matcher.cpp
)
target_include_directories(fpcore PUBLIC algo/include)
# Allow reassociation so the filter/correlation inner loops vectorize (results stay deterministic per build).
option(FP_FAST_MATH "Build the algorithm core with fast floating-point math" ON)
if(FP_FAST_MATH)
  if(MSVC)
    target_compile_options(fpcore PRIVATE /fp:fast)
  else()
    target_compile_options(fpcore PRIVATE -ffast-math -fno-finite-math-only)
  endif()
endif()

# ---- KISA-compatible DLL ----
add_library(FpAlgo SHARED algo/src/KisaApi.cpp)
target_link_libraries(FpAlgo PRIVATE fpcore)
set_target_properties(FpAlgo PROPERTIES PREFIX "")
fp_add_version_info(FpAlgo FILE FpAlgo.dll PRODUCT "FpAlgo 지문인식 알고리즘"
  DESCRIPTION "K-NBTC 규격 지문인식 알고리즘 DLL")

# ---- Experiment bench ----
add_executable(fpbench bench/fpbench.cpp bench/metrics.cpp bench/tiff.cpp)
target_link_libraries(fpbench PRIVATE fpcore)
fp_add_version_info(fpbench FILE fpbench.exe PRODUCT "FpAlgo 개발 도구" DESCRIPTION "지문 알고리즘 성능 벤치마크")

add_executable(fpviz bench/fpviz.cpp bench/tiff.cpp)
target_link_libraries(fpviz PRIVATE fpcore)
fp_add_version_info(fpviz FILE fpviz.exe PRODUCT "FpAlgo 개발 도구" DESCRIPTION "지문 알고리즘 단계별 시각화")

add_executable(fpcheck bench/fpcheck.cpp bench/tiff.cpp)
target_link_libraries(fpcheck PRIVATE fpcore)
fp_add_version_info(fpcheck FILE fpcheck.exe PRODUCT "FpAlgo 개발 도구" DESCRIPTION "지문 알고리즘 회전·이동 견고성 검사")

if(WIN32)
  add_executable(dllcheck bench/dllcheck.cpp bench/tiff.cpp)
  fp_add_version_info(dllcheck FILE dllcheck.exe PRODUCT "FpAlgo 개발 도구" DESCRIPTION "KISA DLL 인터페이스 호출 검사")
endif()

# ---- Evaluation program (Windows / MSVC only)
if(MSVC)
  add_subdirectory(eval)
endif()
