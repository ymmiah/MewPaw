cmake_minimum_required(VERSION 3.21)
project(mewpaw_cef_spike)
set(CMAKE_CXX_STANDARD 20)
# CEF binary distribution extracted at cef-spike/cef (downloaded by CI
# from official cef-builds, hash-checked; never committed).
set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cef")
list(APPEND CMAKE_MODULE_PATH "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)
add_executable(mewpaw_cef_spike main.cc)
target_include_directories(mewpaw_cef_spike PRIVATE ${CEF_ROOT})
target_compile_definitions(mewpaw_cef_spike PRIVATE ${CEF_COMPILER_DEFINES})
target_compile_options(mewpaw_cef_spike PRIVATE ${CEF_COMPILER_FLAGS}
  $<$<CONFIG:Debug>:${CEF_COMPILER_FLAGS_DEBUG}>
  $<$<CONFIG:Release>:${CEF_COMPILER_FLAGS_RELEASE}>)
if(WIN32)
  target_link_libraries(mewpaw_cef_spike libcef_dll_wrapper
    ${CEF_LIB_RELEASE} ${CEF_STANDARD_LIBS})
else()
  target_link_libraries(mewpaw_cef_spike libcef_dll_wrapper
    ${CEF_BINARY_DIR}/libcef.so ${CEF_STANDARD_LIBS})
  set_target_properties(mewpaw_cef_spike PROPERTIES
    BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
add_dependencies(mewpaw_cef_spike libcef_dll_wrapper)
