#pragma once

/**
 * @file search.hpp
 * @brief Search algorithm: Iterative Deepening Alpha-Beta with Quiescence.
 *
 * The search is the "brain" of the engine. Given a position, it explores
 * the game tree to find the best move.
 *
 * Components:
 * - Iterative Deepening: Search depth 1, then 2, then 3... until time runs out
 * - Alpha-Beta: Prune branches that can't improve on the current best
 * - Quiescence: At leaf nodes, continue searching captures to avoid
 *   evaluating tactically unstable positions
 * - Transposition Table: Cache and reuse previously computed results
 * - Move Ordering: Try the most promising moves first for better pruning
 */

#include "../../core/game/gamestate.hpp"
#include "../../core/move/move.hpp"
#include "../transposition/tt.hpp"
#include "../ordering/moveorder.hpp"
#include <atomic>
#include <cstdint>
#include <string>

namespace chess {

/**
 * @brief Search result containing the best move and its score.
 */
struct SearchResult {
    Move bestMove;
    int score;
    int depth;
    uint64_t nodes;     // Total nodes searched
    int64_t timeMs;     // Time spent in milliseconds
};

/**
 * @brief Search parameters / limits.
 */
struct SearchLimits {
    int maxDepth = 64;        // Maximum depth to search
    int64_t moveTimeMs = 0;   // Time limit per move (0 = unlimited)
    bool infinite = false;     // Search until stopped
};

/**
 * @brief Format a score for UCI: "cp N", or "mate N" with N in full moves
 * (negative if the side to move is being mated).
 */
std::string scoreToUCI(int score);

class Search {
public:
    Search();

    /**
     * @brief Find the best move for the current position.
     * @param state The current game state.
     * @param limits Search constraints (depth, time).
     * @return SearchResult with best move and score.
     */
    SearchResult findBestMove(GameState& state, const SearchLimits& limits);

    /**
     * @brief Stop the search (can be called from another thread).
     *
     * The request stays pending until clearStop(), so a stop that arrives before
     * the search thread has started is not lost.
     */
    void stop() { stopRequested_ = true; }

    /** @brief Withdraw a stop request. Call only while no search is running. */
    void clearStop() { stopRequested_ = false; }

    /** @brief True if stop() was called and not yet cleared. */
    bool stopRequested() const { return stopRequested_.load(std::memory_order_relaxed); }

    /**
     * @brief Clear all search state (TT, killers, history).
     */
    void clear();

    /** @brief Get a reference to the TT for UCI hashfull reporting. */
    const TranspositionTable& tt() const { return tt_; }

    /** @brief Set transposition table size in MB. */
    void setHashSize(size_t sizeMB) { tt_.resize(sizeMB); }

    static constexpr int MAX_DEPTH = 64;

private:
    TranspositionTable tt_;
    MoveOrderer orderer_;

    // Search state
    std::atomic<bool> stopRequested_;  // Set by stop(), possibly from another thread
    bool timeUp_;                      // Set by checkTime(), reset for every search
    uint64_t nodes_;
    int64_t startTime_;
    int64_t timeLimitMs_;

    // Principal Variation tracking
    // (leaf nodes sit at ply == depth, so MAX_DEPTH itself is a valid index)
    Move pvTable_[MAX_DEPTH + 1][MAX_DEPTH + 1];
    int pvLength_[MAX_DEPTH + 1];

    /**
     * @brief Alpha-Beta search with fail-soft.
     *
     * @param state Current game state.
     * @param depth Remaining depth to search.
     * @param alpha Lower bound of the search window.
     * @param beta Upper bound of the search window.
     * @param ply Distance from root (for killer move indexing).
     * @return Score in centipawns.
     */
    int alphaBeta(GameState& state, int depth, int alpha, int beta, int ply);

    /**
     * @brief Quiescence search: continue searching captures at leaf nodes.
     *
     * Prevents the horizon effect by ensuring we don't evaluate positions
     * in the middle of a capture sequence. When in check, all evasions are
     * searched instead, so checkmates at the leaves are recognized.
     */
    int quiescence(GameState& state, int alpha, int beta, int ply);

    /**
     * @brief Count a node and, every 2048 nodes, stop the search if time is up.
     */
    void countNode();

    /** @brief True if the current search must unwind. */
    bool isStopped() const { return timeUp_ || stopRequested(); }

    /** @brief Stop the search if the time limit has been reached. */
    void checkTime();

    /**
     * @brief Get current time in milliseconds.
     */
    static int64_t currentTimeMs();
};

} // namespace chess
