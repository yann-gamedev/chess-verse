#pragma once

/**
 * @file zobrist.hpp
 * @brief Zobrist hashing for position identification.
 *
 * Zobrist hashing assigns random 64-bit numbers to each (piece, square),
 * side-to-move, castling right, and en passant file. The hash of a position
 * is the XOR of all applicable random numbers.
 *
 * Key property: Incremental update. When a move is made, we XOR out the
 * old state and XOR in the new state, enabling O(1) hash updates.
 *
 * Used for:
 * - Transposition table lookups
 * - Repetition detection (threefold repetition)
 */

#include "../board/types.hpp"

namespace chess {
namespace zobrist {

/** @brief Initialize the Zobrist random number tables. Call once at startup. */
void init();

/** @brief Get the hash component for a piece on a square. */
uint64_t piece(Piece p, Square sq);

/** @brief Get the hash component for side to move (XOR when Black to move). */
uint64_t side();

/** @brief Get the hash component for a castling right configuration. */
uint64_t castling(CastlingRight cr);

/** @brief Get the hash component for an en passant file. */
uint64_t enPassant(File f);

} // namespace zobrist
} // namespace chess
