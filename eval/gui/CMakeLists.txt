# Qt 6 Widgets GUI of the evaluator.
set(CMAKE_AUTOMOC ON)
add_executable(FpEval WIN32
  main.cpp
  AppState.h AppState.cpp
  Widgets.h Widgets.cpp
  SetupPage.h SetupPage.cpp
  RulesPage.h RulesPage.cpp
  RunPage.h RunPage.cpp
  ResultsPage.h ResultsPage.cpp
  ReportPage.h ReportPage.cpp
  MainWindow.h MainWindow.cpp
  app.rc
)
target_link_libraries(FpEval PRIVATE evalcore Qt6::Widgets Qt6::Svg)
set_target_properties(FpEval PROPERTIES MSVC_RUNTIME_LIBRARY ${FPE_DYNAMIC_CRT})

# Copy the Qt runtime next to the executable after each build (windeployqt ships with Qt).
get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_qtbin "${_qmake}" DIRECTORY)
find_program(WINDEPLOYQT windeployqt HINTS "${_qtbin}")
if(WINDEPLOYQT)
  add_custom_command(TARGET FpEval POST_BUILD
    COMMAND "${WINDEPLOYQT}" --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime
            "$<TARGET_FILE:FpEval>" > nul
    COMMENT "windeployqt FpEval")
endif()

# The GUI needs AlgoHost64.exe (and AlgoHost32.exe from the Win32 build) next to it.
add_dependencies(FpEval AlgoHost)
add_custom_command(TARGET FpEval POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:AlgoHost>" "$<TARGET_FILE_DIR:FpEval>")
set(FPE_HOST32_EXE "${CMAKE_SOURCE_DIR}/build-win32/eval/Release/AlgoHost32.exe" CACHE FILEPATH "AlgoHost32.exe from the Win32 build")
if(EXISTS "${FPE_HOST32_EXE}")
  add_custom_command(TARGET FpEval POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${FPE_HOST32_EXE}" "$<TARGET_FILE_DIR:FpEval>")
endif()
