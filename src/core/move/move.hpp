#pragma once

/**
 * @file move.hpp
 * @brief Compact move representation using 16-bit encoding.
 *
 * Move encoding (16 bits):
 *   Bits  0-5:  From square (0-63)
 *   Bits  6-11: To square (0-63)
 *   Bits 12-15: Flags
 *
 * Flag encoding:
 *   0000 = Quiet move
 *   0001 = Double pawn push
 *   0010 = Kingside castle
 *   0011 = Queenside castle
 *   0100 = Capture
 *   0101 = En passant capture
 *   1000 = Knight promotion
 *   1001 = Bishop promotion
 *   1010 = Rook promotion
 *   1011 = Queen promotion
 *   1100 = Knight promotion capture
 *   1101 = Bishop promotion capture
 *   1110 = Rook promotion capture
 *   1111 = Queen promotion capture
 *
 * This encoding fits in a single 16-bit integer, enabling zero-allocation move lists.
 */

#include "../board/types.hpp"

namespace chess {

// ============================================================================
// Move Flags
// ============================================================================
enum MoveFlag : uint16_t {
    QUIET            = 0,
    DOUBLE_PAWN_PUSH = 1,
    KING_CASTLE      = 2,
    QUEEN_CASTLE     = 3,
    CAPTURE          = 4,
    EN_PASSANT       = 5,
    // 6, 7 unused
    KNIGHT_PROMO     = 8,
    BISHOP_PROMO     = 9,
    ROOK_PROMO       = 10,
    QUEEN_PROMO      = 11,
    KNIGHT_PROMO_CAP = 12,
    BISHOP_PROMO_CAP = 13,
    ROOK_PROMO_CAP   = 14,
    QUEEN_PROMO_CAP  = 15
};

// ============================================================================
// Move Class
// ============================================================================

class Move {
public:
    constexpr Move() : data_(0) {}

    constexpr Move(Square from, Square to, MoveFlag flags = QUIET)
        : data_(static_cast<uint16_t>(
            (static_cast<uint16_t>(flags) << 12) |
            (static_cast<uint16_t>(to) << 6) |
            static_cast<uint16_t>(from))) {}

    // Accessors
    constexpr Square from() const { return static_cast<Square>(data_ & 0x3F); }
    constexpr Square to() const { return static_cast<Square>((data_ >> 6) & 0x3F); }
    constexpr MoveFlag flags() const { return static_cast<MoveFlag>((data_ >> 12) & 0xF); }

    // Move classification
    constexpr bool isCapture() const { return flags() & 4; }
    constexpr bool isPromotion() const { return flags() & 8; }
    constexpr bool isCastle() const { return flags() == KING_CASTLE || flags() == QUEEN_CASTLE; }
    constexpr bool isEnPassant() const { return flags() == EN_PASSANT; }
    constexpr bool isDoublePawnPush() const { return flags() == DOUBLE_PAWN_PUSH; }
    constexpr bool isQuiet() const { return !isCapture() && !isPromotion(); }

    /**
     * @brief Get the promotion piece type (KNIGHT, BISHOP, ROOK, or QUEEN).
     * @pre isPromotion() == true
     */
    constexpr PieceType promotionType() const {
        // Bits 12-13 encode the promotion piece: 00=N, 01=B, 10=R, 11=Q
        return static_cast<PieceType>(KNIGHT + ((data_ >> 12) & 3));
    }

    // Comparison
    constexpr bool operator==(const Move& other) const { return data_ == other.data_; }
    constexpr bool operator!=(const Move& other) const { return data_ != other.data_; }

    // Null move check
    constexpr bool isNull() const { return data_ == 0; }

    // Raw data access (for transposition table storage)
    constexpr uint16_t raw() const { return data_; }
    static constexpr Move fromRaw(uint16_t raw) { Move m; m.data_ = raw; return m; }

    // Null move constant
    static constexpr Move none() { return Move(); }

private:
    uint16_t data_;
};

} // namespace chess
