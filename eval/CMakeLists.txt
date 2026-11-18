# Fingerprint algorithm evaluator (Windows, MSVC): core library, isolated algorithm host, CLI, GUI, tests.
# The evaluator links the CRT dynamically (Qt requires /MD); AlgoHost and the test DLLs keep the project's static CRT
# so they run on any PC without redistributables.
set(FPE_DYNAMIC_CRT "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
add_library(evalcore STATIC
  core/src/util.cpp
  core/src/image.cpp
  core/src/database.cpp
  core/src/plan.cpp
  core/src/worker.cpp
  core/src/runner.cpp
  core/src/metrics.cpp
  core/src/chart.cpp
  core/src/zip.cpp
  core/src/report.cpp
)
target_include_directories(evalcore PUBLIC core/include)
target_compile_definitions(evalcore PUBLIC UNICODE _UNICODE NOMINMAX)
set_target_properties(evalcore PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# The host must match the DLL's bitness: a Win32 build produces AlgoHost32.exe, an x64 build AlgoHost64.exe.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(FPE_HOST_NAME AlgoHost64)
else()
  set(FPE_HOST_NAME AlgoHost32)
endif()
add_executable(AlgoHost host/AlgoHost.cpp)
target_include_directories(AlgoHost PRIVATE core/include)
target_compile_definitions(AlgoHost PRIVATE UNICODE _UNICODE NOMINMAX)
set_target_properties(AlgoHost PROPERTIES OUTPUT_NAME ${FPE_HOST_NAME})

add_executable(fpeval cli/fpeval.cpp)
target_link_libraries(fpeval PRIVATE evalcore)
set_target_properties(fpeval PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

add_executable(evaltests tests/test_main.cpp)
target_link_libraries(evaltests PRIVATE evalcore)
set_target_properties(evaltests PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# Misbehaving test algorithms
foreach(kind OK CRASH HANG EXIT FAIL BADSCORE PRECISION OVERFLOW GUARD OVERREAD)
  string(TOLOWER ${kind} lower)
  add_library(dummy_${lower} SHARED tests/dummy_algo.cpp)
  target_compile_definitions(dummy_${lower} PRIVATE DUMMY_${kind})
  set_target_properties(dummy_${lower} PROPERTIES PREFIX "" FOLDER "test-dlls")
endforeach()

# Qt GUI (x64 only; needs Qt 6 — pass -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  find_package(Qt6 6.5 QUIET COMPONENTS Widgets Svg)
  if(Qt6_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/gui/CMakeLists.txt)
    add_subdirectory(gui)
  endif()
endif()
