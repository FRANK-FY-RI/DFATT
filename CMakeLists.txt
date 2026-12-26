cmake_minimum_required(VERSION 3.16)
project(dfatt VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(dfatt_core STATIC
    src/flex_parser.cpp
    src/flex_adapter.cpp
    src/optimizer.cpp
    src/serializer.cpp
    src/dot_exporter.cpp
    src/scanner/extractor.c
)

target_include_directories(dfatt_core PUBLIC include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dfatt_core PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>
        $<$<COMPILE_LANGUAGE:C>:-Wall>
    )
endif()

add_executable(dfatt src/main.cpp)
target_link_libraries(dfatt PRIVATE dfatt_core)
# Vendored header-only CLI11 (BSD-3-Clause): third_party/CLI/CLI11.hpp
target_include_directories(dfatt SYSTEM PRIVATE third_party)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dfatt PRIVATE -Wall -Wextra)
endif()

include(GNUInstallDirs)
install(TARGETS dfatt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

option(DFATT_BUILD_TESTS "Build DFATT GoogleTest suite" ON)
if(DFATT_BUILD_TESTS)
    enable_testing()
    find_package(GTest REQUIRED)
    include(GoogleTest)

    add_executable(dfatt_tests
        tests/parser_test.cpp
        tests/optimizer_test.cpp
        tests/differential_test.cpp
        tests/serializer_dot_test.cpp
        tests/edge_cases_test.cpp
    )
    target_link_libraries(dfatt_tests PRIVATE dfatt_core GTest::gtest_main)
    target_compile_definitions(dfatt_tests PRIVATE
        DFATT_CLI_PATH="$<TARGET_FILE:dfatt>"
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(dfatt_tests PRIVATE -Wall -Wextra)
    endif()
    gtest_discover_tests(dfatt_tests)
endif()

option(DFATT_BUILD_BENCHMARKS "Build DFATT Google Benchmark suite" ON)
if(DFATT_BUILD_BENCHMARKS)
    find_package(benchmark REQUIRED)
    find_program(FLEX_EXECUTABLE flex REQUIRED)

    set(BENCH_CORPUS_OUT_DIR "${CMAKE_BINARY_DIR}/bench_corpus")
    file(MAKE_DIRECTORY "${BENCH_CORPUS_OUT_DIR}")

    file(GLOB BENCH_LEX_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/benchmarks/corpus/*.l")
    set(BENCH_GENERATED_C_FILES)
    foreach(lex_file IN LISTS BENCH_LEX_FILES)
        get_filename_component(stem "${lex_file}" NAME_WE)
        set(out_c "${BENCH_CORPUS_OUT_DIR}/${stem}.yy.c")
        add_custom_command(
            OUTPUT "${out_c}"
            COMMAND "${FLEX_EXECUTABLE}" -o "${out_c}" "${lex_file}"
            DEPENDS "${lex_file}"
            COMMENT "Generating benchmark Flex scanner ${stem}.yy.c"
            VERBATIM
        )
        list(APPEND BENCH_GENERATED_C_FILES "${out_c}")
    endforeach()

    add_custom_target(dfatt_bench_corpus DEPENDS ${BENCH_GENERATED_C_FILES})

    add_executable(dfatt_bench benchmarks/dfatt_bench.cpp)
    add_dependencies(dfatt_bench dfatt_bench_corpus)
    target_link_libraries(dfatt_bench PRIVATE dfatt_core benchmark::benchmark)
    target_compile_definitions(dfatt_bench PRIVATE
        DFATT_BENCH_CORPUS_DIR="${BENCH_CORPUS_OUT_DIR}"
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(dfatt_bench PRIVATE -Wall -Wextra)
    endif()
endif()
