#pragma once

/**
 * @file attacks.hpp
 * @brief Sliding piece attack generation using magic bitboards.
 *
 * Magic bitboards provide O(1) attack lookup for bishops and rooks by
 * using a precomputed "magic number" to hash the relevant occupancy bits
 * into a compact lookup table index.
 *
 * The approach:
 * 1. For each square, compute a "mask" of relevant squares the piece could
 *    be blocked on (excluding board edges it can't go past).
 * 2. Enumerate all subsets of the mask (all possible blocker configurations).
 * 3. For each blocker config, compute the actual attacks by ray-casting.
 * 4. Find a "magic number" M such that (blockers * M) >> shift gives a
 *    unique index for each different attack set.
 * 5. Store attacks in a table indexed by this magic hash.
 *
 * At runtime: attacks = TABLE[square][(occupancy & mask) * magic >> shift]
 */

#include "../board/types.hpp"

namespace chess {
namespace attacks {

// ============================================================================
// Public Interface
// ============================================================================

/**
 * @brief Initialize all attack tables. Must be called once at startup.
 *        Call AFTER bitboard::init().
 */
void init();

/**
 * @brief Get bishop attacks from a square given board occupancy.
 */
Bitboard bishopAttacks(Square sq, Bitboard occupancy);

/**
 * @brief Get rook attacks from a square given board occupancy.
 */
Bitboard rookAttacks(Square sq, Bitboard occupancy);

/**
 * @brief Get queen attacks (union of bishop + rook).
 */
inline Bitboard queenAttacks(Square sq, Bitboard occupancy) {
    return bishopAttacks(sq, occupancy) | rookAttacks(sq, occupancy);
}

/**
 * @brief Get attacks for any piece type from a square.
 * @note For pawns, use bitboard::PAWN_ATTACKS directly.
 */
Bitboard pieceAttacks(PieceType pt, Square sq, Bitboard occupancy);

/**
 * @brief Check if a square is attacked by the given color.
 */
bool isSquareAttackedBy(Square sq, Color attacker,
                        const Bitboard* pieceBBs, Bitboard occupancy);

} // namespace attacks
} // namespace chess
