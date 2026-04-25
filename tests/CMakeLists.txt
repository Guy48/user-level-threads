add_executable(uthreads_tests
    uthreads_tests.cpp
)

target_compile_options(uthreads_tests PRIVATE -Wall -Wextra -Wpedantic)

target_link_libraries(uthreads_tests PRIVATE uthreads)

add_test(NAME uthreads_tests COMMAND uthreads_tests)
