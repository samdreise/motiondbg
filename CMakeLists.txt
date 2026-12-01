cmake_minimum_required(VERSION 3.25)
project(motiondbg VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


add_executable(motiondbg)

target_sources(motiondbg PRIVATE
    src/main.cpp

    #utils
    src/utils/string_helpers.h
    src/utils/string_helpers.cpp
    src/utils/trace.h

    #debug_engine
    src/debug_engine/gdb_handler.h
    src/debug_engine/gdb_handler.cpp
    src/debug_engine/gdb_interface.h
    src/debug_engine/gdb_interface.cpp
    src/debug_engine/stack.h
    src/debug_engine/stack.cpp

    #mi3_parsing
    src/debug_engine/mi3_parsing/record.h
    src/debug_engine/mi3_parsing/record.cpp
    src/debug_engine/mi3_parsing/key_value.h
    src/debug_engine/mi3_parsing/key_value.cpp
    src/debug_engine/mi3_parsing/key_value_print.h
    src/debug_engine/mi3_parsing/key_value_print.cpp

)


target_include_directories(motiondbg PRIVATE src)
target_compile_features(motiondbg PRIVATE cxx_std_23)

target_compile_options(motiondbg PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual>
)
