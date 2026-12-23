#pragma once

/**
 * @file gamestate.hpp
 * @brief Complete game state with make/unmake move support.
 *
 * Wraps a Board with an undo stack, Zobrist hash management, and
 * game-over detection (checkmate, stalemate, draws).
 *
 * Design: GameState is the primary interface for the search engine.
 * It maintains the position hash incrementally and tracks position
 * history for repetition detection.
 */

#include "../board/board.hpp"
#include "../move/move.hpp"
#include <vector>

namespace chess {

/**
 * @brief Irreversible state that must be saved before making a move
 * and restored when unmaking it.
 */
struct UndoInfo {
    CastlingRight castlingRights;
    Square enPassantSq;
    int halfmoveClock;
    Piece capturedPiece;
    uint64_t hash;
};

class GameState {
public:
    GameState();

    // ========================================================================
    // Setup
    // ========================================================================

    void setStartPosition();

    /**
     * @brief Set the position from a FEN string.
     *
     * Rejects positions the engine cannot play from (missing kings, pawns on the
     * back ranks, impossible material, side not to move in check). Castling rights
     * and en passant squares that do not fit the position are dropped.
     *
     * @return true on success. On failure the state is unchanged.
     */
    bool setFromFEN(const std::string& fen);
    std::string toFEN() const { return board_.toFEN(); }

    // ========================================================================
    // Move Execution
    // ========================================================================

    /**
     * @brief Make a move and update all state (board, hash, history).
     * @return UndoInfo for unmaking the move.
     */
    UndoInfo makeMove(Move move);

    /**
     * @brief Unmake a move using the saved undo info.
     */
    void unmakeMove(Move move, const UndoInfo& undo);

    /**
     * @brief Make a null move (pass the turn without moving).
     * Used in null-move pruning during search.
     */
    UndoInfo makeNullMove();
    void unmakeNullMove(const UndoInfo& undo);

    // ========================================================================
    // Game State Queries
    // ========================================================================

    const Board& board() const { return board_; }
    Board& board() { return board_; }

    uint64_t hash() const { return hash_; }
    Color sideToMove() const { return board_.sideToMove(); }

    /** @brief Check for threefold repetition. */
    bool isRepetition() const;

    /** @brief Check for 50-move rule draw. */
    bool isFiftyMoveDraw() const;

    /** @brief Check for insufficient material draw. */
    bool isInsufficientMaterial() const;

    /** @brief Check for any type of draw. */
    bool isDraw() const;

    /** @brief Get the full move history (for repetition detection). */
    const std::vector<uint64_t>& hashHistory() const { return hashHistory_; }

    /** @brief Get the move number within the game. */
    int ply() const { return ply_; }

private:
    Board board_;
    uint64_t hash_;
    int ply_;

    // History of position hashes for repetition detection
    std::vector<uint64_t> hashHistory_;

    /**
     * @brief Compute the full Zobrist hash from scratch (slow, for initialization).
     */
    uint64_t computeHash() const;

    /**
     * @brief Update castling rights after a move modifies a rook/king square.
     */
    static const CastlingRight CASTLING_MASK[NUM_SQUARES];
};

} // namespace chess
