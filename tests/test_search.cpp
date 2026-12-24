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
#include "engine/search/timeman.hpp"
#include "engine/evaluation/evaluation.hpp"
#include "utils/notation.hpp"
#include <chrono>
#include <thread>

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
    EXPECT_GT(result.nodes, 0u);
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

// ============================================================================
// Stop Tests
// ============================================================================

TEST_F(SearchTest, StopFromAnotherThreadEndsSearch) {
    SearchLimits limits;
    limits.infinite = true;
    SearchResult result;
    const std::string before = state.toFEN();

    std::thread worker([&] { result = engine.findBestMove(state, limits); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    auto stopTime = std::chrono::steady_clock::now();
    engine.stop();
    worker.join();
    auto elapsed = std::chrono::steady_clock::now() - stopTime;

    EXPECT_LT(elapsed, std::chrono::seconds(1));
    EXPECT_FALSE(result.bestMove.isNull());
    EXPECT_EQ(state.toFEN(), before);  // every move was unmade
}

TEST_F(SearchTest, StopBeforeStartIsNotLostAndStillGivesMove) {
    SearchLimits limits;
    limits.infinite = true;
    engine.stop();
    EXPECT_FALSE(engine.findBestMove(state, limits).bestMove.isNull());

    // After clearing the request the engine searches normally again
    engine.clearStop();
    limits.infinite = false;
    limits.maxDepth = 3;
    EXPECT_EQ(engine.findBestMove(state, limits).depth, 3);
}

TEST_F(SearchTest, TimeoutDoesNotAffectNextSearch) {
    SearchLimits limits;
    limits.moveTimeMs = 20;
    engine.findBestMove(state, limits);

    limits.moveTimeMs = 0;
    limits.maxDepth = 4;
    EXPECT_EQ(engine.findBestMove(state, limits).depth, 4);
}

TEST_F(SearchTest, DepthBeyondMaximumIsClamped) {
    // Locked pawns: every depth finishes at once, so MAX_DEPTH is really reached
    state.setFromFEN("7k/8/8/p1p1p1p1/P1P1P1P1/8/8/K7 w - - 0 1");
    SearchLimits limits;
    limits.maxDepth = 1000;
    EXPECT_EQ(engine.findBestMove(state, limits).depth, Search::MAX_DEPTH);
}

TEST_F(SearchTest, TranspositionTableReplacement) {
    TranspositionTable tt(1);
    TTEntry entry;
    EXPECT_FALSE(tt.probe(7, entry));

    // Keys that share a slot: 1 MB holds 2^16 entries of 16 bytes
    const uint64_t a = 7, b = 7 + (1024 * 1024 / sizeof(TTEntry));
    tt.store(a, 5, 10, TT_EXACT, Move(E2, E4));
    EXPECT_FALSE(tt.probe(b, entry));  // same slot, different position

    tt.store(b, 3, 20, TT_EXACT, Move(D2, D4));  // shallower: kept out
    ASSERT_TRUE(tt.probe(a, entry));
    EXPECT_EQ(entry.score, 10);
    EXPECT_EQ(tt.getBestMove(a), Move(E2, E4));

    tt.newSearch();
    tt.store(b, 3, 20, TT_EXACT, Move(D2, D4));  // older generation: replaced
    EXPECT_TRUE(tt.probe(b, entry));
    EXPECT_FALSE(tt.probe(a, entry));
}

// ============================================================================
// Score Format and Time Management Tests
// ============================================================================

TEST_F(SearchTest, ScoreFormat) {
    EXPECT_EQ(scoreToUCI(0), "cp 0");
    EXPECT_EQ(scoreToUCI(-35), "cp -35");
    EXPECT_EQ(scoreToUCI(eval::MATE_SCORE - 1), "mate 1");
    EXPECT_EQ(scoreToUCI(eval::MATE_SCORE - 3), "mate 2");
    EXPECT_EQ(scoreToUCI(-(eval::MATE_SCORE - 2)), "mate -1");
    EXPECT_EQ(scoreToUCI(-(eval::MATE_SCORE - 4)), "mate -2");
}

TEST_F(SearchTest, TimeAllocation) {
    // Even share of the clock, plus increment, or per remaining move
    EXPECT_EQ(allocateTime(60000, 0, 0), 1500);
    EXPECT_EQ(allocateTime(60000, 1000, 0), 2250);
    EXPECT_EQ(allocateTime(60000, 0, 10), 6000);

    // Never plans to use the whole clock, never returns 0 ("unlimited")
    EXPECT_EQ(allocateTime(1000, 0, 1), 950);
    EXPECT_EQ(allocateTime(200, 5000, 0), 150);
    for (int64_t left : {30, 0, -100}) EXPECT_EQ(allocateTime(left, 0, 0), 1);
}

// ============================================================================
// Quiescence Tests
// ============================================================================

TEST_F(SearchTest, QuiescenceRecognizesCheckmate) {
    // Rd8# leaves Black in check with no evasion right at the search horizon
    state.setFromFEN("6k1/5ppp/8/8/8/8/8/3RK3 w - - 0 1");
    SearchLimits limits;
    limits.maxDepth = 1;
    SearchResult result = engine.findBestMove(state, limits);
    EXPECT_EQ(notation::moveToUCI(result.bestMove), "d1d8");
    EXPECT_EQ(result.score, eval::MATE_SCORE - 1);
}

TEST_F(SearchTest, QuiescenceDoesNotMistakeCheckForMate) {
    // Same check, but the king has luft on h7
    state.setFromFEN("6k1/5pp1/7p/8/8/8/8/3RK3 w - - 0 1");
    SearchLimits limits;
    limits.maxDepth = 1;
    EXPECT_LT(engine.findBestMove(state, limits).score, eval::MATE_THRESHOLD);
}
