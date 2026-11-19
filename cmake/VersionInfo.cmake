# 실행 파일과 DLL에 Windows 버전 정보(파일 속성 > 자세히)를 넣는다.
#
#   fp_add_version_info(<대상> FILE <파일 이름> PRODUCT <제품 이름> DESCRIPTION <설명> [ICON <.ico 경로>])
#
# 버전 번호는 최상위 project(... VERSION x.y.z) 를 따른다. 버전 정보가 없는 실행 파일은
# 백신 프로그램이 의심하는 경우가 있어서, 배포하는 파일에는 모두 넣는다.
set(FP_COMPANY "SME3007 Team Project")

function(fp_add_version_info target)
  if(NOT MSVC)
    return()  # MinGW 실험 빌드에는 넣지 않는다
  endif()
  cmake_parse_arguments(ARG "" "FILE;PRODUCT;DESCRIPTION;ICON" "" ${ARGN})

  get_target_property(type ${target} TYPE)
  if(type STREQUAL "SHARED_LIBRARY")
    set(FP_FILETYPE VFT_DLL)
  else()
    set(FP_FILETYPE VFT_APP)
  endif()
  if(ARG_ICON)
    # Qt는 IDI_ICON1 이라는 아이콘을 창 아이콘으로도 쓴다
    set(FP_ICON_LINE "IDI_ICON1 ICON \"${ARG_ICON}\"")
  else()
    set(FP_ICON_LINE "")
  endif()
  set(FP_FILE "${ARG_FILE}")
  get_filename_component(FP_INTERNAL_NAME "${ARG_FILE}" NAME_WE)
  set(FP_PRODUCT "${ARG_PRODUCT}")
  set(FP_DESCRIPTION "${ARG_DESCRIPTION}")

  set(rc "${CMAKE_CURRENT_BINARY_DIR}/${target}_version.rc")
  configure_file("${PROJECT_SOURCE_DIR}/cmake/version.rc.in" "${rc}" @ONLY)
  target_sources(${target} PRIVATE "${rc}")
endfunction()
