#pragma once

/**
 * @file movelist.hpp
 * @brief Stack-allocated move list for zero-allocation move generation.
 *
 * Chess positions have at most ~218 legal moves (theoretical max).
 * We allocate 256 slots on the stack to avoid heap allocation during search.
 * Each MoveList also stores a score per move for move ordering.
 */

#include "move.hpp"
#include <cassert>
#include <utility>

namespace chess {

class MoveList {
public:
    static constexpr int MAX_MOVES = 256;

    MoveList() : size_(0) {}

    /** @brief Add a move to the list. */
    void push(Move move) {
        assert(size_ < MAX_MOVES);
        moves_[size_] = move;
        scores_[size_] = 0;
        size_++;
    }

    /** @brief Get the number of moves in the list. */
    int size() const { return size_; }

    /** @brief Check if the list is empty. */
    bool empty() const { return size_ == 0; }

    /** @brief Access a move by index. */
    Move operator[](int i) const {
        assert(i >= 0 && i < size_);
        return moves_[i];
    }

    /** @brief Get/set the score for a move (used in move ordering). */
    int score(int i) const { return scores_[i]; }
    void setScore(int i, int s) { scores_[i] = s; }

    /**
     * @brief Swap the move with the highest score to position 'start'.
     *
     * Used for incremental sorting during search: pick the best move
     * without fully sorting the entire list (selection sort approach).
     * This is faster than std::sort when we often get a beta cutoff early.
     */
    void pickBest(int start) {
        int bestIdx = start;
        int bestScore = scores_[start];

        for (int i = start + 1; i < size_; ++i) {
            if (scores_[i] > bestScore) {
                bestScore = scores_[i];
                bestIdx = i;
            }
        }

        if (bestIdx != start) {
            std::swap(moves_[start], moves_[bestIdx]);
            std::swap(scores_[start], scores_[bestIdx]);
        }
    }

    /** @brief Check if a specific move is in the list. */
    bool contains(Move move) const {
        for (int i = 0; i < size_; ++i) {
            if (moves_[i] == move) return true;
        }
        return false;
    }

    /** @brief Clear the list. */
    void clear() { size_ = 0; }

    // Iterator support for range-based for loops
    const Move* begin() const { return moves_; }
    const Move* end() const { return moves_ + size_; }

private:
    Move moves_[MAX_MOVES];
    int scores_[MAX_MOVES];
    int size_;
};

} // namespace chess
