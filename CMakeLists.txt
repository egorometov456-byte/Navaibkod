cmake_minimum_required(VERSION 3.22.1)
project(streetracing)

add_library(app-glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)

add_library(streetracing SHARED main.cpp)
target_include_directories(streetracing PRIVATE
    ${ANDROID_NDK}/sources/android/native_app_glue)

find_library(android-lib android)
find_library(log-lib log)
find_library(egl-lib EGL)
find_library(gles-lib GLESv2)

target_link_libraries(streetracing
    app-glue ${android-lib} ${log-lib} ${egl-lib} ${gles-lib})
