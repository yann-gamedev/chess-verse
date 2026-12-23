/**
 * @file attacks.cpp
 * @brief Magic bitboard implementation for sliding piece attack generation.
 *
 * Uses "fancy" magic bitboards with fixed-size tables. Magic numbers are
 * precomputed constants (found via brute-force trial in engine development).
 * These particular magic numbers are well-known values used in many engines.
 */

#include "attacks.hpp"
#include "../board/bitboard.hpp"
#include <cstring>

namespace chess {
namespace attacks {

// ============================================================================
// Magic Bitboard Data Structures
// ============================================================================

struct Magic {
    Bitboard  mask;     // Relevant occupancy mask (excludes edge squares)
    Bitboard  magic;    // The magic number
    Bitboard* attacks;  // Pointer into the attack table
    int       shift;    // 64 - number of relevant bits
};

// Per-square magic entries
static Magic bishopMagics[NUM_SQUARES];
static Magic rookMagics[NUM_SQUARES];

// Attack tables (bishop uses ~5K entries, rook uses ~100K entries)
static Bitboard bishopTable[0x1480];  // Total entries for all bishop squares
static Bitboard rookTable[0x19000];   // Total entries for all rook squares

// ============================================================================
// Precomputed Magic Numbers
// ============================================================================
// These magic numbers are well-known values from the chess programming community.
// They were found via trial-and-error and produce collision-free mappings.

static constexpr Bitboard BISHOP_MAGICS[NUM_SQUARES] = {
    0x89a1121896040240ULL, 0x2004844802002010ULL, 0x2068080051921000ULL,
    0x62880a0220200808ULL, 0x0004042004000000ULL, 0x0100822043002008ULL,
    0xc00d000401002810ULL, 0x0080104100820420ULL, 0x4022024502000000ULL,
    0x0000800382044800ULL, 0x0000200200801000ULL, 0x8120002044100200ULL,
    0x0010000014184400ULL, 0x0009004210010802ULL, 0x0060040808020400ULL,
    0x0100440820420200ULL, 0x0020080080080080ULL, 0x0000404040040100ULL,
    0x0080008000400040ULL, 0x0001104000804008ULL, 0x0804020080040080ULL,
    0x0120200402082000ULL, 0x0400a10100820800ULL, 0x1004120040100209ULL,
    0x2080204008010008ULL, 0x0010040040808080ULL, 0x0480400080208000ULL,
    0x2002408024404000ULL, 0x0000201004100200ULL, 0x1020010020010020ULL,
    0x0020040020208020ULL, 0x0004100008000400ULL, 0x0200040004020080ULL,
    0x0020080010040080ULL, 0x0002040020020080ULL, 0x0020200020008080ULL,
    0x0008100800200080ULL, 0x0004008020020200ULL, 0x0000100040a01000ULL,
    0x0001000800010020ULL, 0x0020020008080080ULL, 0x0404040040008010ULL,
    0x0020040100100008ULL, 0x0100020080080080ULL, 0x2080010280880800ULL,
    0x0020020080080080ULL, 0x0200008200420020ULL, 0x4040040040820100ULL,
    0x0040100040200200ULL, 0x0600018801044020ULL, 0x2018800140088400ULL,
    0x0002000208080004ULL, 0x0004040020002008ULL, 0x0402008411000200ULL,
    0x0002040001002020ULL, 0x0000808142000400ULL, 0x0042200100100408ULL,
    0x0000100018004200ULL, 0x0000020804010080ULL, 0x0001010400020008ULL,
    0x0004010200080010ULL, 0x0001000420020010ULL, 0x0100010080840200ULL,
    0x0000080004001040ULL
};

static constexpr Bitboard ROOK_MAGICS[NUM_SQUARES] = {
    0x0080001020400080ULL, 0x0040001000200040ULL, 0x0080081000200080ULL,
    0x0080040800100080ULL, 0x0080020400080080ULL, 0x0080010200040080ULL,
    0x0080008001000200ULL, 0x0080002040800100ULL, 0x0000800020400080ULL,
    0x0000400020005000ULL, 0x0000801000200080ULL, 0x0000800800100080ULL,
    0x0000800400080080ULL, 0x0000800200040080ULL, 0x0000800100020080ULL,
    0x0000800040800100ULL, 0x0000208000400080ULL, 0x0000404000201000ULL,
    0x0000808010002000ULL, 0x0000808008001000ULL, 0x0000808004000800ULL,
    0x0000808002000400ULL, 0x0000010100020004ULL, 0x0000020000408104ULL,
    0x0000208080004000ULL, 0x0000200040005000ULL, 0x0000100080200080ULL,
    0x0000080080100080ULL, 0x0000040080080080ULL, 0x0000020080040080ULL,
    0x0000010080800200ULL, 0x0000800080004100ULL, 0x0000204000800080ULL,
    0x0000200040401000ULL, 0x0000100080802000ULL, 0x0000080080801000ULL,
    0x0000040080800800ULL, 0x0000020080800400ULL, 0x0000020001010004ULL,
    0x0000800040800100ULL, 0x0000204000808000ULL, 0x0000200040008080ULL,
    0x0000100020008080ULL, 0x0000080010008080ULL, 0x0000040008008080ULL,
    0x0000020004008080ULL, 0x0000010002008080ULL, 0x0000004081020004ULL,
    0x0000204000800080ULL, 0x0000200040008080ULL, 0x0000100020008080ULL,
    0x0000080010008080ULL, 0x0000040008008080ULL, 0x0000020004008080ULL,
    0x0000800100020080ULL, 0x0000800041000080ULL, 0x00FFFCDDFCED714AULL,
    0x007FFCDDFCED714AULL, 0x003FFFCDFFD88096ULL, 0x0000040810002101ULL,
    0x0001000204080011ULL, 0x0001000204000801ULL, 0x0001000082000401ULL,
    0x0001FFFAABFAD1A2ULL
};

// Number of relevant bits for each square (bishop)
static constexpr int BISHOP_RELEVANT_BITS[NUM_SQUARES] = {
    6, 5, 5, 5, 5, 5, 5, 6,
    5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 7, 7, 7, 7, 5, 5,
    5, 5, 7, 9, 9, 7, 5, 5,
    5, 5, 7, 9, 9, 7, 5, 5,
    5, 5, 7, 7, 7, 7, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5,
    6, 5, 5, 5, 5, 5, 5, 6
};

// Number of relevant bits for each square (rook)
static constexpr int ROOK_RELEVANT_BITS[NUM_SQUARES] = {
    12, 11, 11, 11, 11, 11, 11, 12,
    11, 10, 10, 10, 10, 10, 10, 11,
    11, 10, 10, 10, 10, 10, 10, 11,
    11, 10, 10, 10, 10, 10, 10, 11,
    11, 10, 10, 10, 10, 10, 10, 11,
    11, 10, 10, 10, 10, 10, 10, 11,
    11, 10, 10, 10, 10, 10, 10, 11,
    12, 11, 11, 11, 11, 11, 11, 12
};

// ============================================================================
// Ray-Casting (Slow Path — used only during initialization)
// ============================================================================

/**
 * @brief Compute the bishop's relevant occupancy mask for a square.
 * Excludes edge squares of each ray since the bishop always attacks
 * the edge square regardless of blockers.
 */
static Bitboard bishopMask(Square sq) {
    Bitboard mask = EMPTY_BB;
    int r = rankOf(sq), f = fileOf(sq);

    for (int dr = r + 1, df = f + 1; dr < 7 && df < 7; ++dr, ++df)
        mask |= squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
    for (int dr = r + 1, df = f - 1; dr < 7 && df > 0; ++dr, --df)
        mask |= squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
    for (int dr = r - 1, df = f + 1; dr > 0 && df < 7; --dr, ++df)
        mask |= squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
    for (int dr = r - 1, df = f - 1; dr > 0 && df > 0; --dr, --df)
        mask |= squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));

    return mask;
}

/**
 * @brief Compute the rook's relevant occupancy mask for a square.
 */
static Bitboard rookMask(Square sq) {
    Bitboard mask = EMPTY_BB;
    int r = rankOf(sq), f = fileOf(sq);

    for (int i = r + 1; i < 7; ++i)
        mask |= squareBB(makeSquare(static_cast<File>(f), static_cast<Rank>(i)));
    for (int i = r - 1; i > 0; --i)
        mask |= squareBB(makeSquare(static_cast<File>(f), static_cast<Rank>(i)));
    for (int i = f + 1; i < 7; ++i)
        mask |= squareBB(makeSquare(static_cast<File>(i), static_cast<Rank>(r)));
    for (int i = f - 1; i > 0; --i)
        mask |= squareBB(makeSquare(static_cast<File>(i), static_cast<Rank>(r)));

    return mask;
}

/**
 * @brief Compute actual bishop attacks for a given occupancy (slow ray-cast).
 */
static Bitboard bishopAttacksSlow(Square sq, Bitboard occupancy) {
    Bitboard attacks = EMPTY_BB;
    int r = rankOf(sq), f = fileOf(sq);

    for (int dr = r + 1, df = f + 1; dr <= 7 && df <= 7; ++dr, ++df) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int dr = r + 1, df = f - 1; dr <= 7 && df >= 0; ++dr, --df) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int dr = r - 1, df = f + 1; dr >= 0 && df <= 7; --dr, ++df) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int dr = r - 1, df = f - 1; dr >= 0 && df >= 0; --dr, --df) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(df), static_cast<Rank>(dr)));
        attacks |= b;
        if (b & occupancy) break;
    }

    return attacks;
}

/**
 * @brief Compute actual rook attacks for a given occupancy (slow ray-cast).
 */
static Bitboard rookAttacksSlow(Square sq, Bitboard occupancy) {
    Bitboard attacks = EMPTY_BB;
    int r = rankOf(sq), f = fileOf(sq);

    for (int i = r + 1; i <= 7; ++i) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(f), static_cast<Rank>(i)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int i = r - 1; i >= 0; --i) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(f), static_cast<Rank>(i)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int i = f + 1; i <= 7; ++i) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(i), static_cast<Rank>(r)));
        attacks |= b;
        if (b & occupancy) break;
    }
    for (int i = f - 1; i >= 0; --i) {
        Bitboard b = squareBB(makeSquare(static_cast<File>(i), static_cast<Rank>(r)));
        attacks |= b;
        if (b & occupancy) break;
    }

    return attacks;
}

/**
 * @brief Enumerate the n-th subset of a mask using Carry-Rippler trick.
 *
 * Given a mask and an index, this generates a unique subset of the mask's set bits.
 * Used to enumerate all possible blocker configurations during table initialization.
 */
static Bitboard indexToOccupancy(int index, int numBits, Bitboard mask) {
    Bitboard occupancy = EMPTY_BB;
    for (int i = 0; i < numBits; ++i) {
        int bit = bitboard::lsb(mask);
        mask &= mask - 1;  // Pop LSB
        if (index & (1 << i)) {
            occupancy |= (1ULL << bit);
        }
    }
    return occupancy;
}

// ============================================================================
// Initialization
// ============================================================================

/**
 * @brief Initialize magic bitboard tables for a specific piece type.
 *
 * For each square:
 * 1. Compute the occupancy mask (relevant squares for blocking)
 * 2. Enumerate all possible occupancy subsets
 * 3. For each subset, compute actual attacks via ray-casting
 * 4. Store in table using magic number indexing
 */
static void initMagics(Magic* magics, Bitboard* table,
                       const Bitboard* magicNumbers, const int* relevantBits,
                       bool isBishop) {
    Bitboard* currentTable = table;

    for (int sq = 0; sq < NUM_SQUARES; ++sq) {
        auto s = static_cast<Square>(sq);

        // Set up the magic entry
        magics[sq].mask  = isBishop ? bishopMask(s) : rookMask(s);
        magics[sq].magic = magicNumbers[sq];
        magics[sq].shift = 64 - relevantBits[sq];
        magics[sq].attacks = currentTable;

        int numBits = relevantBits[sq];
        int numEntries = 1 << numBits;

        // Enumerate all occupancy subsets and fill the table
        for (int i = 0; i < numEntries; ++i) {
            Bitboard occ = indexToOccupancy(i, numBits, magics[sq].mask);
            int index = static_cast<int>((occ * magics[sq].magic) >> magics[sq].shift);

            magics[sq].attacks[index] = isBishop
                ? bishopAttacksSlow(s, occ)
                : rookAttacksSlow(s, occ);
        }

        currentTable += numEntries;
    }
}

void init() {
    initMagics(bishopMagics, bishopTable, BISHOP_MAGICS,
               BISHOP_RELEVANT_BITS, true);
    initMagics(rookMagics, rookTable, ROOK_MAGICS,
               ROOK_RELEVANT_BITS, false);
}

// ============================================================================
// Runtime Attack Lookups (O(1))
// ============================================================================

Bitboard bishopAttacks(Square sq, Bitboard occupancy) {
    const Magic& m = bishopMagics[sq];
    return m.attacks[((occupancy & m.mask) * m.magic) >> m.shift];
}

Bitboard rookAttacks(Square sq, Bitboard occupancy) {
    const Magic& m = rookMagics[sq];
    return m.attacks[((occupancy & m.mask) * m.magic) >> m.shift];
}

Bitboard pieceAttacks(PieceType pt, Square sq, Bitboard occupancy) {
    switch (pt) {
        case KNIGHT: return bitboard::KNIGHT_ATTACKS[sq];
        case BISHOP: return bishopAttacks(sq, occupancy);
        case ROOK:   return rookAttacks(sq, occupancy);
        case QUEEN:  return queenAttacks(sq, occupancy);
        case KING:   return bitboard::KING_ATTACKS[sq];
        default:     return EMPTY_BB;  // Pawns handled separately
    }
}

bool isSquareAttackedBy(Square sq, Color attacker,
                        const Bitboard* pieceBBs, Bitboard occupancy) {
    // Check each piece type that could attack this square.
    // We use a "super-piece" approach: from the target square,
    // generate attacks as if our piece were there, then check
    // if any enemy piece of that type is on those squares.

    // Pawn attacks: check if an enemy pawn is on a square that attacks 'sq'
    if (bitboard::PAWN_ATTACKS[~attacker][sq] & pieceBBs[makePiece(attacker, PAWN)])
        return true;

    // Knight attacks
    if (bitboard::KNIGHT_ATTACKS[sq] & pieceBBs[makePiece(attacker, KNIGHT)])
        return true;

    // Bishop/Queen diagonal attacks
    Bitboard diag = bishopAttacks(sq, occupancy);
    if (diag & (pieceBBs[makePiece(attacker, BISHOP)] | pieceBBs[makePiece(attacker, QUEEN)]))
        return true;

    // Rook/Queen straight attacks
    Bitboard straight = rookAttacks(sq, occupancy);
    if (straight & (pieceBBs[makePiece(attacker, ROOK)] | pieceBBs[makePiece(attacker, QUEEN)]))
        return true;

    // King attacks
    if (bitboard::KING_ATTACKS[sq] & pieceBBs[makePiece(attacker, KING)])
        return true;

    return false;
}

} // namespace attacks
} // namespace chess
