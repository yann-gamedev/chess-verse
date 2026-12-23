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
constexpr int MATE_SCORE = 100000;
constexpr int DRAW_SCORE = 0;

/**
 * @brief Evaluate the current position.
 * @return Score in centipawns from the side-to-move's perspective.
 */
int evaluate(const GameState& state);

} // namespace eval
} // namespace chess
