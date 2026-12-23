#pragma once

/**
 * @file board.hpp
 * @brief Board representation using bitboards.
 *
 * The Board class stores the chess position as 12 bitboards (one per piece-color
 * combination), plus metadata: side to move, castling rights, en passant square,
 * and move counters.
 *
 * Design: The Board is a pure data structure with accessors and mutators.
 * Game logic (make/unmake, legality) lives in GameState.
 */

#include "types.hpp"
#include <string>

namespace chess {

class Board {
public:
    Board();

    // ========================================================================
    // Setup
    // ========================================================================

    /**
     * @brief Set the board to the standard starting position.
     */
    void setStartPosition();

    /**
     * @brief Set the board from a FEN string (syntax only; see GameState for legality).
     * @return true if parsing succeeded. On failure the board is unchanged.
     */
    bool setFromFEN(const std::string& fen);

    /**
     * @brief Export current position as a FEN string.
     */
    std::string toFEN() const;

    // ========================================================================
    // Piece Access
    // ========================================================================

    /** @brief Get bitboard for a specific piece (e.g., W_PAWN). */
    Bitboard pieces(Piece p) const { return pieceBBs_[p]; }

    /** @brief Get bitboard for a piece type of a given color. */
    Bitboard pieces(Color c, PieceType pt) const { return pieceBBs_[makePiece(c, pt)]; }

    /** @brief Get bitboard of all pieces of a given color. */
    Bitboard colorBB(Color c) const { return colorBBs_[c]; }

    /** @brief Get bitboard of all occupied squares. */
    Bitboard occupancy() const { return colorBBs_[WHITE] | colorBBs_[BLACK]; }

    /** @brief Get the piece on a given square (NO_PIECE if empty). */
    Piece pieceAt(Square sq) const { return mailbox_[sq]; }

    /** @brief Get a raw pointer to the piece bitboard array (for attack checks). */
    const Bitboard* pieceBBArray() const { return pieceBBs_; }

    // ========================================================================
    // Piece Mutation
    // ========================================================================

    /** @brief Place a piece on a square. */
    void setPiece(Square sq, Piece piece);

    /** @brief Remove a piece from a square. */
    void removePiece(Square sq);

    /** @brief Move a piece from one square to another (no validation). */
    void movePiece(Square from, Square to);

    // ========================================================================
    // Position Metadata
    // ========================================================================

    Color sideToMove() const { return sideToMove_; }
    void setSideToMove(Color c) { sideToMove_ = c; }
    void flipSideToMove() { sideToMove_ = ~sideToMove_; }

    CastlingRight castlingRights() const { return castlingRights_; }
    void setCastlingRights(CastlingRight cr) { castlingRights_ = cr; }

    Square enPassantSquare() const { return enPassantSq_; }
    void setEnPassantSquare(Square sq) { enPassantSq_ = sq; }

    int halfmoveClock() const { return halfmoveClock_; }
    void setHalfmoveClock(int h) { halfmoveClock_ = h; }

    int fullmoveNumber() const { return fullmoveNumber_; }
    void setFullmoveNumber(int f) { fullmoveNumber_ = f; }

    // ========================================================================
    // King Utility
    // ========================================================================

    /** @brief Get the square of the king for a given color. */
    Square kingSquare(Color c) const;

    /** @brief Check if the king of the given color is in check. */
    bool isInCheck(Color c) const;

    // ========================================================================
    // Display
    // ========================================================================

    /** @brief Print the board to stdout in a human-readable format. */
    void print() const;

    /** @brief Get a string representation of the board. */
    std::string toString() const;

    // ========================================================================
    // Validation
    // ========================================================================

    /** @brief Basic board consistency check (for debugging). */
    bool isConsistent() const;

private:
    // 12 bitboards: one per piece type per color
    Bitboard pieceBBs_[NUM_PIECES];

    // 2 occupancy bitboards: one per color
    Bitboard colorBBs_[NUM_COLORS];

    // Mailbox (redundant, for O(1) piece-at-square lookup)
    Piece mailbox_[NUM_SQUARES];

    // Position metadata
    Color sideToMove_;
    CastlingRight castlingRights_;
    Square enPassantSq_;
    int halfmoveClock_;
    int fullmoveNumber_;

    /** @brief Clear the entire board state. */
    void clear();
};

} // namespace chess
