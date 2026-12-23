cmake_minimum_required(VERSION 3.16)
project(dfatt VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(dfatt
    engine/src/main.cpp
    engine/src/flex_parser.cpp
    engine/src/flex_adapter.cpp
    engine/src/optimizer.cpp
    engine/src/serializer.cpp
    engine/src/dot_exporter.cpp
    engine/src/scanner/extractor.c
)

target_include_directories(dfatt PRIVATE engine/include)
# Vendored header-only CLI11 (BSD-3-Clause): third_party/CLI/CLI11.hpp
target_include_directories(dfatt SYSTEM PRIVATE third_party)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dfatt PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>
        $<$<COMPILE_LANGUAGE:C>:-Wall>
    )
endif()

include(GNUInstallDirs)
install(TARGETS dfatt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
