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
