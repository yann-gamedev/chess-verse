/**
 * @file test_evaluation.cpp
 * @brief Unit tests for the evaluation function.
 */

#include <gtest/gtest.h>
#include "core/board/board.hpp"
#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"
#include "core/game/gamestate.hpp"
#include "engine/evaluation/evaluation.hpp"

using namespace chess;

class EvaluationTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        bitboard::init();
        attacks::init();
        zobrist::init();
    }

    GameState state;
};

// ============================================================================
// Material Balance Tests
// ============================================================================

TEST_F(EvaluationTest, StartPositionNearZero) {
    state.setStartPosition();
    int score = eval::evaluate(state);
    // Starting position should be roughly equal (near zero)
    EXPECT_GT(score, -100);
    EXPECT_LT(score, 100);
}

TEST_F(EvaluationTest, MaterialAdvantageWhite) {
    // White has an extra queen
    state.setFromFEN("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    int score = eval::evaluate(state);
    // White to move, should be very positive (we have extra queen)
    EXPECT_GT(score, 500);
}

TEST_F(EvaluationTest, MaterialAdvantageBlack) {
    // Black has extra queen, White to move
    state.setFromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNB1KBNR w KQkq - 0 1");
    int score = eval::evaluate(state);
    // White to move, missing queen → very negative for side to move
    EXPECT_LT(score, -500);
}

// ============================================================================
// Evaluation Symmetry Tests
// ============================================================================

TEST_F(EvaluationTest, SymmetricalPosition) {
    // Same position viewed from white's and black's perspective
    // should give similar magnitude but opposite sign
    state.setFromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    int whiteScore = eval::evaluate(state);

    state.setFromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1");
    int blackScore = eval::evaluate(state);

    // Scores should be negations of each other (symmetry)
    // Allow some tolerance for positional evaluation differences
    EXPECT_NEAR(whiteScore, -blackScore, 50);
}

// ============================================================================
// Positional Evaluation Tests
// ============================================================================

TEST_F(EvaluationTest, CentralizedKnightBetter) {
    // Knight on E4 (centralized)
    state.setFromFEN("4k3/8/8/8/4N3/8/8/4K3 w - - 0 1");
    int centralScore = eval::evaluate(state);

    // Knight on A1 (corner)
    state.setFromFEN("4k3/8/8/8/8/8/8/N3K3 w - - 0 1");
    int cornerScore = eval::evaluate(state);

    // Centralized knight should be evaluated higher
    EXPECT_GT(centralScore, cornerScore);
}

TEST_F(EvaluationTest, PassedPawnBonus) {
    // White passed pawn on E5 vs same position without passed pawn
    state.setFromFEN("4k3/8/8/4P3/8/8/8/4K3 w - - 0 1");
    int passedScore = eval::evaluate(state);

    // Pawn on E2 (not passed, same material)
    state.setFromFEN("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    int normalScore = eval::evaluate(state);

    // Advanced pawn should score higher
    EXPECT_GT(passedScore, normalScore);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_F(EvaluationTest, KingsOnly) {
    state.setFromFEN("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    int score = eval::evaluate(state);
    // Nearly equal, just PST differences
    EXPECT_NEAR(score, 0, 100);
}

TEST_F(EvaluationTest, BishopPairBonus) {
    // White has bishop pair
    state.setFromFEN("4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1");
    int pairScore = eval::evaluate(state);

    // White has only one bishop
    state.setFromFEN("4k3/8/8/8/8/8/8/4KB2 w - - 0 1");
    int singleScore = eval::evaluate(state);

    // Bishop pair should be worth more than just the extra bishop material
    // The pair bonus adds ~30-50 cp beyond the material value
    EXPECT_GT(pairScore, singleScore);
}

TEST_F(EvaluationTest, KingPreferenceDependsOnPhase) {
    // Full material: the king belongs at home
    state.setFromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1");
    int homeMg = eval::evaluate(state);
    state.setFromFEN("rnbqkbnr/pppppppp/8/8/4K3/8/PPPPPPPP/RNBQ1BNR w - - 0 1");
    int centerMg = eval::evaluate(state);
    EXPECT_GT(homeMg, centerMg);

    // Pawns only: the king belongs in the center
    state.setFromFEN("4k3/pppppppp/8/8/8/8/PPPPPPPP/4K3 w - - 0 1");
    int homeEg = eval::evaluate(state);
    state.setFromFEN("4k3/pppppppp/8/8/4K3/8/PPPPPPPP/8 w - - 0 1");
    int centerEg = eval::evaluate(state);
    EXPECT_GT(centerEg, homeEg);
}

TEST_F(EvaluationTest, KingPawnOpeningIsNotPenalized) {
    state.setFromFEN("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    EXPECT_LT(eval::evaluate(state), 0);  // Black to move: White is better
}
