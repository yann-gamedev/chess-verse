#pragma once

/**
 * @file bitboard.hpp
 * @brief Bitboard utility functions and precomputed attack tables.
 *
 * Provides essential bit manipulation (popcount, LSB, MSB), directional
 * shift operations, and initialization of precomputed attack tables for
 * leaping pieces (knight, king) and pawn pushes/captures.
 *
 * Sliding piece attacks (bishop, rook) use magic bitboards, initialized
 * in attacks.hpp/cpp.
 */

#include "types.hpp"

namespace chess {
namespace bitboard {

// ============================================================================
// Bit Manipulation
// ============================================================================

/**
 * @brief Count the number of set bits (population count).
 */
inline int popcount(Bitboard bb) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_popcountll(bb);
#elif defined(_MSC_VER)
    return static_cast<int>(__popcnt64(bb));
#else
    // Fallback: Kernighan's algorithm
    int count = 0;
    while (bb) { bb &= bb - 1; ++count; }
    return count;
#endif
}

/**
 * @brief Find the index of the least significant bit (LSB).
 * @pre bb != 0
 */
inline Square lsb(Bitboard bb) {
#if defined(__GNUC__) || defined(__clang__)
    return static_cast<Square>(__builtin_ctzll(bb));
#elif defined(_MSC_VER)
    unsigned long idx;
    _BitScanForward64(&idx, bb);
    return static_cast<Square>(idx);
#else
    // De Bruijn fallback
    constexpr uint64_t DEBRUIJN = 0x03f79d71b4cb0a89ULL;
    constexpr int INDEX[64] = {
         0,  1, 48,  2, 57, 49, 28,  3, 61, 58, 50, 42, 38, 29, 17,  4,
        62, 55, 59, 36, 53, 51, 43, 22, 45, 39, 33, 30, 24, 18, 12,  5,
        63, 47, 56, 27, 60, 41, 37, 16, 54, 35, 52, 21, 44, 32, 23, 11,
        46, 26, 40, 15, 34, 20, 31, 10, 25, 14, 19,  9, 13,  8,  7,  6
    };
    return static_cast<Square>(INDEX[((bb & (~bb + 1)) * DEBRUIJN) >> 58]);
#endif
}

/**
 * @brief Find the index of the most significant bit (MSB).
 * @pre bb != 0
 */
inline Square msb(Bitboard bb) {
#if defined(__GNUC__) || defined(__clang__)
    return static_cast<Square>(63 ^ __builtin_clzll(bb));
#elif defined(_MSC_VER)
    unsigned long idx;
    _BitScanReverse64(&idx, bb);
    return static_cast<Square>(idx);
#else
    // Fallback
    int r = 0;
    if (bb > 0xFFFFFFFF) { bb >>= 32; r += 32; }
    if (bb > 0xFFFF)     { bb >>= 16; r += 16; }
    if (bb > 0xFF)       { bb >>= 8;  r += 8;  }
    if (bb > 0xF)        { bb >>= 4;  r += 4;  }
    if (bb > 0x3)        { bb >>= 2;  r += 2;  }
    if (bb > 0x1)        {            r += 1;  }
    return static_cast<Square>(r);
#endif
}

/**
 * @brief Pop the least significant bit and return its index.
 */
inline Square popLsb(Bitboard& bb) {
    Square sq = lsb(bb);
    bb &= bb - 1;  // Clear the LSB
    return sq;
}

/**
 * @brief Check if more than one bit is set.
 */
constexpr bool moreThanOne(Bitboard bb) {
    return bb & (bb - 1);
}

// ============================================================================
// Directional Shifts (with wrapping prevention)
// ============================================================================

constexpr Bitboard shiftNorth(Bitboard bb)     { return bb << 8; }
constexpr Bitboard shiftSouth(Bitboard bb)     { return bb >> 8; }
constexpr Bitboard shiftEast(Bitboard bb)      { return (bb & ~FILE_H_BB) << 1; }
constexpr Bitboard shiftWest(Bitboard bb)      { return (bb & ~FILE_A_BB) >> 1; }
constexpr Bitboard shiftNorthEast(Bitboard bb) { return (bb & ~FILE_H_BB) << 9; }
constexpr Bitboard shiftNorthWest(Bitboard bb) { return (bb & ~FILE_A_BB) << 7; }
constexpr Bitboard shiftSouthEast(Bitboard bb) { return (bb & ~FILE_H_BB) >> 7; }
constexpr Bitboard shiftSouthWest(Bitboard bb) { return (bb & ~FILE_A_BB) >> 9; }

// ============================================================================
// Precomputed Attack Tables (for leaping pieces)
// ============================================================================

// Knight attacks for each square
extern Bitboard KNIGHT_ATTACKS[NUM_SQUARES];

// King attacks for each square
extern Bitboard KING_ATTACKS[NUM_SQUARES];

// Pawn attacks for each color and square
extern Bitboard PAWN_ATTACKS[NUM_COLORS][NUM_SQUARES];

/**
 * @brief Initialize all precomputed tables. Must be called once at startup.
 */
void init();

// ============================================================================
// Debug / Display
// ============================================================================

/**
 * @brief Print a bitboard as an 8x8 grid (for debugging).
 */
void print(Bitboard bb);

/**
 * @brief Convert a bitboard to a string representation.
 */
std::string toString(Bitboard bb);

} // namespace bitboard
} // namespace chess
