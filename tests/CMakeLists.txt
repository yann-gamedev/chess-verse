cmake_minimum_required(VERSION 3.16)

# ============================================================================
# Google Test via FetchContent
# ============================================================================
include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)

# Prevent GoogleTest from overriding compiler/linker settings on Windows
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ============================================================================
# Test Executables
# ============================================================================
set(TEST_SOURCES
    test_bitboard.cpp
    test_board.cpp
    test_movegen.cpp
    test_evaluation.cpp
    test_search.cpp
)

add_executable(chess_verse_tests ${TEST_SOURCES})
target_link_libraries(chess_verse_tests PRIVATE chess_verse_lib GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(chess_verse_tests)

# End-to-end UCI tests against the real executable
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME uci_test
             COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/uci_test.py
                     $<TARGET_FILE:chess-verse>)
    set_tests_properties(uci_test PROPERTIES TIMEOUT 120)
else()
    message(STATUS "Python 3 not found: skipping the UCI tests")
endif()
