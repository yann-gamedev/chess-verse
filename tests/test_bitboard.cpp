/**
 * @file test_bitboard.cpp
 * @brief Unit tests for bitboard utilities and attack tables.
 */

#include <gtest/gtest.h>
#include "core/board/types.hpp"
#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"

using namespace chess;

// ============================================================================
// Test Fixture: Initialize tables once
// ============================================================================
class BitboardTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        bitboard::init();
        attacks::init();
        zobrist::init();
    }
};

// ============================================================================
// Bit Manipulation Tests
// ============================================================================

TEST_F(BitboardTest, Popcount) {
    EXPECT_EQ(bitboard::popcount(EMPTY_BB), 0);
    EXPECT_EQ(bitboard::popcount(FULL_BB), 64);
    EXPECT_EQ(bitboard::popcount(squareBB(E4)), 1);
    EXPECT_EQ(bitboard::popcount(RANK_1_BB), 8);
    EXPECT_EQ(bitboard::popcount(FILE_A_BB), 8);
}

TEST_F(BitboardTest, LSB) {
    EXPECT_EQ(bitboard::lsb(squareBB(A1)), A1);
    EXPECT_EQ(bitboard::lsb(squareBB(H8)), H8);
    EXPECT_EQ(bitboard::lsb(RANK_1_BB), A1);
    EXPECT_EQ(bitboard::lsb(FILE_H_BB), H1);
}

TEST_F(BitboardTest, MSB) {
    EXPECT_EQ(bitboard::msb(squareBB(A1)), A1);
    EXPECT_EQ(bitboard::msb(squareBB(H8)), H8);
    EXPECT_EQ(bitboard::msb(RANK_1_BB), H1);
    EXPECT_EQ(bitboard::msb(RANK_8_BB), H8);
}

TEST_F(BitboardTest, PopLsb) {
    Bitboard bb = squareBB(A1) | squareBB(E4) | squareBB(H8);
    EXPECT_EQ(bitboard::popcount(bb), 3);

    Square s1 = bitboard::popLsb(bb);
    EXPECT_EQ(s1, A1);
    EXPECT_EQ(bitboard::popcount(bb), 2);

    Square s2 = bitboard::popLsb(bb);
    EXPECT_EQ(s2, E4);
    EXPECT_EQ(bitboard::popcount(bb), 1);

    Square s3 = bitboard::popLsb(bb);
    EXPECT_EQ(s3, H8);
    EXPECT_EQ(bb, EMPTY_BB);
}

// ============================================================================
// Type Tests
// ============================================================================

TEST_F(BitboardTest, SquareFileRank) {
    EXPECT_EQ(fileOf(A1), FILE_A);
    EXPECT_EQ(rankOf(A1), RANK_1);
    EXPECT_EQ(fileOf(H8), FILE_H);
    EXPECT_EQ(rankOf(H8), RANK_8);
    EXPECT_EQ(makeSquare(FILE_E, RANK_4), E4);
    EXPECT_EQ(makeSquare(FILE_A, RANK_1), A1);
}

TEST_F(BitboardTest, PieceType) {
    EXPECT_EQ(makePiece(WHITE, PAWN), W_PAWN);
    EXPECT_EQ(makePiece(BLACK, KING), B_KING);
    EXPECT_EQ(colorOf(W_QUEEN), WHITE);
    EXPECT_EQ(colorOf(B_KNIGHT), BLACK);
    EXPECT_EQ(typeOf(W_ROOK), ROOK);
    EXPECT_EQ(typeOf(B_BISHOP), BISHOP);
}

// ============================================================================
// Shift Tests
// ============================================================================

TEST_F(BitboardTest, ShiftNorth) {
    EXPECT_EQ(bitboard::shiftNorth(squareBB(E4)), squareBB(E5));
    EXPECT_EQ(bitboard::shiftNorth(RANK_8_BB), EMPTY_BB);  // Wraps off board
}

TEST_F(BitboardTest, ShiftSouth) {
    EXPECT_EQ(bitboard::shiftSouth(squareBB(E4)), squareBB(E3));
    EXPECT_EQ(bitboard::shiftSouth(RANK_1_BB), EMPTY_BB);
}

TEST_F(BitboardTest, ShiftEastNoWrap) {
    EXPECT_EQ(bitboard::shiftEast(squareBB(E4)), squareBB(F4));
    EXPECT_EQ(bitboard::shiftEast(squareBB(H4)), EMPTY_BB);  // H-file → no wrap
}

TEST_F(BitboardTest, ShiftWestNoWrap) {
    EXPECT_EQ(bitboard::shiftWest(squareBB(E4)), squareBB(D4));
    EXPECT_EQ(bitboard::shiftWest(squareBB(A4)), EMPTY_BB);  // A-file → no wrap
}

// ============================================================================
// Knight Attack Tests
// ============================================================================

TEST_F(BitboardTest, KnightAttacksCenter) {
    // Knight on E4 should attack 8 squares
    Bitboard attacks = bitboard::KNIGHT_ATTACKS[E4];
    EXPECT_EQ(bitboard::popcount(attacks), 8);
    EXPECT_TRUE(attacks & squareBB(D6));
    EXPECT_TRUE(attacks & squareBB(F6));
    EXPECT_TRUE(attacks & squareBB(G5));
    EXPECT_TRUE(attacks & squareBB(G3));
    EXPECT_TRUE(attacks & squareBB(F2));
    EXPECT_TRUE(attacks & squareBB(D2));
    EXPECT_TRUE(attacks & squareBB(C3));
    EXPECT_TRUE(attacks & squareBB(C5));
}

TEST_F(BitboardTest, KnightAttacksCorner) {
    // Knight on A1 should attack only 2 squares
    Bitboard attacks = bitboard::KNIGHT_ATTACKS[A1];
    EXPECT_EQ(bitboard::popcount(attacks), 2);
    EXPECT_TRUE(attacks & squareBB(B3));
    EXPECT_TRUE(attacks & squareBB(C2));
}

// ============================================================================
// King Attack Tests
// ============================================================================

TEST_F(BitboardTest, KingAttacksCenter) {
    Bitboard attacks = bitboard::KING_ATTACKS[E4];
    EXPECT_EQ(bitboard::popcount(attacks), 8);
}

TEST_F(BitboardTest, KingAttacksCorner) {
    Bitboard attacks = bitboard::KING_ATTACKS[A1];
    EXPECT_EQ(bitboard::popcount(attacks), 3);
}

// ============================================================================
// Pawn Attack Tests
// ============================================================================

TEST_F(BitboardTest, WhitePawnAttacks) {
    Bitboard attacks = bitboard::PAWN_ATTACKS[WHITE][E4];
    EXPECT_EQ(bitboard::popcount(attacks), 2);
    EXPECT_TRUE(attacks & squareBB(D5));
    EXPECT_TRUE(attacks & squareBB(F5));
}

TEST_F(BitboardTest, BlackPawnAttacks) {
    Bitboard attacks = bitboard::PAWN_ATTACKS[BLACK][E5];
    EXPECT_EQ(bitboard::popcount(attacks), 2);
    EXPECT_TRUE(attacks & squareBB(D4));
    EXPECT_TRUE(attacks & squareBB(F4));
}

// ============================================================================
// Sliding Piece Attack Tests
// ============================================================================

TEST_F(BitboardTest, BishopAttacksOpenBoard) {
    Bitboard attacks = attacks::bishopAttacks(E4, EMPTY_BB);
    // E4 bishop on open board: 13 squares on diagonals
    EXPECT_EQ(bitboard::popcount(attacks), 13);
}

TEST_F(BitboardTest, RookAttacksOpenBoard) {
    Bitboard attacks = attacks::rookAttacks(E4, EMPTY_BB);
    // E4 rook on open board: 14 squares (7 on file + 7 on rank)
    EXPECT_EQ(bitboard::popcount(attacks), 14);
}

TEST_F(BitboardTest, BishopAttacksBlocked) {
    Bitboard blockers = squareBB(D3) | squareBB(F3) | squareBB(D5) | squareBB(F5);
    Bitboard attacks = attacks::bishopAttacks(E4, blockers);
    // Should see only the 4 blocking squares, not beyond them
    EXPECT_EQ(bitboard::popcount(attacks), 4);
}

TEST_F(BitboardTest, RookAttacksBlocked) {
    Bitboard blockers = squareBB(E6) | squareBB(E2) | squareBB(C4) | squareBB(G4);
    Bitboard attacks = attacks::rookAttacks(E4, blockers);
    // Should see blockers but not beyond
    EXPECT_TRUE(attacks & squareBB(E5));
    EXPECT_TRUE(attacks & squareBB(E6));  // Blocker included
    EXPECT_FALSE(attacks & squareBB(E7)); // Beyond blocker
}

// Reference implementation: walk each ray until it hits a blocker.
static Bitboard rayCast(Square sq, Bitboard occupancy, const int (&dirs)[4][2]) {
    Bitboard result = EMPTY_BB;
    for (const auto& d : dirs) {
        int r = rankOf(sq) + d[0], f = fileOf(sq) + d[1];
        for (; r >= 0 && r < 8 && f >= 0 && f < 8; r += d[0], f += d[1]) {
            Bitboard bb = squareBB(makeSquare(static_cast<File>(f), static_cast<Rank>(r)));
            result |= bb;
            if (occupancy & bb) break;
        }
    }
    return result;
}

// Checks every blocker subset on the open-board rays, so any magic collision fails.
template <typename AttackFn>
static void expectMatchesRayCast(AttackFn attackFn, const int (&dirs)[4][2]) {
    for (int i = 0; i < NUM_SQUARES; ++i) {
        auto sq = static_cast<Square>(i);
        Bitboard rays = rayCast(sq, EMPTY_BB, dirs);
        int wrong = 0;
        Bitboard occ = EMPTY_BB;
        do {
            if (attackFn(sq, occ) != rayCast(sq, occ, dirs)) ++wrong;
            occ = (occ - rays) & rays;
        } while (occ);
        EXPECT_EQ(wrong, 0) << "square index " << i;
    }
}

TEST_F(BitboardTest, BishopAttacksMatchRayCast) {
    expectMatchesRayCast(attacks::bishopAttacks, {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}});
}

TEST_F(BitboardTest, RookAttacksMatchRayCast) {
    expectMatchesRayCast(attacks::rookAttacks, {{1, 0}, {-1, 0}, {0, 1}, {0, -1}});
}
