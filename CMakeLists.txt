cmake_minimum_required(VERSION 3.16)

project(uthreads VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

add_library(uthreads STATIC
    src/uthreads.cpp
)

target_include_directories(uthreads
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(uthreads PRIVATE -Wall -Wextra -Wpedantic)

target_compile_definitions(uthreads PRIVATE _GNU_SOURCE)

add_executable(demo_itimer demos/demo_itimer.c)
add_executable(demo_jmp demos/demo_jmp.c)
add_executable(demo_singInt_handler demos/demo_singInt_handler.c)

foreach(target demo_itimer demo_jmp demo_singInt_handler)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
endforeach()

set_target_properties(uthreads demo_itimer demo_jmp demo_singInt_handler
    PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

option(UTHREADS_BUILD_TESTS "Build the test executable" ON)

if (UTHREADS_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
