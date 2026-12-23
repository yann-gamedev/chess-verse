#pragma once

/**
 * @file evaluation.hpp
 * @brief Static position evaluation interface.
 *
 * Returns a score in centipawns from the perspective of the side to move.
 * Positive = advantage for side to move. Negative = disadvantage.
 */

#include "../../core/game/gamestate.hpp"

namespace chess {
namespace eval {

/** @brief Evaluation score constants. */
// Must fit in the int16_t score field of TTEntry
constexpr int MATE_SCORE = 32000;
// Scores beyond this magnitude are mates; static evaluations stay well below it
constexpr int MATE_THRESHOLD = MATE_SCORE - 1000;
constexpr int DRAW_SCORE = 0;

/**
 * @brief Evaluate the current position.
 * @return Score in centipawns from the side-to-move's perspective.
 */
int evaluate(const GameState& state);

} // namespace eval
} // namespace chess
