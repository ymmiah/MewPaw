cmake_minimum_required(VERSION 3.21)
project(mewpaw_desktop)
set(CMAKE_CXX_STANDARD 20)
# CEF distribution: -DCEF_ROOT=path, default ../../cef-spike/cef
# (the tree CI extracts; never committed).
# Normalise whatever the caller passed: Windows shells hand us
# backslash paths, and an unexpanded "$PWD/..." from PowerShell must
# not silently break FindCEF -- fall back to the in-repo tree then.
set(_CEF_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/../../cef-spike/cef")
if(DEFINED CEF_ROOT AND NOT "${CEF_ROOT}" STREQUAL "")
  file(TO_CMAKE_PATH "${CEF_ROOT}" CEF_ROOT)
  get_filename_component(CEF_ROOT "${CEF_ROOT}" ABSOLUTE
    BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
if(NOT IS_DIRECTORY "${CEF_ROOT}/cmake")
  if(IS_DIRECTORY "${_CEF_DEFAULT}/cmake")
    message(WARNING
      "CEF_ROOT '${CEF_ROOT}' has no cmake/FindCEF.cmake; "
      "using in-repo tree ${_CEF_DEFAULT}")
    set(CEF_ROOT "${_CEF_DEFAULT}")
  else()
    message(FATAL_ERROR
      "CEF_ROOT '${CEF_ROOT}' is not a CEF distribution "
      "(no cmake/FindCEF.cmake) and no in-repo tree at ${_CEF_DEFAULT}. "
      "Pass -DCEF_ROOT=/path/to/cef with forward slashes.")
  endif()
endif()
# FindCEF.cmake reads CEF_ROOT itself; make sure it sees the fixed value.
set(CEF_ROOT "${CEF_ROOT}" CACHE PATH "CEF binary distribution" FORCE)
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)
add_executable(mewpaw main.cc)
target_include_directories(mewpaw PRIVATE ${CEF_ROOT})
target_compile_definitions(mewpaw PRIVATE ${CEF_COMPILER_DEFINES})
target_compile_options(mewpaw PRIVATE ${CEF_COMPILER_FLAGS}
  $<$<CONFIG:Debug>:${CEF_COMPILER_FLAGS_DEBUG}>
  $<$<CONFIG:Release>:${CEF_COMPILER_FLAGS_RELEASE}>)
if(WIN32)
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_LIB_RELEASE} ${CEF_STANDARD_LIBS} winmm)
else()
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_BINARY_DIR}/libcef.so ${CEF_STANDARD_LIBS})
  set_target_properties(mewpaw PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
add_dependencies(mewpaw libcef_dll_wrapper)

# Branded shell + same logo + sounds beside the executable.
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/ui.html
    ${CMAKE_CURRENT_SOURCE_DIR}/start.html
    ${CMAKE_CURRENT_SOURCE_DIR}/logo.png
    ${CMAKE_CURRENT_SOURCE_DIR}/logo.webp
    $<TARGET_FILE_DIR:mewpaw>
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/mewpaw-launch.wav
    ${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/mewpaw-launch-long.wav
    ${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/mewpaw-security-alert.wav
    ${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/mewpaw-update-ready.wav
    $<TARGET_FILE_DIR:mewpaw>)
