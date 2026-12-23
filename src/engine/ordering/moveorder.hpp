#pragma once

/**
 * @file moveorder.hpp
 * @brief Move ordering for search efficiency.
 *
 * Good move ordering dramatically improves alpha-beta pruning efficiency.
 * The best case (perfect ordering) prunes the tree from O(b^d) to O(b^(d/2)).
 *
 * Ordering priority:
 * 1. Hash move (from transposition table) — highest priority
 * 2. Captures ordered by MVV-LVA (Most Valuable Victim - Least Valuable Attacker)
 * 3. Killer moves (quiet moves that caused beta cutoffs at the same depth)
 * 4. History heuristic (frequency of cutoffs for each from-to combination)
 * 5. Remaining quiet moves
 */

#include "../../core/move/movelist.hpp"
#include "../../core/board/board.hpp"
#include "../../core/move/move.hpp"

namespace chess {

class MoveOrderer {
public:
    MoveOrderer();

    /**
     * @brief Score all moves in the list for ordering.
     * @param moves The move list to score.
     * @param board The current board position.
     * @param hashMove Best move from TT (if any).
     * @param ply Current search ply (for killer move indexing).
     */
    void scoreMoves(MoveList& moves, const Board& board,
                    Move hashMove, int ply) const;

    /**
     * @brief Record a killer move (quiet move that caused a beta cutoff).
     */
    void addKillerMove(Move move, int ply);

    /**
     * @brief Update history counter for a move that caused a cutoff.
     */
    void addHistory(Color color, Move move, int depth);

    /**
     * @brief Clear all heuristic data (call at start of new game).
     */
    void clear();

    static constexpr int MAX_PLY = 128;

private:
    // Score constants (higher = tried first)
    static constexpr int HASH_MOVE_SCORE  = 10000000;
    static constexpr int CAPTURE_BASE     = 5000000;
    static constexpr int KILLER1_SCORE    = 900000;
    static constexpr int KILLER2_SCORE    = 800000;

    // Killer moves: two slots per ply
    Move killers_[MAX_PLY][2];

    // History heuristic: indexed by [color][from][to]
    int history_[NUM_COLORS][NUM_SQUARES][NUM_SQUARES];

    /**
     * @brief MVV-LVA score for captures.
     * Higher victim value and lower attacker value = higher score.
     */
    static int mvvLva(PieceType attacker, PieceType victim);
};

} // namespace chess
