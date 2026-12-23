/**
 * @file attacks.cpp
 * @brief Magic bitboard implementation for sliding piece attack generation.
 *
 * Uses "fancy" magic bitboards with fixed-size tables. Magic numbers are
 * precomputed constants (found via brute-force trial).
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
// Found via trial-and-error; each must map every blocker subset without collisions.
// BitboardTest.*MatchRayCast verifies both tables against plain ray-casting.

static constexpr Bitboard BISHOP_MAGICS[NUM_SQUARES] = {
    0x0102080801040220ULL, 0x02044490820a0142ULL, 0x1004010a02010000ULL,
    0x005c041088200000ULL, 0x1051104101000015ULL, 0x1012082208800a99ULL,
    0x280402010c210000ULL, 0x9042402208200423ULL, 0x0210202011830100ULL,
    0x0002900408004440ULL, 0x010090008600441aULL, 0x00e0082080220804ULL,
    0x8020040420000000ULL, 0x001700881441104aULL, 0x8010440208220900ULL,
    0x2000010303108202ULL, 0x0808024008094400ULL, 0x0102c60828181180ULL,
    0x0008001308006080ULL, 0x0484810802004101ULL, 0xc464008984a01220ULL,
    0x4001000201030180ULL, 0x4101008208420200ULL, 0x040e000880a28800ULL,
    0xa120082044504400ULL, 0x0010100422020203ULL, 0x0000221050140140ULL,
    0x00a0048188008010ULL, 0x0180802042020040ULL, 0x6030104042080202ULL,
    0x0004008014138406ULL, 0x0024028000220100ULL, 0x0018020802102040ULL,
    0x1006410421a00800ULL, 0x0000509001880441ULL, 0x0080200500480108ULL,
    0x4504200200812080ULL, 0x4010105240820100ULL, 0x0010040900c98292ULL,
    0x4148004191044200ULL, 0x00013010100a0608ULL, 0x2048880872048800ULL,
    0x107200a224200801ULL, 0x402901c012049040ULL, 0x0100100200613200ULL,
    0x0221020800400204ULL, 0x2020820a0a440208ULL, 0x2818a48300400201ULL,
    0x0411008260202410ULL, 0x0800820801240200ULL, 0x50020d0411141000ULL,
    0x8800000420880002ULL, 0x0810011042120002ULL, 0x0104042950010001ULL,
    0xc220120408008432ULL, 0x00a0160c01042104ULL, 0x2000140088085800ULL,
    0x1200004202101308ULL, 0x00800040a2051000ULL, 0x0030000981840409ULL,
    0x0090001141050100ULL, 0x0200062020461080ULL, 0x01084182220a020cULL,
    0x00400440b0810304ULL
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
