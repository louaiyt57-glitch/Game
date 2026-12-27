cmake_minimum_required(VERSION 3.10)
project(breakerrun CXX C)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(APP_GLUE_DIR ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(native_app_glue STATIC ${APP_GLUE_DIR}/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${APP_GLUE_DIR})

set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(breakerrun SHARED main.cpp game.cpp)
target_compile_options(breakerrun PRIVATE -O2 -Wall -fno-math-errno)
target_link_libraries(breakerrun native_app_glue android log dl EGL GLESv2 OpenSLES)
