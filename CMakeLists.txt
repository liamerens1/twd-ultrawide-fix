cmake_minimum_required(VERSION 3.20)
project(TWDUltrawideFix VERSION 1.0.0 LANGUAGES CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "WDC.exe is a 64-bit Windows game: configure with MSVC and -A x64.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Link the C++ runtime statically (/MT) so players don't need a VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_compile_options(/W4 /utf-8)
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

add_library(TWDUltrawideFix SHARED
    src/dllmain.cpp
    src/config.cpp
    src/log.cpp
    src/pattern_scan.cpp
)
target_compile_definitions(TWDUltrawideFix PRIVATE MOD_VERSION="${PROJECT_VERSION}")

# An .asi file is an ordinary DLL with a different extension.
set_target_properties(TWDUltrawideFix PROPERTIES PREFIX "" SUFFIX ".asi")

# Put the ini beside the .asi so the output folder holds both files to install.
add_custom_command(TARGET TWDUltrawideFix POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/dist/TWDUltrawideFix.ini"
        "$<TARGET_FILE_DIR:TWDUltrawideFix>"
)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
