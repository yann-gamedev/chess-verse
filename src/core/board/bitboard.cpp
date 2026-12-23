/**
 * @file bitboard.cpp
 * @brief Initialization of precomputed attack tables for leaping pieces.
 *
 * Computes knight, king, and pawn attack bitboards for every square.
 * These tables enable O(1) attack lookups during move generation.
 */

#include "bitboard.hpp"
#include <iostream>
#include <iomanip>

namespace chess {
namespace bitboard {

// Global attack tables
Bitboard KNIGHT_ATTACKS[NUM_SQUARES];
Bitboard KING_ATTACKS[NUM_SQUARES];
Bitboard PAWN_ATTACKS[NUM_COLORS][NUM_SQUARES];

/**
 * @brief Compute knight attacks for a given square.
 *
 * A knight moves in an "L" shape: 2 squares in one direction, 1 in perpendicular.
 * We compute all 8 possible destinations and mask out board-wrapping moves.
 */
static Bitboard computeKnightAttacks(Square sq) {
    Bitboard bb = squareBB(sq);
    Bitboard attacks = EMPTY_BB;

    // Two north, one east/west
    attacks |= (bb << 17) & ~FILE_A_BB;  // NNE
    attacks |= (bb << 15) & ~FILE_H_BB;  // NNW
    // Two south, one east/west
    attacks |= (bb >> 15) & ~FILE_A_BB;  // SSE
    attacks |= (bb >> 17) & ~FILE_H_BB;  // SSW
    // Two east, one north/south
    attacks |= (bb << 10) & ~(FILE_A_BB | FILE_B_BB);  // ENE
    attacks |= (bb >>  6) & ~(FILE_A_BB | FILE_B_BB);  // ESE
    // Two west, one north/south
    attacks |= (bb <<  6) & ~(FILE_G_BB | FILE_H_BB);  // WNW
    attacks |= (bb >> 10) & ~(FILE_G_BB | FILE_H_BB);  // WSW

    return attacks;
}

/**
 * @brief Compute king attacks for a given square.
 *
 * A king can move one square in any of the 8 directions.
 */
static Bitboard computeKingAttacks(Square sq) {
    Bitboard bb = squareBB(sq);
    Bitboard attacks = EMPTY_BB;

    attacks |= shiftNorth(bb);
    attacks |= shiftSouth(bb);
    attacks |= shiftEast(bb);
    attacks |= shiftWest(bb);
    attacks |= shiftNorthEast(bb);
    attacks |= shiftNorthWest(bb);
    attacks |= shiftSouthEast(bb);
    attacks |= shiftSouthWest(bb);

    return attacks;
}

/**
 * @brief Compute pawn attacks for a given color and square.
 *
 * Pawns attack diagonally forward (north for White, south for Black).
 * Note: This is attack squares only, not pawn pushes.
 */
static Bitboard computePawnAttacks(Color color, Square sq) {
    Bitboard bb = squareBB(sq);

    if (color == WHITE) {
        return shiftNorthEast(bb) | shiftNorthWest(bb);
    } else {
        return shiftSouthEast(bb) | shiftSouthWest(bb);
    }
}

void init() {
    for (int sq = 0; sq < NUM_SQUARES; ++sq) {
        auto s = static_cast<Square>(sq);
        KNIGHT_ATTACKS[sq] = computeKnightAttacks(s);
        KING_ATTACKS[sq]   = computeKingAttacks(s);
        PAWN_ATTACKS[WHITE][sq] = computePawnAttacks(WHITE, s);
        PAWN_ATTACKS[BLACK][sq] = computePawnAttacks(BLACK, s);
    }
}

void print(Bitboard bb) {
    std::cout << toString(bb);
}

std::string toString(Bitboard bb) {
    std::string result;
    result += "  +---+---+---+---+---+---+---+---+\n";

    for (int rank = RANK_8; rank >= RANK_1; --rank) {
        result += std::to_string(rank + 1) + " |";
        for (int file = FILE_A; file <= FILE_H; ++file) {
            Square sq = makeSquare(static_cast<File>(file), static_cast<Rank>(rank));
            result += (bb & squareBB(sq)) ? " X |" : "   |";
        }
        result += "\n  +---+---+---+---+---+---+---+---+\n";
    }
    result += "    a   b   c   d   e   f   g   h\n";

    return result;
}

} // namespace bitboard
} // namespace chess
