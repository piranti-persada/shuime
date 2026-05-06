cmake_minimum_required(VERSION 3.21)

project(shuime LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(shuime SHARED
    src/dllmain.cpp
    src/register.cpp
    src/common/guids.cpp
    src/engine/dictionary.cpp
    src/engine/pinyin.cpp
    src/engine/unicode.cpp
    src/ime/candidate_window.cpp
    src/ime/text_service.cpp
)

target_include_directories(shuime PRIVATE src)

target_compile_definitions(shuime PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

target_compile_options(shuime PRIVATE /utf-8)

target_link_libraries(shuime PRIVATE
    ole32
    oleaut32
    user32
    gdi32
    advapi32
    msctf
)

set_target_properties(shuime PROPERTIES
    OUTPUT_NAME "shuime"
)
