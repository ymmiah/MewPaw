cmake_minimum_required(VERSION 3.22)
project(mewpaw_dl_core_android)
# The one shared PAW-03 core, compiled for Android via the NDK so
# pause/resume decisions match desktop and iOS exactly.
add_library(mewpaw_dl_core SHARED dl_jni.cc)
target_include_directories(mewpaw_dl_core PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../core/downloader)
target_compile_features(mewpaw_dl_core PRIVATE cxx_std_17)
find_library(log-lib log)
target_link_libraries(mewpaw_dl_core ${log-lib})
