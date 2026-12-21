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
    #shared
    src/shared/error.h
    src/shared/error_log.h
    src/shared/logging.h
    src/shared/logging.cpp

    #utils
    src/utils/formatting.h
    src/utils/location_format_helper.h
    src/utils/string_helpers.h
    src/utils/string_helpers.cpp
    src/utils/trace.h

    #debug_engine/gdb
    src/debug_engine/gdb/gdb_handler.h
    src/debug_engine/gdb/gdb_handler.cpp
    src/debug_engine/gdb/mi_records.h
    src/debug_engine/gdb/mi_records.cpp
    src/debug_engine/gdb/mi_record_parser.h
    src/debug_engine/gdb/mi_record_parser.cpp
    src/debug_engine/gdb/variable_nodes.h
    src/debug_engine/gdb/variable_nodes.cpp
    src/debug_engine/gdb/stop_event.h
    src/debug_engine/gdb/stop_event.cpp
    src/debug_engine/gdb/frame_symbols.h
    src/debug_engine/gdb/frame_symbols.cpp
    src/debug_engine/gdb/frame_symbols_printing.h
    src/debug_engine/gdb/frame_symbols_printing.cpp

    #debug_engine/state
    src/debug_engine/state/gdb_interface.h
    src/debug_engine/state/gdb_interface.cpp
    src/debug_engine/state/handler.h
    src/debug_engine/state/handler.cpp
    src/debug_engine/state/frame_handler.h
    src/debug_engine/state/frame_handler.cpp
    src/debug_engine/state/var_tracker.h
    src/debug_engine/state/var_tracker.cpp
)

target_include_directories(motiondbg_core PUBLIC src)
target_compile_features(motiondbg_core PUBLIC cxx_std_23)
target_compile_options(motiondbg_core PRIVATE ${MOTIONDBG_WARNINGS})
target_compile_definitions(motiondbg_core PUBLIC 
    MDBG_LOG_DIR="${CMAKE_SOURCE_DIR}/logs"
)


add_executable(motiondbg src/main.cpp)
target_link_libraries(motiondbg PRIVATE motiondbg_core)
target_compile_options(motiondbg PRIVATE ${MOTIONDBG_WARNINGS})

# UNIT TESTING

enable_testing()
find_package(GTest REQUIRED)

add_executable(unit_tests
    tests/utils/string_helpers_test.cpp
    tests/debug_engine/mi3_parsing/record_test.cpp
    tests/debug_engine/mi3_parsing/record_parser_tests.cpp
    #tests/debug_engine/gdb/variable_nodes_test.cpp
    #tests/debug_engine/gdb/stop_event_test.cpp
    tests/debug_engine/gdb/frame_symbols_test.cpp
    tests/debug_engine/gdb/test_helpers.h
)
target_link_libraries(unit_tests PRIVATE motiondbg_core GTest::gtest_main)
target_compile_options(unit_tests PRIVATE ${MOTIONDBG_WARNINGS})
target_compile_definitions(unit_tests PRIVATE
    MILINES_PATH="${CMAKE_SOURCE_DIR}/tests/debug_engine/mi3_parsing/milines.txt"
)

include(GoogleTest)
gtest_discover_tests(unit_tests)
