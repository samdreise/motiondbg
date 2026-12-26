cmake_minimum_required(VERSION 3.25)
project(motiondbg VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(MOTIONDBG_WARNINGS
    $<$<CXX_COMPILER_ID:GNU,Clang>:
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual>
)

# UI
find_package(SDL3 REQUIRED CONFIG)
find_package(OpenGL REQUIRED)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL3::SDL3 OpenGL::GL)
target_compile_features(imgui PUBLIC cxx_std_23)




add_library(motiondbg_core STATIC)

target_sources(motiondbg_core PRIVATE
    #utils
    src/mdbg/utils/string_helpers.h
    src/mdbg/utils/string_helpers.cpp
    src/mdbg/utils/trace.h

    #format
    src/mdbg/format/formatting.h
    src/mdbg/format/location_format.h
    src/mdbg/format/error/error.h
    src/mdbg/format/error/error_log.h
    src/mdbg/format/logging/logging.h
    src/mdbg/format/logging/logging.cpp
    src/mdbg/format/printers/print_objects.h
    src/mdbg/format/printers/print_objects.cpp

    #mi
    src/mdbg/mi/records.h
    src/mdbg/mi/records.cpp
    src/mdbg/mi/parser.h
    src/mdbg/mi/parser.cpp

    #bridge
    src/mdbg/bridge/gdb_bridge.h
    src/mdbg/bridge/gdb_bridge.cpp
    src/mdbg/interface.h
    src/mdbg/interface.cpp
    src/mdbg/session/handler.h
    src/mdbg/session/handler.cpp

    #state
    src/mdbg/state/frame.h
    src/mdbg/state/frame.cpp
    src/mdbg/state/variable.h
    src/mdbg/state/variable.cpp
    src/mdbg/state/stop_event.h
    src/mdbg/state/stop_event.cpp

    #session
    #src/mdbg/session/frame_tracker.h
    #src/mdbg/session/frame_tracker.cpp
    src/mdbg/session/var_tracker.h
    src/mdbg/session/var_tracker.cpp
)

target_include_directories(motiondbg_core PUBLIC src)
target_compile_features(motiondbg_core PUBLIC cxx_std_23)
target_compile_options(motiondbg_core PRIVATE ${MOTIONDBG_WARNINGS})
target_compile_definitions(motiondbg_core PUBLIC 
    MDBG_LOG_DIR="${CMAKE_SOURCE_DIR}/logs"
    MDBG_PY_DIR="${CMAKE_SOURCE_DIR}/src/mdbg/py"
)


add_executable(motiondbg src/main.cpp)
target_link_libraries(motiondbg PRIVATE motiondbg_core imgui)
target_compile_options(motiondbg PRIVATE ${MOTIONDBG_WARNINGS})

# UNIT TESTING

enable_testing()
find_package(GTest REQUIRED)

add_executable(unit_tests
    tests/utils/string_helpers_test.cpp
    tests/mi/records_test.cpp
    tests/mi/parser_test.cpp
    tests/state/variable_test.cpp
    tests/state/stop_event_test.cpp
    tests/state/frame_test.cpp
    tests/support/helpers.h
)
target_include_directories(unit_tests PRIVATE tests)
target_link_libraries(unit_tests PRIVATE motiondbg_core GTest::gtest_main)
target_compile_options(unit_tests PRIVATE ${MOTIONDBG_WARNINGS})
target_compile_definitions(unit_tests PRIVATE
    MILINES_PATH="${CMAKE_SOURCE_DIR}/tests/mi/milines.txt"
)

include(GoogleTest)
gtest_discover_tests(unit_tests)
