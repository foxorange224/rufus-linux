cmake_minimum_required(VERSION 3.22)
project(rufus
    VERSION 1.0.3
    DESCRIPTION "Rufus - Create bootable USB drives (Linux port)"
    LANGUAGES CXX C
)

# Warnings are enabled for every target instead of relying on the compiler
# default, which hides almost everything. -Werror is deliberately not set: it
# turns a new compiler's warning into a broken build for everyone.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Single source of truth for the version: project(VERSION) above is the only
# place the number lives, and it is baked into a header that main.cpp uses for
# both `--version` and QApplication::setApplicationVersion().
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/RufusVersion.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/RufusVersion.h
    @ONLY
)

include(GNUInstallDirs)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Concurrent LinguistTools)

option(RUFUS_BUILD_TESTS "Build smoke/integration tests (require root + a loop device)" OFF)
if(RUFUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

add_subdirectory(src)
