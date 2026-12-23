#pragma once

/**
 * @file notation.hpp
 * @brief Algebraic notation parsing and formatting.
 *
 * Handles conversion between internal move representation and
 * standard chess notation formats:
 * - UCI notation: e2e4, e7e8q (from-square + to-square + optional promotion)
 * - Square names: "e4" ↔ Square enum
 */

#include "../core/board/board.hpp"
#include "../core/move/move.hpp"
#include "../core/move/movelist.hpp"
#include <string>

namespace chess {
namespace notation {

/**
 * @brief Convert a square to its algebraic name (e.g., E4 → "e4").
 */
std::string squareToString(Square sq);

/**
 * @brief Parse a square name to its Square enum (e.g., "e4" → E4).
 * @return NO_SQUARE if invalid.
 */
Square stringToSquare(const std::string& str);

/**
 * @brief Convert a move to UCI notation (e.g., "e2e4", "e7e8q").
 */
std::string moveToUCI(Move move);

/**
 * @brief Parse a UCI move string and find the matching legal move.
 * @param str UCI move string (e.g., "e2e4").
 * @param board The current board position (to resolve ambiguity).
 * @return The matching Move, or Move::none() if invalid.
 */
Move UCIToMove(const std::string& str, const Board& board);

} // namespace notation
} // namespace chess
