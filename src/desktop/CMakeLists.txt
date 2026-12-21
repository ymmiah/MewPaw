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
# Audited crypto library (ISC licence), pinned + hash-checked, built
# static from source so every platform gets identical Argon2id /
# XChaCha20-Poly1305 / Ed25519. Never hand-roll crypto.
include(FetchContent)
FetchContent_Declare(mewpaw_crypto
  URL https://download.libsodium.org/libsodium/releases/libsodium-1.0.22.tar.gz
  URL_HASH SHA256=adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349)
FetchContent_GetProperties(mewpaw_crypto)
if(NOT mewpaw_crypto_POPULATED)
  FetchContent_Populate(mewpaw_crypto)
endif()
set(_sod "${mewpaw_crypto_SOURCE_DIR}/src/libsodium")
file(GLOB_RECURSE _sod_src "${_sod}/*.c")
# Generated version header (values from the pinned release).
set(_sod_gen "${CMAKE_CURRENT_BINARY_DIR}/sodium-gen/sodium")
file(MAKE_DIRECTORY "${_sod_gen}")
file(READ "${_sod}/include/sodium/version.h.in" _vh)
string(REPLACE "@VERSION@" "1.0.22" _vh "${_vh}")
string(REPLACE "@SODIUM_LIBRARY_VERSION_MAJOR@" "26" _vh "${_vh}")
string(REPLACE "@SODIUM_LIBRARY_VERSION_MINOR@" "3" _vh "${_vh}")
string(REPLACE "@SODIUM_LIBRARY_MINIMAL_DEF@" "" _vh "${_vh}")
file(WRITE "${_sod_gen}/version.h" "${_vh}")
add_library(mewpaw_crypto_lib STATIC ${_sod_src})
target_include_directories(mewpaw_crypto_lib PUBLIC
  "${CMAKE_CURRENT_BINARY_DIR}/sodium-gen" "${_sod}/include"
  "${_sod}/include/sodium" "${CMAKE_CURRENT_BINARY_DIR}/sodium-gen/sodium")
target_compile_definitions(mewpaw_crypto_lib PUBLIC SODIUM_STATIC)
if(MSVC)
  target_compile_definitions(mewpaw_crypto_lib PRIVATE
    _CRT_SECURE_NO_WARNINGS CONFIGURED=1)
  target_compile_options(mewpaw_crypto_lib PRIVATE /w)
else()
  target_compile_definitions(mewpaw_crypto_lib PRIVATE CONFIGURED=1
    HAVE_STDINT_H HAVE_SYS_MMAN_H HAVE_MMAP HAVE_MPROTECT HAVE_MADVISE
    HAVE_POSIX_MEMALIGN HAVE_CLOCK_GETTIME HAVE_RAISE HAVE_NANOSLEEP
    HAVE_PTHREAD HAVE_WEAK_SYMBOLS HAVE_GCC_MEMORY_FENCES HAVE_TI_MODE
    HAVE_SYS_PARAM_H)
  if(APPLE)
    target_compile_definitions(mewpaw_crypto_lib PRIVATE
      HAVE_ARC4RANDOM HAVE_ARC4RANDOM_BUF)
  else()
    target_compile_definitions(mewpaw_crypto_lib PRIVATE
      HAVE_SYS_RANDOM_H HAVE_GETRANDOM)
  endif()
  target_compile_options(mewpaw_crypto_lib PRIVATE -w -O2)
endif()
find_package(Threads REQUIRED)
target_link_libraries(mewpaw_crypto_lib PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(mewpaw_crypto_lib PUBLIC advapi32)
endif()
# PAW-03 shared download core: one portable C++17 library linked by
# the desktop shell (Android via NDK/JNI, iOS as static code).
add_library(mewpaw_dl_core INTERFACE)
target_include_directories(mewpaw_dl_core INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/downloader)
target_compile_features(mewpaw_dl_core INTERFACE cxx_std_17)
add_executable(mewpaw main.cc)
target_link_libraries(mewpaw mewpaw_crypto_lib mewpaw_dl_core)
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
    ${CEF_STANDARD_LIBS}
    "-framework SystemConfiguration")
  set_target_properties(mewpaw PROPERTIES
    BUILD_RPATH "@executable_path/../Frameworks"
    INSTALL_RPATH "@executable_path/../Frameworks"
    MACOSX_RPATH TRUE)
elseif(WIN32)
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_LIB_RELEASE} ${CEF_STANDARD_LIBS} winmm ws2_32 iphlpapi)
  # Production process sandbox: link the engine sandbox library so
  # renderer processes run restricted. Without it the app fails
  # closed at startup (labelled) rather than running unsandboxed.
  find_library(MEWPAW_CEF_SANDBOX_LIB cef_sandbox
    PATHS "${CEF_BINARY_DIR_RELEASE}" "${CEF_ROOT}/Release"
          "${CEF_BINARY_DIR}" NO_DEFAULT_PATH)
  if(MEWPAW_CEF_SANDBOX_LIB)
    target_link_libraries(mewpaw "${MEWPAW_CEF_SANDBOX_LIB}" delayimp)
    target_compile_definitions(mewpaw PRIVATE MEWPAW_CEF_SANDBOX)
    set_target_properties(mewpaw PROPERTIES
      LINK_FLAGS "/DELAYLOAD:libcef.dll")
    message(STATUS "MewPaw: Windows process sandbox library linked")
  else()
    message(WARNING
      "MewPaw: cef_sandbox.lib not found; build will fail closed "
      "at startup unless MEWPAW_ALLOW_NO_SANDBOX=1 (development).")
  endif()
else()
  target_link_libraries(mewpaw libcef_dll_wrapper ${CEF_BINARY_DIR}/libcef.so ${CEF_STANDARD_LIBS})
  set_target_properties(mewpaw PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
add_dependencies(mewpaw libcef_dll_wrapper)

if(APPLE)
  # Helper executable for the sandboxed helper app bundles staged by
  # the macOS workflow (Renderer/GPU/Plugin/Alerts variants are copies
  # of this binary in their own bundles, per engine convention).
  add_executable(mewpaw_helper helper_main.cc)
  set_target_properties(mewpaw_helper PROPERTIES
    OUTPUT_NAME "MewPaw Helper"
    BUILD_RPATH "@executable_path/../../../.."
    INSTALL_RPATH "@executable_path/../../../.."
    MACOSX_RPATH TRUE)
  target_include_directories(mewpaw_helper PRIVATE ${CEF_ROOT})
  target_compile_definitions(mewpaw_helper PRIVATE ${CEF_COMPILER_DEFINES})
  target_compile_options(mewpaw_helper PRIVATE ${CEF_COMPILER_FLAGS}
    $<$<CONFIG:Debug>:${CEF_COMPILER_FLAGS_DEBUG}>
    $<$<CONFIG:Release>:${CEF_COMPILER_FLAGS_RELEASE}>)
  target_link_libraries(mewpaw_helper libcef_dll_wrapper
    "${CEF_BINARY_DIR_RELEASE}/Chromium Embedded Framework.framework/Chromium Embedded Framework"
    ${CEF_STANDARD_LIBS})
  add_dependencies(mewpaw_helper libcef_dll_wrapper)
endif()

if(UNIX AND NOT APPLE)
  # Linux sandbox helper beside the executable. Installed packages
  # should own it as root with mode 4755; extracted archives fall
  # back to the user-namespace sandbox (still sandboxed, labelled).
  if(EXISTS "${CEF_BINARY_DIR}/chrome-sandbox")
    add_custom_command(TARGET mewpaw POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CEF_BINARY_DIR}/chrome-sandbox" $<TARGET_FILE_DIR:mewpaw>
      COMMENT "Copying Linux sandbox helper beside the executable")
  else()
    message(WARNING
      "MewPaw: chrome-sandbox not in CEF tree; Linux build will "
      "fail closed at startup without it.")
  endif()
endif()

# Branded shell beside the executable. ui.html/start.html are text and
# always in the repo, so those copies stay required.
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/ui.html
    ${CMAKE_CURRENT_SOURCE_DIR}/ui.js
    ${CMAKE_CURRENT_SOURCE_DIR}/i18n.js
    ${CMAKE_CURRENT_SOURCE_DIR}/settings.html
    ${CMAKE_CURRENT_SOURCE_DIR}/settings.js
    ${CMAKE_CURRENT_SOURCE_DIR}/settings.css
    ${CMAKE_CURRENT_SOURCE_DIR}/start.html
    ${CMAKE_CURRENT_SOURCE_DIR}/interstitial.html
    ${CMAKE_CURRENT_SOURCE_DIR}/agent-demo.html
    ${CMAKE_CURRENT_SOURCE_DIR}/fingerprint-test.html
    ${CMAKE_CURRENT_SOURCE_DIR}/leak-test.html
    $<TARGET_FILE_DIR:mewpaw>)
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/sample-extensions
    $<TARGET_FILE_DIR:mewpaw>/sample-extensions
  COMMENT "Copying sample extensions beside the executable")
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/icons
    $<TARGET_FILE_DIR:mewpaw>/icons
  COMMENT "Copying MewPaw bespoke SVG icon pack beside the executable")
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/locales
    $<TARGET_FILE_DIR:mewpaw>/locales
  COMMENT "Copying MewPaw locales beside the executable")
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_CURRENT_SOURCE_DIR}/themes
    $<TARGET_FILE_DIR:mewpaw>/themes
  COMMENT "Copying MewPaw luxury themes beside the executable")
add_custom_command(TARGET mewpaw POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory
    $<TARGET_FILE_DIR:mewpaw>/lists
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/lists/pawshield-list.txt
    ${CMAKE_CURRENT_SOURCE_DIR}/lists/pawshield-starter.txt
    $<TARGET_FILE_DIR:mewpaw>/lists/
  COMMENT "Copying PawShield starter filter list")

# Logo + sounds are binary assets uploaded separately, so a fresh
# checkout may not have them under src/desktop yet. They are optional:
# copy what exists, warn about the rest, and never fail the build for a
# missing optional asset (the app already tolerates their absence).
set(_MEWPAW_OPTIONAL_ASSETS "")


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
foreach(_sound mewpaw-launch.wav update.webm mewpaw-launch-long.wav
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

# PAW-06 ctest gate: every C++ unit suite runs on every PR
# (Ubuntu/macOS/Windows build workflows call ctest). PAW-03
# download-core HTTP E2E (206/200/ETag/drop/expired/crash/SHA-256)
# is registered below too.
enable_testing()
foreach(_t agent containers downloads extensions fingerprint library
           pawshield_core perf pro_security report sandbox search security uninstall vault)
  add_executable(${_t}_test tests/${_t}_test.cc)
  target_link_libraries(${_t}_test mewpaw_crypto_lib mewpaw_dl_core)
  if(WIN32)
    target_link_libraries(${_t}_test ws2_32)
  endif()
  add_test(NAME ${_t} COMMAND ${_t}_test)
endforeach()
add_executable(dl_core_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/downloader/tests/dl_core_test.cc)
target_link_libraries(dl_core_test mewpaw_dl_core)
if(WIN32)
  target_link_libraries(dl_core_test ws2_32)
endif()
add_test(NAME dl_core_unit COMMAND dl_core_test --unit ${CMAKE_CURRENT_BINARY_DIR})
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME dl_core_http
    COMMAND Python3::Interpreter
      ${CMAKE_CURRENT_SOURCE_DIR}/../core/downloader/tests/dl_core_http_test.py)
endif()

# PAW-05 security-core tests in ctest: PSL referrer, CIDR edges,
# per-tab isolation, permission state, HTTPS fallback, DoH and
# switch hardening (pure header, no CEF needed).
add_executable(security_core_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/security/tests/security_core_test.cc)
add_test(NAME security_core COMMAND security_core_test)

# PAW-13 Phase 1: isolated IPC helpers, exact shell URL / file://
# containment, and download redirect host validation.
add_executable(paw13_test tests/paw13_test.cc)
if(WIN32)
  target_link_libraries(paw13_test ws2_32)
endif()
add_test(NAME paw13 COMMAND paw13_test)

# PAW-14 Phase 2: disk-thread truncation FIFO, per-tab prompts,
# crash-safe AtomicWriteFile, monotonic download progress.
add_executable(paw14_test tests/paw14_test.cc)
target_link_libraries(paw14_test mewpaw_dl_core Threads::Threads)
if(WIN32)
  target_link_libraries(paw14_test ws2_32)
endif()
add_test(NAME paw14 COMMAND paw14_test ${CMAKE_CURRENT_BINARY_DIR})

# PAW-15 Phase 3: strict DoH mode, exact fingerprint-test path,
# extracted shell codec / asset-path helpers.
add_executable(paw15_test tests/paw15_test.cc)
add_test(NAME paw15 COMMAND paw15_test)

# PAW-16 Phase 4A: exact settings path, mewpaw://settings routing,
# bundled locale-code allowlist.
add_executable(paw16_test tests/paw16_test.cc)
add_test(NAME paw16 COMMAND paw16_test)

# PAW-09 accessibility + Smart Listen core tests in ctest
# (20-point prefs/presets, WCAG contrast, flash guard, exclude
# chips, overview, language detect, TTS engine guidance).
add_executable(accessibility_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/tts/tests/accessibility_test.cc)
add_test(NAME accessibility COMMAND accessibility_test)

# PAW-11 student + daily-driver core tests in ctest (citations,
# bibliography, study lock, vault search, table copier, draft
# recovery, PawDrop PIN, migration count, sync blob).
add_executable(student_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/student/tests/student_test.cc)
add_test(NAME student COMMAND student_test)
# PAW-10 document + print studio core tests in ctest
add_executable(document_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/document/tests/document_test.cc)
add_test(NAME document COMMAND document_test)

# PAW-12 developer suite + doctor + zero-trace uninstaller core tests
add_executable(developer_test
  ${CMAKE_CURRENT_SOURCE_DIR}/../core/developer/tests/developer_test.cc)
add_test(NAME developer COMMAND developer_test)

# MAP agent-language tests in ctest (typed intents, encrypted serious
# payloads, owner-audit rendering, session pairing/revoke).
add_executable(map_test ${CMAKE_CURRENT_SOURCE_DIR}/../map/tests/map_test.cc)
target_link_libraries(map_test mewpaw_crypto_lib)
add_test(NAME map COMMAND map_test)
add_executable(map_session_test ${CMAKE_CURRENT_SOURCE_DIR}/../map/tests/session_test.cc)
target_link_libraries(map_session_test mewpaw_crypto_lib)
if(WIN32)
  # session.h uses Winsock (accept/send/recv/WSAStartup) directly.
  target_link_libraries(map_session_test ws2_32)
endif()
add_test(NAME map_session COMMAND map_session_test)
