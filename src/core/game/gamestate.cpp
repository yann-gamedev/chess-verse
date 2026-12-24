/**
 * @file gamestate.cpp
 * @brief GameState implementation: make/unmake move with incremental hash updates.
 *
 * The make/unmake system is the backbone of the search algorithm.
 * Every move made during search must be perfectly reversible.
 *
 * Incremental Zobrist hash update ensures O(1) hash maintenance
 * instead of recomputing from scratch each time.
 */

#include "gamestate.hpp"
#include "zobrist.hpp"
#include "../board/bitboard.hpp"
#include <algorithm>
#include <cassert>

namespace chess {

// Static member definition with full initializer
const CastlingRight GameState::CASTLING_MASK[NUM_SQUARES] = {
    // Rank 1 (A1-H1)
    static_cast<CastlingRight>(~WHITE_OOO & ALL_CASTLING), // A1
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    static_cast<CastlingRight>(~(WHITE_OO | WHITE_OOO) & ALL_CASTLING), // E1
    ALL_CASTLING, ALL_CASTLING,
    static_cast<CastlingRight>(~WHITE_OO & ALL_CASTLING), // H1
    // Ranks 2-7 (48 squares, all ALL_CASTLING)
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    // Rank 8 (A8-H8)
    static_cast<CastlingRight>(~BLACK_OOO & ALL_CASTLING), // A8
    ALL_CASTLING, ALL_CASTLING, ALL_CASTLING,
    static_cast<CastlingRight>(~(BLACK_OO | BLACK_OOO) & ALL_CASTLING), // E8
    ALL_CASTLING, ALL_CASTLING,
    static_cast<CastlingRight>(~BLACK_OO & ALL_CASTLING)  // H8
};

GameState::GameState()
    : hash_(0), ply_(0) {
    setStartPosition();
}

void GameState::setStartPosition() {
    board_.setStartPosition();
    hash_ = computeHash();
    ply_ = 0;
    hashHistory_.clear();
    hashHistory_.push_back(hash_);
}

/**
 * @brief Check that the engine can safely search a parsed position.
 */
static bool isPlayable(const Board& board) {
    if ((board.pieces(W_PAWN) | board.pieces(B_PAWN)) & (RANK_1_BB | RANK_8_BB)) return false;

    for (Color c : {WHITE, BLACK}) {
        auto count = [&](PieceType pt) { return bitboard::popcount(board.pieces(c, pt)); };
        if (count(KING) != 1) return false;

        // Every piece beyond the starting set must have been a pawn. This also
        // keeps the number of moves within MoveList::MAX_MOVES.
        int promoted = std::max(0, count(KNIGHT) - 2) + std::max(0, count(BISHOP) - 2)
                     + std::max(0, count(ROOK) - 2) + std::max(0, count(QUEEN) - 1);
        if (count(PAWN) + promoted > 8) return false;
    }

    // Otherwise the side to move could capture the king
    return !board.isInCheck(~board.sideToMove());
}

/**
 * @brief Drop castling rights and en passant squares that the pieces contradict.
 */
static void dropImpossibleRights(Board& board) {
    CastlingRight rights = board.castlingRights();
    if (board.pieceAt(E1) != W_KING || board.pieceAt(H1) != W_ROOK) rights &= ~WHITE_OO;
    if (board.pieceAt(E1) != W_KING || board.pieceAt(A1) != W_ROOK) rights &= ~WHITE_OOO;
    if (board.pieceAt(E8) != B_KING || board.pieceAt(H8) != B_ROOK) rights &= ~BLACK_OO;
    if (board.pieceAt(E8) != B_KING || board.pieceAt(A8) != B_ROOK) rights &= ~BLACK_OOO;
    board.setCastlingRights(rights);

    Square ep = board.enPassantSquare();
    if (ep == NO_SQUARE) return;
    bool whiteToMove = board.sideToMove() == WHITE;
    Direction forward = whiteToMove ? NORTH : SOUTH;
    bool valid = rankOf(ep) == (whiteToMove ? RANK_6 : RANK_3)
              && board.pieceAt(ep) == NO_PIECE
              && board.pieceAt(ep + forward) == NO_PIECE
              && board.pieceAt(ep - forward) == makePiece(~board.sideToMove(), PAWN);
    if (!valid) board.setEnPassantSquare(NO_SQUARE);
}

bool GameState::setFromFEN(const std::string& fen) {
    Board next;
    if (!next.setFromFEN(fen) || !isPlayable(next)) return false;
    dropImpossibleRights(next);
    board_ = next;
    hash_ = computeHash();
    ply_ = 0;
    hashHistory_.clear();
    hashHistory_.push_back(hash_);
    return true;
}

// ============================================================================
// Make Move
// ============================================================================

UndoInfo GameState::makeMove(Move move) {
    // Save irreversible state
    UndoInfo undo;
    undo.castlingRights = board_.castlingRights();
    undo.enPassantSq = board_.enPassantSquare();
    undo.halfmoveClock = board_.halfmoveClock();
    undo.capturedPiece = NO_PIECE;
    undo.hash = hash_;

    Color us = board_.sideToMove();
    [[maybe_unused]] Color them = ~us;  // Only used by assertions
    Square from = move.from();
    Square to = move.to();
    Piece movingPiece = board_.pieceAt(from);
    PieceType movingType = typeOf(movingPiece);

    assert(movingPiece != NO_PIECE);
    assert(colorOf(movingPiece) == us);

    // --- Remove en passant hash (will be re-added if new EP square is created) ---
    if (board_.enPassantSquare() != NO_SQUARE) {
        hash_ ^= zobrist::enPassant(fileOf(board_.enPassantSquare()));
    }

    // --- Remove old castling hash ---
    hash_ ^= zobrist::castling(board_.castlingRights());

    // --- Handle captures ---
    if (move.isEnPassant()) {
        // En passant: captured pawn is on the rank behind the target square
        Square capturedSq = (us == WHITE) ? (to + SOUTH) : (to + NORTH);
        undo.capturedPiece = board_.pieceAt(capturedSq);
        assert(undo.capturedPiece == makePiece(them, PAWN));

        hash_ ^= zobrist::piece(undo.capturedPiece, capturedSq);
        board_.removePiece(capturedSq);
    } else if (move.isCapture()) {
        undo.capturedPiece = board_.pieceAt(to);
        assert(undo.capturedPiece != NO_PIECE);
        assert(colorOf(undo.capturedPiece) == them);

        hash_ ^= zobrist::piece(undo.capturedPiece, to);
        board_.removePiece(to);
    }

    // --- Move the piece ---
    hash_ ^= zobrist::piece(movingPiece, from);

    if (move.isPromotion()) {
        // Remove pawn, place promoted piece
        board_.removePiece(from);
        Piece promoPiece = makePiece(us, move.promotionType());
        board_.setPiece(to, promoPiece);
        hash_ ^= zobrist::piece(promoPiece, to);
    } else {
        // Regular move
        board_.movePiece(from, to);
        hash_ ^= zobrist::piece(movingPiece, to);
    }

    // --- Handle castling rook movement ---
    if (move.isCastle()) {
        Square rookFrom, rookTo;
        if (move.flags() == KING_CASTLE) {
            rookFrom = (us == WHITE) ? H1 : H8;
            rookTo   = (us == WHITE) ? F1 : F8;
        } else {
            rookFrom = (us == WHITE) ? A1 : A8;
            rookTo   = (us == WHITE) ? D1 : D8;
        }
        Piece rook = makePiece(us, ROOK);
        hash_ ^= zobrist::piece(rook, rookFrom);
        hash_ ^= zobrist::piece(rook, rookTo);
        board_.movePiece(rookFrom, rookTo);
    }

    // --- Update castling rights ---
    CastlingRight newRights = board_.castlingRights() & CASTLING_MASK[from] & CASTLING_MASK[to];
    board_.setCastlingRights(newRights);
    hash_ ^= zobrist::castling(newRights);

    // --- Update en passant square ---
    if (move.isDoublePawnPush()) {
        Square epSq = (us == WHITE) ? (from + NORTH) : (from + SOUTH);
        board_.setEnPassantSquare(epSq);
        hash_ ^= zobrist::enPassant(fileOf(epSq));
    } else {
        board_.setEnPassantSquare(NO_SQUARE);
    }

    // --- Update clocks ---
    if (movingType == PAWN || move.isCapture()) {
        board_.setHalfmoveClock(0);
    } else {
        board_.setHalfmoveClock(board_.halfmoveClock() + 1);
    }

    if (us == BLACK) {
        board_.setFullmoveNumber(board_.fullmoveNumber() + 1);
    }

    // --- Switch side ---
    board_.flipSideToMove();
    hash_ ^= zobrist::side();

    // --- Update history ---
    ply_++;
    hashHistory_.push_back(hash_);

    return undo;
}

// ============================================================================
// Unmake Move
// ============================================================================

void GameState::unmakeMove(Move move, const UndoInfo& undo) {
    // Remove from history
    ply_--;
    hashHistory_.pop_back();

    // Switch side back
    board_.flipSideToMove();
    Color us = board_.sideToMove();

    Square from = move.from();
    Square to = move.to();

    // --- Undo the piece move ---
    if (move.isPromotion()) {
        // Remove promoted piece, restore pawn
        board_.removePiece(to);
        board_.setPiece(from, makePiece(us, PAWN));
    } else {
        board_.movePiece(to, from);
    }

    // --- Undo castling rook movement ---
    if (move.isCastle()) {
        Square rookFrom, rookTo;
        if (move.flags() == KING_CASTLE) {
            rookFrom = (us == WHITE) ? H1 : H8;
            rookTo   = (us == WHITE) ? F1 : F8;
        } else {
            rookFrom = (us == WHITE) ? A1 : A8;
            rookTo   = (us == WHITE) ? D1 : D8;
        }
        board_.movePiece(rookTo, rookFrom);
    }

    // --- Restore captured piece ---
    if (move.isEnPassant()) {
        Square capturedSq = (us == WHITE) ? (to + SOUTH) : (to + NORTH);
        board_.setPiece(capturedSq, undo.capturedPiece);
    } else if (move.isCapture()) {
        board_.setPiece(to, undo.capturedPiece);
    }

    // --- Restore irreversible state ---
    board_.setCastlingRights(undo.castlingRights);
    board_.setEnPassantSquare(undo.enPassantSq);
    board_.setHalfmoveClock(undo.halfmoveClock);

    // Restore fullmove number
    if (us == BLACK) {
        board_.setFullmoveNumber(board_.fullmoveNumber() - 1);
    }

    hash_ = undo.hash;
}

// ============================================================================
// Null Move
// ============================================================================

UndoInfo GameState::makeNullMove() {
    UndoInfo undo;
    undo.castlingRights = board_.castlingRights();
    undo.enPassantSq = board_.enPassantSquare();
    undo.halfmoveClock = board_.halfmoveClock();
    undo.capturedPiece = NO_PIECE;
    undo.hash = hash_;

    if (board_.enPassantSquare() != NO_SQUARE) {
        hash_ ^= zobrist::enPassant(fileOf(board_.enPassantSquare()));
    }
    board_.setEnPassantSquare(NO_SQUARE);

    board_.flipSideToMove();
    hash_ ^= zobrist::side();

    ply_++;
    hashHistory_.push_back(hash_);

    return undo;
}

void GameState::unmakeNullMove(const UndoInfo& undo) {
    ply_--;
    hashHistory_.pop_back();

    board_.flipSideToMove();
    board_.setEnPassantSquare(undo.enPassantSq);
    hash_ = undo.hash;
}

// ============================================================================
// Draw Detection
// ============================================================================

bool GameState::isRepetition() const {
    // Check if the current position has occurred before.
    // We only need to check positions since the last irreversible move
    // (pawn move or capture), which resets the halfmove clock.
    int start = static_cast<int>(hashHistory_.size()) - 1 - board_.halfmoveClock();
    if (start < 0) start = 0;

    int count = 0;
    for (int i = start; i < static_cast<int>(hashHistory_.size()) - 1; ++i) {
        if (hashHistory_[i] == hash_) {
            count++;
            if (count >= 2) return true;  // Threefold repetition
        }
    }
    return false;
}

bool GameState::isFiftyMoveDraw() const {
    return board_.halfmoveClock() >= 100;  // 100 half-moves = 50 full moves
}

bool GameState::isInsufficientMaterial() const {
    // King vs King
    // King + Bishop vs King
    // King + Knight vs King
    // King + Bishop vs King + Bishop (same color bishops)

    int totalPieces = bitboard::popcount(board_.occupancy());

    if (totalPieces == 2) return true;  // K vs K
    if (totalPieces == 3) {
        // K+N vs K or K+B vs K
        if (board_.pieces(WHITE, KNIGHT) || board_.pieces(BLACK, KNIGHT)) return true;
        if (board_.pieces(WHITE, BISHOP) || board_.pieces(BLACK, BISHOP)) return true;
    }
    if (totalPieces == 4) {
        // K+B vs K+B on same color squares
        Bitboard wBishops = board_.pieces(WHITE, BISHOP);
        Bitboard bBishops = board_.pieces(BLACK, BISHOP);
        if (wBishops && bBishops) {
            // Check if all bishops are on same color squares
            constexpr Bitboard LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;
            constexpr Bitboard DARK_SQUARES  = 0xAA55AA55AA55AA55ULL;
            bool allLight = !((wBishops | bBishops) & DARK_SQUARES);
            bool allDark  = !((wBishops | bBishops) & LIGHT_SQUARES);
            if (allLight || allDark) return true;
        }
    }

    return false;
}

bool GameState::isDraw() const {
    return isRepetition() || isFiftyMoveDraw() || isInsufficientMaterial();
}

// ============================================================================
// Hash Computation (Full, from scratch)
// ============================================================================

uint64_t GameState::computeHash() const {
    uint64_t h = 0;

    // Hash all pieces
    for (int p = 0; p < NUM_PIECES; ++p) {
        Bitboard bb = board_.pieces(static_cast<Piece>(p));
        while (bb) {
            Square sq = bitboard::popLsb(bb);
            h ^= zobrist::piece(static_cast<Piece>(p), sq);
        }
    }

    // Side to move
    if (board_.sideToMove() == BLACK) {
        h ^= zobrist::side();
    }

    // Castling rights
    h ^= zobrist::castling(board_.castlingRights());

    // En passant
    if (board_.enPassantSquare() != NO_SQUARE) {
        h ^= zobrist::enPassant(fileOf(board_.enPassantSquare()));
    }

    return h;
}

} // namespace chess
