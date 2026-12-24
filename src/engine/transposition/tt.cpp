/**
 * @file tt.cpp
 * @brief Transposition Table implementation.
 */

#include "tt.hpp"
#include <cstring>
#include <algorithm>

namespace chess {

TranspositionTable::TranspositionTable(size_t sizeMB)
    : age_(0) {
    resize(sizeMB);
}

void TranspositionTable::resize(size_t sizeMB) {
    size_t bytes = sizeMB * 1024 * 1024;
    numEntries_ = bytes / sizeof(TTEntry);
    if (numEntries_ < 1) numEntries_ = 1;

    table_.resize(numEntries_);
    clear();
}

void TranspositionTable::clear() {
    std::fill(table_.begin(), table_.end(), TTEntry{});
    age_ = 0;
}

void TranspositionTable::store(uint64_t key, int depth, int score,
                                TTFlag flag, Move bestMove) {
    size_t idx = index(key);
    TTEntry& entry = table_[idx];

    // Always-replace with age preference:
    // Replace if empty, same position (deeper search), or older generation
    bool shouldReplace = (entry.flag == TT_NONE) ||
                         (entry.key == key) ||
                         (entry.age != age_) ||
                         (depth >= entry.depth);

    if (!shouldReplace) return;

    entry.key  = key;
    entry.depth = static_cast<int16_t>(depth);
    entry.score = static_cast<int16_t>(score);
    entry.flag  = static_cast<uint8_t>(flag);
    entry.bestMove = bestMove.raw();
    entry.age   = age_;
}

bool TranspositionTable::probe(uint64_t key, TTEntry& entry) const {
    size_t idx = index(key);
    const TTEntry& stored = table_[idx];

    if (stored.key == key && stored.flag != TT_NONE) {
        entry = stored;
        return true;
    }
    return false;
}

Move TranspositionTable::getBestMove(uint64_t key) const {
    size_t idx = index(key);
    const TTEntry& entry = table_[idx];

    if (entry.key == key && entry.flag != TT_NONE && entry.bestMove != 0) {
        return Move::fromRaw(entry.bestMove);
    }
    return Move::none();
}

int TranspositionTable::hashfull() const {
    // Sample the first 1000 entries to estimate utilization
    int used = 0;
    int samples = static_cast<int>(std::min<size_t>(1000, numEntries_));

    for (int i = 0; i < samples; ++i) {
        if (table_[i].flag != TT_NONE && table_[i].age == age_) {
            used++;
        }
    }

    return used * 1000 / samples;
}

} // namespace chess
