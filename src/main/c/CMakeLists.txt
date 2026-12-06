cmake_minimum_required(VERSION 3.15)
project(xsmcore)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

enable_language(CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(DEBUG_TIMINGS "Enable debug timings" OFF)
if(DEBUG_TIMINGS)
    add_compile_definitions(DEBUG_TIMINGS)
endif()

set(CMAKE_CXX_FLAGS_RELEASE "-O3")
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O0 -g")
set(CMAKE_CXX_FLAGS_MINSIZEREL "-O0 -g")

add_subdirectory(cubiomes)

target_compile_options(objects PRIVATE -w)

# module sources
file(GLOB_RECURSE XSM_APIS_SOURCES
    xsm/apis/*.h
    xsm/apis/*.c
    xsm/apis/*.cpp
)

file(GLOB_RECURSE XSM_TEST_SOURCES
    xsm/test/*.h
    xsm/test/*.c
    xsm/test/*.cpp
)

file(GLOB_RECURSE XSM_SANDBOX_SOURCES
    xsm/sandbox/*.h
    xsm/sandbox/*.c
    xsm/sandbox/*.cpp
)

file(GLOB_RECURSE XSM_PRETOOLS_SOURCES
    xsm/pretools/*.h
    xsm/pretools/*.c
    xsm/pretools/*.cpp
)

# xsmcore
add_library(xsmcore SHARED ${XSM_APIS_SOURCES})
target_link_libraries(xsmcore PRIVATE cubiomes_static)
target_include_directories(xsmcore PRIVATE cubiomes)
# vendored JNI 头 (GPLv2+Classpath exception, 平台由 jni/jni_md.h shim 分发) ——
# 仅 jni.cpp 使用；不链接 libjvm，符号由 JVM 在 dlopen 后 dlsym 解析。
# JNI 导出符号由 JVM 在 dlopen 后 dlsym 解析，全部 MC 线共用同一套 native。
target_include_directories(xsmcore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/jni)

if (WIN32)
    set_target_properties(xsmcore PROPERTIES PREFIX "")
    target_link_options(xsmcore PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# Release 产物 strip 符号表/调试段：Android NDK 的 Release 默认带 -g（为 ndk-stack
# 符号化），会把 .so 从 ~2.4 MiB 膨胀到 ~5.5 MiB；其余平台也残留 .symtab。
# -s 由链接器驱动处理（GCC/Clang/MinGW/Apple ld 均支持），动态导出符号（.dynsym）
# 保留，JNI 的 Java_* 与 xsmtest 链接不受影响。
if (CMAKE_BUILD_TYPE STREQUAL "Release")
    target_link_options(xsmcore PRIVATE -s)
endif()

# xsmtest
add_executable(xsmtest ${XSM_TEST_SOURCES})
target_include_directories(xsmtest PRIVATE cubiomes xsm/test)
target_link_libraries(xsmtest PRIVATE xsmcore cubiomes_static)

# xsmsandbox
add_executable(xsmsandbox ${XSM_SANDBOX_SOURCES})
target_include_directories(xsmsandbox PRIVATE cubiomes)
target_link_libraries(xsmsandbox PRIVATE xsmcore cubiomes_static)

# xsmpretools
add_executable(xsmpretools ${XSM_PRETOOLS_SOURCES})
target_include_directories(xsmpretools PRIVATE cubiomes)
target_link_libraries(xsmpretools PRIVATE xsmcore cubiomes_static)
