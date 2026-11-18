cmake_minimum_required(VERSION 3.20)
project(FingerprintProject CXX)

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
  algo/src/image_ops.cpp
  algo/src/extract.cpp
  algo/src/mcc.cpp
  algo/src/template_io.cpp
  algo/src/params.cpp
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
add_library(FpAlgo SHARED algo/src/kisa_api.cpp)
target_link_libraries(FpAlgo PRIVATE fpcore)
set_target_properties(FpAlgo PROPERTIES PREFIX "")

# ---- Experiment bench ----
add_executable(fpbench bench/fpbench.cpp bench/metrics.cpp bench/tiff.cpp)
target_link_libraries(fpbench PRIVATE fpcore)

add_executable(fpviz bench/fpviz.cpp bench/tiff.cpp)
target_link_libraries(fpviz PRIVATE fpcore)

add_executable(fpcheck bench/fpcheck.cpp bench/tiff.cpp)
target_link_libraries(fpcheck PRIVATE fpcore)

if(WIN32)
  add_executable(dllcheck bench/dllcheck.cpp bench/tiff.cpp)
endif()

# ---- Evaluation program (Windows / MSVC only)
if(MSVC)
  add_subdirectory(eval)
endif()
