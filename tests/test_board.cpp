/**
 * @file test_board.cpp
 * @brief Unit tests for Board class.
 */

#include <gtest/gtest.h>
#include "core/board/board.hpp"
#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"

using namespace chess;

class BoardTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        bitboard::init();
        attacks::init();
        zobrist::init();
    }

    Board board;
};

// ============================================================================
// FEN Parsing Tests
// ============================================================================

TEST_F(BoardTest, StartPosition) {
    board.setStartPosition();

    // Check piece counts
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, PAWN)), 8);
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, ROOK)), 2);
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, KNIGHT)), 2);
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, BISHOP)), 2);
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, QUEEN)), 1);
    EXPECT_EQ(bitboard::popcount(board.pieces(WHITE, KING)), 1);

    EXPECT_EQ(bitboard::popcount(board.pieces(BLACK, PAWN)), 8);
    EXPECT_EQ(bitboard::popcount(board.pieces(BLACK, ROOK)), 2);

    // Check specific squares
    EXPECT_EQ(board.pieceAt(A1), W_ROOK);
    EXPECT_EQ(board.pieceAt(E1), W_KING);
    EXPECT_EQ(board.pieceAt(D8), B_QUEEN);
    EXPECT_EQ(board.pieceAt(E4), NO_PIECE);

    // Metadata
    EXPECT_EQ(board.sideToMove(), WHITE);
    EXPECT_EQ(board.castlingRights(), ALL_CASTLING);
    EXPECT_EQ(board.enPassantSquare(), NO_SQUARE);
    EXPECT_EQ(board.halfmoveClock(), 0);
    EXPECT_EQ(board.fullmoveNumber(), 1);
}

TEST_F(BoardTest, FENRoundTrip) {
    std::string fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    board.setFromFEN(fen);
    EXPECT_EQ(board.toFEN(), fen);
}

TEST_F(BoardTest, FENWithEnPassant) {
    std::string fen = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
    EXPECT_TRUE(board.setFromFEN(fen));
    EXPECT_EQ(board.sideToMove(), BLACK);
    EXPECT_EQ(board.enPassantSquare(), E3);
    EXPECT_EQ(board.toFEN(), fen);
}

TEST_F(BoardTest, FENPartialCastling) {
    std::string fen = "r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w Kq - 0 1";
    EXPECT_TRUE(board.setFromFEN(fen));
    EXPECT_EQ(board.castlingRights(), static_cast<CastlingRight>(WHITE_OO | BLACK_OOO));
}

TEST_F(BoardTest, FENNoCastling) {
    std::string fen = "r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w - - 0 1";
    EXPECT_TRUE(board.setFromFEN(fen));
    EXPECT_EQ(board.castlingRights(), NO_CASTLING);
}

// ============================================================================
// Piece Manipulation Tests
// ============================================================================

TEST_F(BoardTest, SetAndRemovePiece) {
    board.setFromFEN("8/8/8/8/8/8/8/8 w - - 0 1");  // Empty board (no kings, just for testing)

    board.setPiece(E4, W_KNIGHT);
    EXPECT_EQ(board.pieceAt(E4), W_KNIGHT);
    EXPECT_TRUE(board.pieces(WHITE, KNIGHT) & squareBB(E4));

    board.removePiece(E4);
    EXPECT_EQ(board.pieceAt(E4), NO_PIECE);
    EXPECT_FALSE(board.pieces(WHITE, KNIGHT) & squareBB(E4));
}

TEST_F(BoardTest, MovePiece) {
    board.setFromFEN("8/8/8/8/8/8/8/8 w - - 0 1");

    board.setPiece(E2, W_PAWN);
    board.movePiece(E2, E4);

    EXPECT_EQ(board.pieceAt(E2), NO_PIECE);
    EXPECT_EQ(board.pieceAt(E4), W_PAWN);
}

// ============================================================================
// King Safety Tests
// ============================================================================

TEST_F(BoardTest, KingSquare) {
    board.setStartPosition();
    EXPECT_EQ(board.kingSquare(WHITE), E1);
    EXPECT_EQ(board.kingSquare(BLACK), E8);
}

TEST_F(BoardTest, NotInCheckStartPosition) {
    board.setStartPosition();
    EXPECT_FALSE(board.isInCheck(WHITE));
    EXPECT_FALSE(board.isInCheck(BLACK));
}

TEST_F(BoardTest, InCheck) {
    // White king on E1 attacked by black rook on E8 (open file)
    board.setFromFEN("4r3/8/8/8/8/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(board.isInCheck(WHITE));
}

// ============================================================================
// Consistency Tests
// ============================================================================

TEST_F(BoardTest, ConsistencyStartPosition) {
    board.setStartPosition();
    EXPECT_TRUE(board.isConsistent());
}

TEST_F(BoardTest, ConsistencyAfterMoves) {
    board.setFromFEN("r1bqkbnr/pppppppp/2n5/8/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 1 2");
    EXPECT_TRUE(board.isConsistent());
}
