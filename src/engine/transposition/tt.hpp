#pragma once

/**
 * @file tt.hpp
 * @brief Transposition Table (TT) for caching search results.
 *
 * The TT stores previously computed search results keyed by position hash.
 * When the search encounters a position it has seen before at sufficient
 * depth, it can reuse the stored result instead of re-searching.
 *
 * Entry types:
 * - EXACT: The stored score is the exact minimax value
 * - ALPHA: The stored score is an upper bound (failed low)
 * - BETA:  The stored score is a lower bound (failed high / caused cutoff)
 *
 * Replacement: Always-replace scheme (simplest, works well in practice).
 */

#include "../../core/board/types.hpp"
#include "../../core/move/move.hpp"
#include <cstdint>
#include <vector>

namespace chess {

enum TTFlag : uint8_t {
    TT_NONE  = 0,
    TT_EXACT = 1,
    TT_ALPHA = 2,  // Upper bound
    TT_BETA  = 3   // Lower bound
};

/**
 * @brief A single transposition table entry.
 * Packed to 16 bytes for cache efficiency.
 */
struct TTEntry {
    uint64_t key;       // Full Zobrist hash (for collision detection)
    int16_t  score;     // Search score
    int16_t  depth;     // Depth of search
    uint16_t bestMove;  // Best move (raw 16-bit encoding)
    uint8_t  flag;      // TT_EXACT, TT_ALPHA, or TT_BETA
    uint8_t  age;       // Generation counter (for aging entries)
};

class TranspositionTable {
public:
    /**
     * @brief Construct a TT with the given size in MB.
     */
    explicit TranspositionTable(size_t sizeMB = 64);

    /**
     * @brief Resize the table (clears all entries).
     */
    void resize(size_t sizeMB);

    /**
     * @brief Clear all entries.
     */
    void clear();

    /**
     * @brief Store a search result in the table.
     */
    void store(uint64_t key, int depth, int score,
               TTFlag flag, Move bestMove);

    /**
     * @brief Probe the table for a position.
     * @param key Position hash.
     * @param entry Output: the found entry (if any).
     * @return true if a matching entry was found.
     */
    bool probe(uint64_t key, TTEntry& entry) const;

    /**
     * @brief Get the best move stored for a position (for move ordering).
     * @return Move::none() if no entry found.
     */
    Move getBestMove(uint64_t key) const;

    /**
     * @brief Increment the age counter (called each new search).
     */
    void newSearch() { age_++; }

    /**
     * @brief Get hash table utilization (permille, 0-1000).
     */
    int hashfull() const;

private:
    std::vector<TTEntry> table_;
    size_t numEntries_;
    uint8_t age_;

    size_t index(uint64_t key) const {
        return static_cast<size_t>(key % numEntries_);
    }
};

} // namespace chess
