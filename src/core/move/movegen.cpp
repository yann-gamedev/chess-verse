/**
 * @file movegen.cpp
 * @brief Legal move generation implementation.
 *
 * Approach: Generate pseudo-legal moves, then validate each by making the move
 * on a copy of the board and checking if the king is still safe.
 *
 * Move generation order:
 * 1. Pawn moves (pushes, captures, promotions, en passant)
 * 2. Knight moves
 * 3. Bishop moves
 * 4. Rook moves
 * 5. Queen moves
 * 6. King moves (including castling)
 */

#include "movegen.hpp"
#include "../board/bitboard.hpp"
#include "../pieces/attacks.hpp"
#include <cassert>

namespace chess {
namespace movegen {

// ============================================================================
// Internal Helper: Legality Check
// ============================================================================

/**
 * @brief Check if a pseudo-legal move is legal (doesn't leave our king in check).
 *
 * We make the move on a temporary board copy and check if our king is attacked.
 * This is simpler (and safer) than tracking pins explicitly.
 */
static bool isLegal(Board board, Move move) {
    // Make the move on the copy
    Color us = board.sideToMove();
    Square from = move.from();
    Square to = move.to();

    // Handle en passant: remove the captured pawn
    if (move.isEnPassant()) {
        Square capturedSq = (us == WHITE) ? (to + SOUTH) : (to + NORTH);
        board.removePiece(capturedSq);
    }
    // Handle regular capture: remove the target piece
    else if (move.isCapture() && board.pieceAt(to) != NO_PIECE) {
        board.removePiece(to);
    }

    // Handle castling: move the rook too
    if (move.isCastle()) {
        // Move king
        board.movePiece(from, to);

        // Move rook
        if (move.flags() == KING_CASTLE) {
            Square rookFrom = (us == WHITE) ? H1 : H8;
            Square rookTo   = (us == WHITE) ? F1 : F8;
            board.movePiece(rookFrom, rookTo);
        } else {
            Square rookFrom = (us == WHITE) ? A1 : A8;
            Square rookTo   = (us == WHITE) ? D1 : D8;
            board.movePiece(rookFrom, rookTo);
        }
    }
    // Handle promotion: remove pawn, place promoted piece
    else if (move.isPromotion()) {
        Piece pawn = board.pieceAt(from);
        board.removePiece(from);
        board.setPiece(to, makePiece(us, move.promotionType()));
    }
    // Regular move
    else {
        board.movePiece(from, to);
    }

    // Check if our king is in check after the move
    return !board.isInCheck(us);
}

// ============================================================================
// Pawn Move Generation
// ============================================================================

/**
 * @brief Add promotion moves. When a pawn reaches the 8th/1st rank,
 * it must promote to N, B, R, or Q.
 */
static void addPromotions(MoveList& moves, Square from, Square to, bool isCapture) {
    if (isCapture) {
        moves.push(Move(from, to, QUEEN_PROMO_CAP));
        moves.push(Move(from, to, ROOK_PROMO_CAP));
        moves.push(Move(from, to, BISHOP_PROMO_CAP));
        moves.push(Move(from, to, KNIGHT_PROMO_CAP));
    } else {
        moves.push(Move(from, to, QUEEN_PROMO));
        moves.push(Move(from, to, ROOK_PROMO));
        moves.push(Move(from, to, BISHOP_PROMO));
        moves.push(Move(from, to, KNIGHT_PROMO));
    }
}

/**
 * @brief Generate all pseudo-legal pawn moves.
 */
static void generatePawnMoves(const Board& board, MoveList& moves, bool capturesOnly) {
    Color us = board.sideToMove();
    Color them = ~us;

    Bitboard ourPawns = board.pieces(us, PAWN);
    Bitboard theirPieces = board.colorBB(them);
    Bitboard occupied = board.occupancy();
    Bitboard empty = ~occupied;

    // Direction of pawn advancement
    Direction forward = (us == WHITE) ? NORTH : SOUTH;
    Rank promoRank = (us == WHITE) ? RANK_8 : RANK_1;
    Rank startRank = (us == WHITE) ? RANK_2 : RANK_7;
    Bitboard promoRankBB = rankBB(promoRank);
    Bitboard startRankBB = rankBB(startRank);

    // --- Single pushes ---
    if (!capturesOnly) {
        Bitboard singlePush = (us == WHITE)
            ? bitboard::shiftNorth(ourPawns) & empty
            : bitboard::shiftSouth(ourPawns) & empty;

        // Promotions
        Bitboard promos = singlePush & promoRankBB;
        while (promos) {
            Square to = bitboard::popLsb(promos);
            Square from = to - forward;
            addPromotions(moves, from, to, false);
        }

        // Non-promotion pushes
        Bitboard nonPromos = singlePush & ~promoRankBB;
        while (nonPromos) {
            Square to = bitboard::popLsb(nonPromos);
            Square from = to - forward;
            moves.push(Move(from, to, QUIET));
        }

        // --- Double pushes ---
        Bitboard doublePush = (us == WHITE)
            ? bitboard::shiftNorth(singlePush & rankBB(RANK_3)) & empty
            : bitboard::shiftSouth(singlePush & rankBB(RANK_6)) & empty;

        while (doublePush) {
            Square to = bitboard::popLsb(doublePush);
            Square from = to - forward - forward;
            moves.push(Move(from, to, DOUBLE_PAWN_PUSH));
        }
    }

    // --- Captures ---
    // East captures (toward H file)
    Bitboard eastCaptures = (us == WHITE)
        ? bitboard::shiftNorthEast(ourPawns) & theirPieces
        : bitboard::shiftSouthEast(ourPawns) & theirPieces;

    while (eastCaptures) {
        Square to = bitboard::popLsb(eastCaptures);
        Direction captureDir = (us == WHITE) ? NORTH_EAST : SOUTH_EAST;
        Square from = to - captureDir;

        if (rankOf(to) == promoRank) {
            addPromotions(moves, from, to, true);
        } else {
            moves.push(Move(from, to, CAPTURE));
        }
    }

    // West captures (toward A file)
    Bitboard westCaptures = (us == WHITE)
        ? bitboard::shiftNorthWest(ourPawns) & theirPieces
        : bitboard::shiftSouthWest(ourPawns) & theirPieces;

    while (westCaptures) {
        Square to = bitboard::popLsb(westCaptures);
        Direction captureDir = (us == WHITE) ? NORTH_WEST : SOUTH_WEST;
        Square from = to - captureDir;

        if (rankOf(to) == promoRank) {
            addPromotions(moves, from, to, true);
        } else {
            moves.push(Move(from, to, CAPTURE));
        }
    }

    // --- En passant ---
    Square epSq = board.enPassantSquare();
    if (epSq != NO_SQUARE) {
        Bitboard epAttackers = bitboard::PAWN_ATTACKS[them][epSq] & ourPawns;
        while (epAttackers) {
            Square from = bitboard::popLsb(epAttackers);
            moves.push(Move(from, epSq, EN_PASSANT));
        }
    }
}

// ============================================================================
// Piece Move Generation (Knight, Bishop, Rook, Queen, King)
// ============================================================================

/**
 * @brief Generate moves for sliding and leaping pieces.
 */
static void generatePieceMoves(const Board& board, MoveList& moves,
                                PieceType pt, bool capturesOnly) {
    Color us = board.sideToMove();
    Bitboard ourColor = board.colorBB(us);
    Bitboard theirColor = board.colorBB(~us);
    Bitboard occupied = board.occupancy();

    Bitboard pieces = board.pieces(us, pt);

    while (pieces) {
        Square from = bitboard::popLsb(pieces);
        Bitboard targets = attacks::pieceAttacks(pt, from, occupied) & ~ourColor;

        if (capturesOnly) {
            targets &= theirColor;
        }

        while (targets) {
            Square to = bitboard::popLsb(targets);
            MoveFlag flag = (theirColor & squareBB(to)) ? CAPTURE : QUIET;
            moves.push(Move(from, to, flag));
        }
    }
}

// ============================================================================
// Castling
// ============================================================================

/**
 * @brief Generate castling moves.
 *
 * Castling requirements:
 * 1. King and rook haven't moved (tracked by castling rights)
 * 2. No pieces between king and rook
 * 3. King is not in check
 * 4. King does not pass through or land on an attacked square
 */
static void generateCastling(const Board& board, MoveList& moves) {
    Color us = board.sideToMove();
    CastlingRight rights = board.castlingRights();
    Bitboard occupied = board.occupancy();

    if (board.isInCheck(us)) return;  // Can't castle out of check

    if (us == WHITE) {
        // Kingside (O-O)
        if ((rights & WHITE_OO) &&
            !(occupied & (squareBB(F1) | squareBB(G1))) &&
            !attacks::isSquareAttackedBy(F1, BLACK, board.pieceBBArray(), occupied) &&
            !attacks::isSquareAttackedBy(G1, BLACK, board.pieceBBArray(), occupied)) {
            moves.push(Move(E1, G1, KING_CASTLE));
        }
        // Queenside (O-O-O)
        if ((rights & WHITE_OOO) &&
            !(occupied & (squareBB(D1) | squareBB(C1) | squareBB(B1))) &&
            !attacks::isSquareAttackedBy(D1, BLACK, board.pieceBBArray(), occupied) &&
            !attacks::isSquareAttackedBy(C1, BLACK, board.pieceBBArray(), occupied)) {
            moves.push(Move(E1, C1, QUEEN_CASTLE));
        }
    } else {
        // Kingside (O-O)
        if ((rights & BLACK_OO) &&
            !(occupied & (squareBB(F8) | squareBB(G8))) &&
            !attacks::isSquareAttackedBy(F8, WHITE, board.pieceBBArray(), occupied) &&
            !attacks::isSquareAttackedBy(G8, WHITE, board.pieceBBArray(), occupied)) {
            moves.push(Move(E8, G8, KING_CASTLE));
        }
        // Queenside (O-O-O)
        if ((rights & BLACK_OOO) &&
            !(occupied & (squareBB(D8) | squareBB(C8) | squareBB(B8))) &&
            !attacks::isSquareAttackedBy(D8, WHITE, board.pieceBBArray(), occupied) &&
            !attacks::isSquareAttackedBy(C8, WHITE, board.pieceBBArray(), occupied)) {
            moves.push(Move(E8, C8, QUEEN_CASTLE));
        }
    }
}

// ============================================================================
// Public Interface
// ============================================================================

void generateLegalMoves(const Board& board, MoveList& moves) {
    moves.clear();

    // Generate all pseudo-legal moves
    generatePawnMoves(board, moves, false);
    generatePieceMoves(board, moves, KNIGHT, false);
    generatePieceMoves(board, moves, BISHOP, false);
    generatePieceMoves(board, moves, ROOK, false);
    generatePieceMoves(board, moves, QUEEN, false);
    generatePieceMoves(board, moves, KING, false);
    generateCastling(board, moves);

    // Filter out illegal moves (those leaving king in check)
    MoveList legal;
    for (int i = 0; i < moves.size(); ++i) {
        if (isLegal(board, moves[i])) {
            legal.push(moves[i]);
        }
    }
    moves = legal;
}

void generateCaptures(const Board& board, MoveList& moves) {
    moves.clear();

    // Generate only capture moves (for quiescence search)
    generatePawnMoves(board, moves, true);
    generatePieceMoves(board, moves, KNIGHT, true);
    generatePieceMoves(board, moves, BISHOP, true);
    generatePieceMoves(board, moves, ROOK, true);
    generatePieceMoves(board, moves, QUEEN, true);
    generatePieceMoves(board, moves, KING, true);

    // Filter out illegal captures
    MoveList legal;
    for (int i = 0; i < moves.size(); ++i) {
        if (isLegal(board, moves[i])) {
            legal.push(moves[i]);
        }
    }
    moves = legal;
}

int countLegalMoves(const Board& board) {
    MoveList moves;
    generateLegalMoves(board, moves);
    return moves.size();
}

bool isCheckmate(const Board& board) {
    return board.isInCheck(board.sideToMove()) && countLegalMoves(board) == 0;
}

bool isStalemate(const Board& board) {
    return !board.isInCheck(board.sideToMove()) && countLegalMoves(board) == 0;
}

} // namespace movegen
} // namespace chess
