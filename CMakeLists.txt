cmake_minimum_required(VERSION 3.16)
project(chess-verse VERSION 0.1.0 LANGUAGES CXX)

# ============================================================================
# Build Configuration
# ============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimize by default (multi-config generators choose with --config instead)
get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT IS_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Compiler warnings
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

# ============================================================================
# Source Files
# ============================================================================
set(CHESS_VERSE_SOURCES
    src/core/board/bitboard.cpp
    src/core/board/board.cpp
    src/core/pieces/attacks.cpp
    src/core/move/movegen.cpp
    src/core/game/gamestate.cpp
    src/core/game/zobrist.cpp
    src/engine/evaluation/evaluation.cpp
    src/engine/search/search.cpp
    src/engine/ordering/moveorder.cpp
    src/engine/transposition/tt.cpp
    src/utils/notation.cpp
)

# Engine library (shared between main executable and tests)
add_library(chess_verse_lib STATIC ${CHESS_VERSE_SOURCES})
target_include_directories(chess_verse_lib PUBLIC ${CMAKE_SOURCE_DIR}/src)

# The UCI loop searches in a background thread
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
target_link_libraries(chess_verse_lib PUBLIC Threads::Threads)

# Main executable
add_executable(chess-verse src/main.cpp)
target_link_libraries(chess-verse PRIVATE chess_verse_lib)

# ============================================================================
# Testing
# ============================================================================
option(BUILD_TESTS "Build unit tests" ON)

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
