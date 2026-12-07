cmake_minimum_required(VERSION 3.25)
project(motiondbg VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(MOTIONDBG_WARNINGS
    $<$<CXX_COMPILER_ID:GNU,Clang>:
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual>
)



add_library(motiondbg_core STATIC)

target_sources(motiondbg_core PRIVATE
    #utils
    src/utils/string_helpers.h
    src/utils/string_helpers.cpp
    src/utils/trace.h

    #debug_engine/gdb
    src/debug_engine/gdb/callback_commands.h
    src/debug_engine/gdb/callback_commands.cpp
    src/debug_engine/gdb/gdb_handler.h
    src/debug_engine/gdb/gdb_handler.cpp
    src/debug_engine/gdb/gdb_interface.h
    src/debug_engine/gdb/gdb_interface.cpp

    #debug_engine/mi3_parsing
    src/debug_engine/mi3_parsing/record.h
    src/debug_engine/mi3_parsing/record.cpp
    src/debug_engine/mi3_parsing/key_value.h
    src/debug_engine/mi3_parsing/key_value.cpp
    src/debug_engine/mi3_parsing/key_value_print.h
    src/debug_engine/mi3_parsing/key_value_print.cpp
    src/debug_engine/mi3_parsing/record_parser.h
    src/debug_engine/mi3_parsing/record_parser.cpp
    src/debug_engine/mi3_parsing/kv_node.h
    src/debug_engine/mi3_parsing/kv_node.cpp

    #debug_engine/program_state
    src/debug_engine/program_state/stack.h
    src/debug_engine/program_state/stack.cpp
    src/debug_engine/program_state/program_state_tracker.h
    src/debug_engine/program_state/program_state_tracker.cpp
)

target_include_directories(motiondbg_core PUBLIC src)
target_compile_features(motiondbg_core PUBLIC cxx_std_23)
target_compile_options(motiondbg_core PRIVATE ${MOTIONDBG_WARNINGS})



add_executable(motiondbg src/main.cpp)
target_link_libraries(motiondbg PRIVATE motiondbg_core)
target_compile_options(motiondbg PRIVATE ${MOTIONDBG_WARNINGS})


# UNIT TESTING

enable_testing()
find_package(GTest REQUIRED)

add_executable(unit_tests
    tests/utils/string_helpers_test.cpp
    tests/debug_engine/mi3_parsing/record_test.cpp
    tests/debug_engine/mi3_parsing/key_value_test.cpp
    tests/debug_engine/mi3_parsing/record_parser_tests.cpp
)
target_link_libraries(unit_tests PRIVATE motiondbg_core GTest::gtest_main)
target_compile_options(unit_tests PRIVATE ${MOTIONDBG_WARNINGS})
target_compile_definitions(unit_tests PRIVATE
    MILINES_PATH="${CMAKE_SOURCE_DIR}/tests/debug_engine/mi3_parsing/milines.txt"
)

include(GoogleTest)
gtest_discover_tests(unit_tests)
