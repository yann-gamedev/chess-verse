#pragma once

/**
 * @file movegen.hpp
 * @brief Legal move generation.
 *
 * Generates all legal moves for the current position by:
 * 1. Generating pseudo-legal moves (all moves ignoring pins/checks)
 * 2. Filtering out moves that leave the king in check
 *
 * This is the most critical component for engine correctness.
 * Validated via perft (performance test) — counting nodes at depth N
 * and comparing against known-correct values.
 */

#include "movelist.hpp"
#include "../board/board.hpp"

namespace chess {

namespace movegen {

/**
 * @brief Generate all legal moves for the current position.
 * @param board The current board position.
 * @param moves Output move list (cleared before generation).
 */
void generateLegalMoves(const Board& board, MoveList& moves);

/**
 * @brief Generate only legal capture moves (for quiescence search).
 * @param board The current board position.
 * @param moves Output move list (cleared before generation).
 */
void generateCaptures(const Board& board, MoveList& moves);

/**
 * @brief Count all legal moves (without storing them).
 * Useful for checkmate/stalemate detection.
 */
int countLegalMoves(const Board& board);

/**
 * @brief Check if the current position is checkmate.
 */
bool isCheckmate(const Board& board);

/**
 * @brief Check if the current position is stalemate.
 */
bool isStalemate(const Board& board);

} // namespace movegen
} // namespace chess
