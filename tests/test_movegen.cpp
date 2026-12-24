/**
 * @file test_movegen.cpp
 * @brief Unit tests for move generation using perft.
 *
 * Perft (PERFormance Test) counts the total number of leaf nodes at a given
 * depth. By comparing against known-correct values, we validate the
 * correctness of the entire move generation system:
 * - All piece moves (including sliding pieces)
 * - Captures
 * - Castling
 * - En passant
 * - Promotions
 * - Check detection and legality filtering
 */

#include <gtest/gtest.h>
#include "core/board/board.hpp"
#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"
#include "core/game/gamestate.hpp"
#include "core/move/movegen.hpp"
#include "utils/notation.hpp"

using namespace chess;

class MoveGenTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        bitboard::init();
        attacks::init();
        zobrist::init();
    }

    GameState state;

    uint64_t perft(int depth) {
        if (depth == 0) return 1;

        MoveList moves;
        movegen::generateLegalMoves(state.board(), moves);

        uint64_t nodes = 0;
        for (int i = 0; i < moves.size(); ++i) {
            UndoInfo undo = state.makeMove(moves[i]);
            nodes += perft(depth - 1);
            state.unmakeMove(moves[i], undo);
        }
        return nodes;
    }
};

// ============================================================================
// Starting Position Perft Tests
// Known-correct values from https://www.chessprogramming.org/Perft_Results
// ============================================================================

TEST_F(MoveGenTest, StartPositionDepth1) {
    state.setStartPosition();
    EXPECT_EQ(perft(1), 20ULL);
}

TEST_F(MoveGenTest, StartPositionDepth2) {
    state.setStartPosition();
    EXPECT_EQ(perft(2), 400ULL);
}

TEST_F(MoveGenTest, StartPositionDepth3) {
    state.setStartPosition();
    EXPECT_EQ(perft(3), 8902ULL);
}

TEST_F(MoveGenTest, StartPositionDepth4) {
    state.setStartPosition();
    EXPECT_EQ(perft(4), 197281ULL);
}

TEST_F(MoveGenTest, StartPositionDepth5) {
    state.setStartPosition();
    EXPECT_EQ(perft(5), 4865609ULL);
}

// ============================================================================
// Kiwipete Position (a tricky position with many edge cases)
// https://www.chessprogramming.org/Perft_Results#Position_2
// ============================================================================

TEST_F(MoveGenTest, KiwipeteDepth1) {
    state.setFromFEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(1), 48ULL);
}

TEST_F(MoveGenTest, KiwipeteDepth2) {
    state.setFromFEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(2), 2039ULL);
}

TEST_F(MoveGenTest, KiwipeteDepth3) {
    state.setFromFEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(3), 97862ULL);
}

TEST_F(MoveGenTest, KiwipeteDepth4) {
    state.setFromFEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(4), 4085603ULL);
}

// ============================================================================
// Position 3: Tricky en passant + promotion position
// ============================================================================

TEST_F(MoveGenTest, Position3Depth1) {
    state.setFromFEN("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(1), 14ULL);
}

TEST_F(MoveGenTest, Position3Depth2) {
    state.setFromFEN("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(2), 191ULL);
}

TEST_F(MoveGenTest, Position3Depth3) {
    state.setFromFEN("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(3), 2812ULL);
}

// ============================================================================
// Position 4: Symmetrical position (tests mirroring)
// ============================================================================

TEST_F(MoveGenTest, Position4Depth1) {
    state.setFromFEN("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    EXPECT_EQ(perft(1), 6ULL);
}

TEST_F(MoveGenTest, Position4Depth2) {
    state.setFromFEN("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    EXPECT_EQ(perft(2), 264ULL);
}

// ============================================================================
// Special Move Tests
// ============================================================================

TEST_F(MoveGenTest, CastlingAvailable) {
    state.setFromFEN("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    bool hasKingsideCastle = false;
    bool hasQueensideCastle = false;
    for (const auto& move : moves) {
        if (move.flags() == KING_CASTLE) hasKingsideCastle = true;
        if (move.flags() == QUEEN_CASTLE) hasQueensideCastle = true;
    }
    EXPECT_TRUE(hasKingsideCastle);
    EXPECT_TRUE(hasQueensideCastle);
}

TEST_F(MoveGenTest, CastlingBlockedByPiece) {
    // Knight on F1 blocks kingside castle
    state.setFromFEN("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3KN1R w KQkq - 0 1");
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    bool hasKingsideCastle = false;
    for (const auto& move : moves) {
        if (move.flags() == KING_CASTLE) hasKingsideCastle = true;
    }
    EXPECT_FALSE(hasKingsideCastle);
}

TEST_F(MoveGenTest, EnPassantCapture) {
    // White pawn on E5, Black just played D7-D5
    state.setFromFEN("rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 1");
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    bool hasEnPassant = false;
    for (const auto& move : moves) {
        if (move.isEnPassant()) hasEnPassant = true;
    }
    EXPECT_TRUE(hasEnPassant);
}

TEST_F(MoveGenTest, PromotionMoves) {
    // White pawn on E7 ready to promote
    state.setFromFEN("8/4P3/8/8/8/8/k7/4K3 w - - 0 1");
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    int promoCount = 0;
    for (const auto& move : moves) {
        if (move.isPromotion()) promoCount++;
    }
    // Should have 4 promotions (N, B, R, Q)
    EXPECT_EQ(promoCount, 4);
}

// ============================================================================
// Check / Checkmate / Stalemate Tests
// ============================================================================

TEST_F(MoveGenTest, CheckmateDetection) {
    // Scholar's mate position (Black in checkmate)
    state.setFromFEN("r1bqkb1r/pppp1Qpp/2n2n2/4p3/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 0 4");
    EXPECT_TRUE(movegen::isCheckmate(state.board()));
    EXPECT_FALSE(movegen::isStalemate(state.board()));
}

TEST_F(MoveGenTest, StalemateDetection) {
    // Black king on a8: every flight square is covered, but it is not in check
    state.setFromFEN("k7/2Q5/1K6/8/8/8/8/8 b - - 0 1");
    EXPECT_TRUE(movegen::isStalemate(state.board()));
    EXPECT_FALSE(movegen::isCheckmate(state.board()));
}

TEST_F(MoveGenTest, NotCheckmate) {
    state.setStartPosition();
    EXPECT_FALSE(movegen::isCheckmate(state.board()));
    EXPECT_FALSE(movegen::isStalemate(state.board()));
}

// ============================================================================
// Make/Unmake Consistency
// ============================================================================

TEST_F(MoveGenTest, MakeUnmakePreservesFEN) {
    state.setStartPosition();
    std::string originalFEN = state.board().toFEN();

    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    for (int i = 0; i < moves.size(); ++i) {
        UndoInfo undo = state.makeMove(moves[i]);
        state.unmakeMove(moves[i], undo);
        EXPECT_EQ(state.board().toFEN(), originalFEN)
            << "FEN mismatch after make/unmake of move "
            << notation::moveToUCI(moves[i]);
    }
}

TEST_F(MoveGenTest, MakeUnmakeKiwipete) {
    state.setFromFEN("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    std::string originalFEN = state.board().toFEN();

    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    for (int i = 0; i < moves.size(); ++i) {
        UndoInfo undo = state.makeMove(moves[i]);
        state.unmakeMove(moves[i], undo);
        EXPECT_EQ(state.board().toFEN(), originalFEN)
            << "FEN mismatch after make/unmake of move "
            << notation::moveToUCI(moves[i]);
    }
}
