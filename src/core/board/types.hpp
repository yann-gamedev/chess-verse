#pragma once

/**
 * @file types.hpp
 * @brief Fundamental chess types used throughout the engine.
 *
 * Defines squares, colors, piece types, files, ranks, and the Bitboard type.
 * Uses a Little-Endian Rank-File (LERF) mapping:
 *   a1 = 0, b1 = 1, ..., h1 = 7, a2 = 8, ..., h8 = 63
 */

#include <cstdint>
#include <string>

namespace chess {

// ============================================================================
// Bitboard: a 64-bit integer representing a set of squares
// ============================================================================
using Bitboard = uint64_t;

constexpr Bitboard EMPTY_BB = 0ULL;
constexpr Bitboard FULL_BB  = ~0ULL;

// ============================================================================
// Square: 0..63 in LERF order (a1=0, h8=63)
// ============================================================================
enum Square : int {
    A1, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8,
    NO_SQUARE = 64,
    NUM_SQUARES = 64
};

// ============================================================================
// File and Rank
// ============================================================================
enum File : int { FILE_A, FILE_B, FILE_C, FILE_D, FILE_E, FILE_F, FILE_G, FILE_H, NUM_FILES = 8 };
enum Rank : int { RANK_1, RANK_2, RANK_3, RANK_4, RANK_5, RANK_6, RANK_7, RANK_8, NUM_RANKS = 8 };

constexpr File fileOf(Square sq) { return static_cast<File>(sq & 7); }
constexpr Rank rankOf(Square sq) { return static_cast<Rank>(sq >> 3); }
constexpr Square makeSquare(File f, Rank r) { return static_cast<Square>((r << 3) | f); }

// File and rank bitmasks
constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
constexpr Bitboard FILE_B_BB = FILE_A_BB << 1;
constexpr Bitboard FILE_C_BB = FILE_A_BB << 2;
constexpr Bitboard FILE_D_BB = FILE_A_BB << 3;
constexpr Bitboard FILE_E_BB = FILE_A_BB << 4;
constexpr Bitboard FILE_F_BB = FILE_A_BB << 5;
constexpr Bitboard FILE_G_BB = FILE_A_BB << 6;
constexpr Bitboard FILE_H_BB = FILE_A_BB << 7;

constexpr Bitboard RANK_1_BB = 0x00000000000000FFULL;
constexpr Bitboard RANK_2_BB = RANK_1_BB << 8;
constexpr Bitboard RANK_3_BB = RANK_1_BB << 16;
constexpr Bitboard RANK_4_BB = RANK_1_BB << 24;
constexpr Bitboard RANK_5_BB = RANK_1_BB << 32;
constexpr Bitboard RANK_6_BB = RANK_1_BB << 40;
constexpr Bitboard RANK_7_BB = RANK_1_BB << 48;
constexpr Bitboard RANK_8_BB = RANK_1_BB << 56;

constexpr Bitboard fileBB(File f) { return FILE_A_BB << f; }
constexpr Bitboard rankBB(Rank r) { return RANK_1_BB << (r * 8); }

// ============================================================================
// Color
// ============================================================================
enum Color : int { WHITE, BLACK, NUM_COLORS = 2 };

constexpr Color operator~(Color c) { return static_cast<Color>(c ^ 1); }

// ============================================================================
// Piece Types
// ============================================================================
enum PieceType : int {
    PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING,
    NO_PIECE_TYPE,
    NUM_PIECE_TYPES = 6
};

// ============================================================================
// Piece = Color + PieceType (encoded as color * 6 + type)
// ============================================================================
enum Piece : int {
    W_PAWN, W_KNIGHT, W_BISHOP, W_ROOK, W_QUEEN, W_KING,
    B_PAWN, B_KNIGHT, B_BISHOP, B_ROOK, B_QUEEN, B_KING,
    NO_PIECE,
    NUM_PIECES = 12
};

constexpr Piece makePiece(Color c, PieceType pt) {
    return static_cast<Piece>(c * 6 + pt);
}
constexpr Color colorOf(Piece p) { return static_cast<Color>(p / 6); }
constexpr PieceType typeOf(Piece p) { return static_cast<PieceType>(p % 6); }

// Character representation for pieces (uppercase=White, lowercase=Black)
constexpr char PIECE_CHARS[] = "PNBRQKpnbrqk ";

// ============================================================================
// Castling Rights (4-bit flags)
// ============================================================================
enum CastlingRight : int {
    NO_CASTLING  = 0,
    WHITE_OO     = 1,  // White kingside
    WHITE_OOO    = 2,  // White queenside
    BLACK_OO     = 4,  // Black kingside
    BLACK_OOO    = 8,  // Black queenside
    ALL_CASTLING = 15
};

constexpr CastlingRight operator|(CastlingRight a, CastlingRight b) {
    return static_cast<CastlingRight>(static_cast<int>(a) | static_cast<int>(b));
}
constexpr CastlingRight operator&(CastlingRight a, CastlingRight b) {
    return static_cast<CastlingRight>(static_cast<int>(a) & static_cast<int>(b));
}
constexpr CastlingRight operator~(CastlingRight cr) {
    return static_cast<CastlingRight>(~static_cast<int>(cr) & 15);
}
inline CastlingRight& operator|=(CastlingRight& a, CastlingRight b) {
    return a = a | b;
}
inline CastlingRight& operator&=(CastlingRight& a, CastlingRight b) {
    return a = a & b;
}

// ============================================================================
// Direction offsets (for shift operations on bitboards)
// ============================================================================
enum Direction : int {
    NORTH =  8,
    SOUTH = -8,
    EAST  =  1,
    WEST  = -1,
    NORTH_EAST = 9,
    NORTH_WEST = 7,
    SOUTH_EAST = -7,
    SOUTH_WEST = -9
};

// ============================================================================
// Square arithmetic
// ============================================================================
constexpr Square operator+(Square sq, Direction d) {
    return static_cast<Square>(static_cast<int>(sq) + static_cast<int>(d));
}
constexpr Square operator-(Square sq, Direction d) {
    return static_cast<Square>(static_cast<int>(sq) - static_cast<int>(d));
}
inline Square& operator+=(Square& sq, Direction d) {
    return sq = sq + d;
}

// Square validity
constexpr bool isValidSquare(int sq) { return sq >= 0 && sq < 64; }

// ============================================================================
// Bit manipulation for squares <-> bitboards
// ============================================================================
constexpr Bitboard squareBB(Square sq) { return 1ULL << sq; }

} // namespace chess
