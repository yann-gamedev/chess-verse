#pragma once

/**
 * @file timeman.hpp
 * @brief Decides how long to think about one move from the game clock.
 */

#include <algorithm>
#include <cstdint>

namespace chess {

/**
 * @brief Time budget for the next move in milliseconds.
 *
 * Spends an even share of the remaining time plus most of the increment, and
 * always keeps a reserve for communication delays with the GUI.
 *
 * @param remainingMs Time left on our clock.
 * @param incrementMs Increment per move (0 if none).
 * @param movesToGo Moves until the next time control (0 = rest of the game).
 * @return At least 1, because 0 means "no limit" in SearchLimits.
 */
inline int64_t allocateTime(int64_t remainingMs, int64_t incrementMs, int movesToGo) {
    constexpr int64_t RESERVE_MS = 50;
    constexpr int DEFAULT_MOVES = 40;

    int moves = (movesToGo > 0) ? std::min(movesToGo, DEFAULT_MOVES) : DEFAULT_MOVES;
    int64_t budget = remainingMs / moves + incrementMs * 3 / 4;
    return std::max<int64_t>(1, std::min(budget, remainingMs - RESERVE_MS));
}

} // namespace chess
