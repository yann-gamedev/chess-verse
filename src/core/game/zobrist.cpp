/**
 * @file zobrist.cpp
 * @brief Zobrist hashing implementation with PRNG-seeded random tables.
 *
 * Uses a simple but effective 64-bit PRNG (SplitMix64) seeded with a
 * fixed value for reproducibility. The seed choice doesn't affect engine
 * correctness — it only determines the specific random numbers used.
 */

#include "zobrist.hpp"

namespace chess {
namespace zobrist {

// Random number tables
static uint64_t pieceKeys[NUM_PIECES][NUM_SQUARES];
static uint64_t sideKey;
static uint64_t castlingKeys[16];     // 4-bit castling rights → 16 combinations
static uint64_t enPassantKeys[8];     // One per file

/**
 * @brief SplitMix64 PRNG — fast, simple, good distribution.
 * Used only during initialization.
 */
static uint64_t randState = 0x12345678DEADBEEFULL;

static uint64_t rand64() {
    randState += 0x9E3779B97F4A7C15ULL;
    uint64_t z = randState;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

void init() {
    // Reset PRNG for deterministic key generation
    randState = 0x12345678DEADBEEFULL;

    for (int p = 0; p < NUM_PIECES; ++p) {
        for (int sq = 0; sq < NUM_SQUARES; ++sq) {
            pieceKeys[p][sq] = rand64();
        }
    }

    sideKey = rand64();

    for (int cr = 0; cr < 16; ++cr) {
        castlingKeys[cr] = rand64();
    }

    for (int f = 0; f < 8; ++f) {
        enPassantKeys[f] = rand64();
    }
}

uint64_t piece(Piece p, Square sq) {
    return pieceKeys[p][sq];
}

uint64_t side() {
    return sideKey;
}

uint64_t castling(CastlingRight cr) {
    return castlingKeys[static_cast<int>(cr)];
}

uint64_t enPassant(File f) {
    return enPassantKeys[f];
}

} // namespace zobrist
} // namespace chess
