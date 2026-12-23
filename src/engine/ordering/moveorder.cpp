/**
 * @file moveorder.cpp
 * @brief Move ordering implementation.
 */

#include "moveorder.hpp"
#include "../../engine/evaluation/pst.hpp"
#include <cstring>
#include <algorithm>

namespace chess {

// ============================================================================
// MVV-LVA Table
// ============================================================================

/**
 * MVV-LVA (Most Valuable Victim - Least Valuable Attacker)
 *
 * The idea: capturing a queen with a pawn is almost certainly better
 * than capturing a pawn with a queen. So we score captures by:
 *   score = victim_value * 10 - attacker_value
 *
 * This ensures high-value victims are tried first, and among captures
 * of the same victim, the lowest-value attacker goes first.
 */
static constexpr int MVV_LVA_VALUES[NUM_PIECE_TYPES] = {
    1, 3, 3, 5, 9, 100  // P, N, B, R, Q, K
};

int MoveOrderer::mvvLva(PieceType attacker, PieceType victim) {
    return MVV_LVA_VALUES[victim] * 10 - MVV_LVA_VALUES[attacker];
}

// ============================================================================
// Constructor / Clear
// ============================================================================

MoveOrderer::MoveOrderer() {
    clear();
}

void MoveOrderer::clear() {
    std::memset(killers_, 0, sizeof(killers_));
    std::memset(history_, 0, sizeof(history_));
}

// ============================================================================
// Move Scoring
// ============================================================================

void MoveOrderer::scoreMoves(MoveList& moves, const Board& board,
                              Move hashMove, int ply) const {
    for (int i = 0; i < moves.size(); ++i) {
        Move move = moves[i];
        int score = 0;

        // 1. Hash move gets highest priority
        if (move == hashMove) {
            score = HASH_MOVE_SCORE;
        }
        // 2. Captures: score by MVV-LVA
        else if (move.isCapture()) {
            PieceType attacker = typeOf(board.pieceAt(move.from()));
            PieceType victim;

            if (move.isEnPassant()) {
                victim = PAWN;
            } else {
                victim = typeOf(board.pieceAt(move.to()));
            }

            score = CAPTURE_BASE + mvvLva(attacker, victim);

            // Promotions in captures get extra bonus
            if (move.isPromotion()) {
                score += PIECE_VALUES[move.promotionType()];
            }
        }
        // 3. Non-capture promotions
        else if (move.isPromotion()) {
            score = CAPTURE_BASE + PIECE_VALUES[move.promotionType()];
        }
        // 4. Killer moves
        else if (ply < MAX_PLY && move == killers_[ply][0]) {
            score = KILLER1_SCORE;
        }
        else if (ply < MAX_PLY && move == killers_[ply][1]) {
            score = KILLER2_SCORE;
        }
        // 5. History heuristic for remaining quiet moves
        else {
            Color c = board.sideToMove();
            score = history_[c][move.from()][move.to()];
        }

        moves.setScore(i, score);
    }
}

// ============================================================================
// Killer Moves
// ============================================================================

void MoveOrderer::addKillerMove(Move move, int ply) {
    if (ply >= MAX_PLY) return;
    if (move.isCapture()) return;  // Only store quiet killer moves

    // Shift: slot 0 → slot 1, new move → slot 0
    if (killers_[ply][0] != move) {
        killers_[ply][1] = killers_[ply][0];
        killers_[ply][0] = move;
    }
}

// ============================================================================
// History Heuristic
// ============================================================================

void MoveOrderer::addHistory(Color color, Move move, int depth) {
    if (move.isCapture()) return;  // Only for quiet moves

    // Depth-squared bonus (deeper cutoffs are more significant)
    history_[color][move.from()][move.to()] += depth * depth;

    // Prevent overflow by aging all history values
    if (history_[color][move.from()][move.to()] > 1000000) {
        for (int f = 0; f < NUM_SQUARES; ++f) {
            for (int t = 0; t < NUM_SQUARES; ++t) {
                history_[color][f][t] /= 2;
            }
        }
    }
}

} // namespace chess
