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
if(APPLE)
  # macOS CEF ships as a framework, not libcef.so (the Linux branch
  # below); linking libcef.so here was the macOS build #1 failure.
  target_link_libraries(mewpaw libcef_dll_wrapper
    "${CEF_BINARY_DIR_RELEASE}/Chromium Embedded Framework.framework/Chromium Embedded Framework"
    ${CEF_STANDARD_LIBS})
  set_target_properties(mewpaw PROPERTIES
    BUILD_RPATH "@executable_path/../Frameworks"
    INSTALL_RPATH "@executable_path/../Frameworks"
    MACOSX_RPATH TRUE)
elseif(WIN32)
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_LIB_RELEASE} ${CEF_STANDARD_LIBS} winmm)
else()
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_BINARY_DIR}/libcef.so ${CEF_STANDARD_LIBS})
  set_target_properties(mewpaw PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
add_dependencies(mewpaw libcef_dll_wrapper)

# Branded shell beside the executable. ui.html/start.html are text and
# always in the repo, so those copies stay required.
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/ui.html
    ${CMAKE_CURRENT_SOURCE_DIR}/start.html
    ${CMAKE_CURRENT_SOURCE_DIR}/interstitial.html
    $<TARGET_FILE_DIR:mewpaw>)
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory
    $<TARGET_FILE_DIR:mewpaw>/lists
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/lists/pawshield-starter.txt
    $<TARGET_FILE_DIR:mewpaw>/lists/
  COMMENT "Copying PawShield starter filter list")

# Logo + sounds are binary assets uploaded separately, so a fresh
# checkout may not have them under src/desktop yet. They are optional:
# copy what exists, warn about the rest, and never fail the build for a
# missing optional asset (the app already tolerates their absence).
set(_MEWPAW_OPTIONAL_ASSETS "")

# logo.webp: prefer a copy beside the sources, else the canonical
# branding asset in app/assets (present in the repo).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/logo.webp")
  list(APPEND _MEWPAW_OPTIONAL_ASSETS
    "${CMAKE_CURRENT_SOURCE_DIR}/logo.webp")
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/logo.webp")
  list(APPEND _MEWPAW_OPTIONAL_ASSETS
    "${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/logo.webp")
else()
  message(WARNING
    "MewPaw: logo.webp not found in src/desktop or app/assets; "
    "building without it.")
endif()

# logo.png (window icon): copy only if it exists; never generate or
# require it here.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/logo.png")
  list(APPEND _MEWPAW_OPTIONAL_ASSETS
    "${CMAKE_CURRENT_SOURCE_DIR}/logo.png")
else()
  message(WARNING
    "MewPaw: src/desktop/logo.png not present; "
    "building without the window icon.")
endif()

# Sounds: same rule, each checked on its own.
foreach(_sound mewpaw-launch.wav mewpaw-launch-long.wav
               mewpaw-security-alert.wav mewpaw-update-ready.wav)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/${_sound}")
    list(APPEND _MEWPAW_OPTIONAL_ASSETS
      "${CMAKE_CURRENT_SOURCE_DIR}/../../app/assets/${_sound}")
  else()
    message(WARNING
      "MewPaw: app/assets/${_sound} not present; building without it.")
  endif()
endforeach()

if(_MEWPAW_OPTIONAL_ASSETS)
  add_custom_command(TARGET mewpaw POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      ${_MEWPAW_OPTIONAL_ASSETS}
      $<TARGET_FILE_DIR:mewpaw>
    COMMENT "Copying MewPaw logo/sounds beside the executable")
endif()
