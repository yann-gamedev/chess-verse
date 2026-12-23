/**
 * @file test_search.cpp
 * @brief Unit tests for the search engine.
 *
 * Validates that the engine can find obvious tactical solutions:
 * - Mate in 1
 * - Mate in 2
 * - Simple captures
 * - Doesn't crash on unusual positions
 */

#include <gtest/gtest.h>
#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"
#include "core/game/gamestate.hpp"
#include "engine/search/search.hpp"
#include "engine/evaluation/evaluation.hpp"
#include "utils/notation.hpp"

using namespace chess;

class SearchTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        bitboard::init();
        attacks::init();
        zobrist::init();
    }

    GameState state;
    Search engine;
};

// ============================================================================
// Mate in 1 Tests
// ============================================================================

TEST_F(SearchTest, MateIn1_BackRank) {
    // White to move, Rd8# is mate in 1
    state.setFromFEN("6k1/5ppp/8/8/8/8/8/3RK3 w - - 0 1");

    SearchLimits limits;
    limits.maxDepth = 3;

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());

    // The engine should find a mating move
    EXPECT_GT(result.score, eval::MATE_SCORE - 100);
}

TEST_F(SearchTest, MateIn1_QuerSide) {
    // White to move, Qh7# is mate
    state.setFromFEN("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 0 1");

    SearchLimits limits;
    limits.maxDepth = 3;

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());

    // Verify the mating move
    std::string moveStr = notation::moveToUCI(result.bestMove);
    EXPECT_EQ(moveStr, "h5f7");  // Qxf7# (Scholar's mate)
}

// ============================================================================
// Basic Tactical Tests
// ============================================================================

TEST_F(SearchTest, FindsFreeQueen) {
    // White can capture a free queen on d5
    state.setFromFEN("4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1");

    SearchLimits limits;
    limits.maxDepth = 4;

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());

    // Should capture the queen
    std::string moveStr = notation::moveToUCI(result.bestMove);
    EXPECT_EQ(moveStr, "d1d5");
}

// ============================================================================
// Edge Case Tests
// ============================================================================

TEST_F(SearchTest, SingleLegalMove) {
    // Only one legal move available
    state.setFromFEN("k7/8/1K6/8/8/8/8/8 b - - 0 1");

    SearchLimits limits;
    limits.maxDepth = 2;

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());
}

TEST_F(SearchTest, DoesNotCrashOnStartPosition) {
    state.setStartPosition();

    SearchLimits limits;
    limits.maxDepth = 4;

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());
    EXPECT_GT(result.depth, 0);
    EXPECT_GT(result.nodes, 0);
}

TEST_F(SearchTest, TimeLimitRespected) {
    state.setStartPosition();

    SearchLimits limits;
    limits.maxDepth = 20;  // Very deep
    limits.moveTimeMs = 500;  // But only 500ms

    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_FALSE(result.bestMove.isNull());
    // Should complete within roughly the time limit (with some tolerance)
    EXPECT_LT(result.timeMs, 2000);  // Generous upper bound
}

// ============================================================================
// Transposition Table Tests
// ============================================================================

TEST_F(SearchTest, TranspositionTableKeepsMateScores) {
    TranspositionTable tt(1);
    TTEntry entry;
    for (int score : {eval::MATE_SCORE, eval::MATE_SCORE - 3, -(eval::MATE_SCORE - 3)}) {
        tt.store(42, 5, score, TT_EXACT, Move::none());
        ASSERT_TRUE(tt.probe(42, entry));
        EXPECT_EQ(entry.score, score);
    }
}
