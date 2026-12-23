/**
 * @file board.cpp
 * @brief Board representation implementation.
 *
 * Implements FEN parsing, piece manipulation, board display,
 * and king safety queries (delegating to the attack module).
 */

#include "board.hpp"
#include "bitboard.hpp"
#include "../pieces/attacks.hpp"
#include <sstream>
#include <iostream>
#include <cctype>
#include <cassert>
#include <charconv>
#include <system_error>

namespace chess {

// ============================================================================
// Standard starting position FEN
// ============================================================================
static constexpr const char* START_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

Board::Board() {
    clear();
}

void Board::clear() {
    for (int i = 0; i < NUM_PIECES; ++i)
        pieceBBs_[i] = EMPTY_BB;
    for (int i = 0; i < NUM_COLORS; ++i)
        colorBBs_[i] = EMPTY_BB;
    for (int i = 0; i < NUM_SQUARES; ++i)
        mailbox_[i] = NO_PIECE;

    sideToMove_    = WHITE;
    castlingRights_ = NO_CASTLING;
    enPassantSq_   = NO_SQUARE;
    halfmoveClock_ = 0;
    fullmoveNumber_ = 1;
}

void Board::setStartPosition() {
    setFromFEN(START_FEN);
}

// ============================================================================
// FEN Parsing
// ============================================================================

/**
 * @brief Mapping from FEN character to Piece enum.
 */
static Piece charToPiece(char c) {
    switch (c) {
        case 'P': return W_PAWN;   case 'N': return W_KNIGHT;
        case 'B': return W_BISHOP; case 'R': return W_ROOK;
        case 'Q': return W_QUEEN;  case 'K': return W_KING;
        case 'p': return B_PAWN;   case 'n': return B_KNIGHT;
        case 'b': return B_BISHOP; case 'r': return B_ROOK;
        case 'q': return B_QUEEN;  case 'k': return B_KING;
        default:  return NO_PIECE;
    }
}

/**
 * @brief Parse a non-negative move counter without throwing.
 */
static bool parseCounter(const std::string& token, int& value) {
    constexpr int MAX_COUNTER = 1000000;
    const char* end = token.data() + token.size();
    auto [ptr, ec] = std::from_chars(token.data(), end, value);
    return ec == std::errc() && ptr == end && value >= 0 && value <= MAX_COUNTER;
}

bool Board::setFromFEN(const std::string& fen) {
    // Parse into a separate board so that a bad FEN leaves this one unchanged
    Board next;
    std::istringstream ss(fen);
    std::string token;

    // 1. Piece placement (from rank 8 down to rank 1)
    if (!(ss >> token)) return false;

    int rank = RANK_8, file = FILE_A;
    for (char c : token) {
        if (c == '/') {
            if (file != NUM_FILES || rank == RANK_1) return false;
            rank--;
            file = FILE_A;
        } else if (c >= '1' && c <= '8') {
            file += (c - '0');
            if (file > NUM_FILES) return false;
        } else {
            Piece p = charToPiece(c);
            if (p == NO_PIECE || file > FILE_H) return false;

            next.setPiece(makeSquare(static_cast<File>(file), static_cast<Rank>(rank)), p);
            file++;
        }
    }
    if (rank != RANK_1 || file != NUM_FILES) return false;

    // 2. Side to move
    if (!(ss >> token)) return false;
    if (token == "w") next.sideToMove_ = WHITE;
    else if (token == "b") next.sideToMove_ = BLACK;
    else return false;

    // 3. Castling rights
    if (!(ss >> token)) return false;
    if (token != "-") {
        for (char c : token) {
            switch (c) {
                case 'K': next.castlingRights_ |= WHITE_OO;  break;
                case 'Q': next.castlingRights_ |= WHITE_OOO; break;
                case 'k': next.castlingRights_ |= BLACK_OO;  break;
                case 'q': next.castlingRights_ |= BLACK_OOO; break;
                default: return false;
            }
        }
    }

    // 4. En passant square
    if (!(ss >> token)) return false;
    if (token != "-") {
        if (token.size() != 2) return false;
        int f = token[0] - 'a';
        int r = token[1] - '1';
        if (f < 0 || f > 7 || r < 0 || r > 7) return false;
        next.enPassantSq_ = makeSquare(static_cast<File>(f), static_cast<Rank>(r));
    }

    // 5. Halfmove clock and 6. fullmove number (both optional)
    if (ss >> token && !parseCounter(token, next.halfmoveClock_)) return false;
    if (ss >> token && !parseCounter(token, next.fullmoveNumber_)) return false;

    *this = next;
    return true;
}

// ============================================================================
// FEN Export
// ============================================================================

std::string Board::toFEN() const {
    std::string fen;

    // 1. Piece placement
    for (int rank = RANK_8; rank >= RANK_1; --rank) {
        int emptyCount = 0;
        for (int file = FILE_A; file <= FILE_H; ++file) {
            Square sq = makeSquare(static_cast<File>(file), static_cast<Rank>(rank));
            Piece p = mailbox_[sq];
            if (p == NO_PIECE) {
                emptyCount++;
            } else {
                if (emptyCount > 0) {
                    fen += std::to_string(emptyCount);
                    emptyCount = 0;
                }
                fen += PIECE_CHARS[p];
            }
        }
        if (emptyCount > 0) fen += std::to_string(emptyCount);
        if (rank > RANK_1) fen += '/';
    }

    // 2. Side to move
    fen += (sideToMove_ == WHITE) ? " w " : " b ";

    // 3. Castling rights
    if (castlingRights_ == NO_CASTLING) {
        fen += '-';
    } else {
        if (castlingRights_ & WHITE_OO)  fen += 'K';
        if (castlingRights_ & WHITE_OOO) fen += 'Q';
        if (castlingRights_ & BLACK_OO)  fen += 'k';
        if (castlingRights_ & BLACK_OOO) fen += 'q';
    }

    // 4. En passant square
    if (enPassantSq_ == NO_SQUARE) {
        fen += " -";
    } else {
        fen += ' ';
        fen += static_cast<char>('a' + fileOf(enPassantSq_));
        fen += static_cast<char>('1' + rankOf(enPassantSq_));
    }

    // 5. Halfmove clock and fullmove number
    fen += " " + std::to_string(halfmoveClock_);
    fen += " " + std::to_string(fullmoveNumber_);

    return fen;
}

// ============================================================================
// Piece Manipulation
// ============================================================================

void Board::setPiece(Square sq, Piece piece) {
    assert(piece != NO_PIECE);
    assert(mailbox_[sq] == NO_PIECE);  // Square must be empty

    Bitboard bb = squareBB(sq);
    pieceBBs_[piece] |= bb;
    colorBBs_[colorOf(piece)] |= bb;
    mailbox_[sq] = piece;
}

void Board::removePiece(Square sq) {
    Piece piece = mailbox_[sq];
    assert(piece != NO_PIECE);  // Square must be occupied

    Bitboard bb = squareBB(sq);
    pieceBBs_[piece] ^= bb;
    colorBBs_[colorOf(piece)] ^= bb;
    mailbox_[sq] = NO_PIECE;
}

void Board::movePiece(Square from, Square to) {
    Piece piece = mailbox_[from];
    assert(piece != NO_PIECE);
    assert(mailbox_[to] == NO_PIECE);  // Destination must be empty (captures handled separately)

    Bitboard fromTo = squareBB(from) | squareBB(to);
    pieceBBs_[piece] ^= fromTo;
    colorBBs_[colorOf(piece)] ^= fromTo;
    mailbox_[from] = NO_PIECE;
    mailbox_[to] = piece;
}

// ============================================================================
// King Queries
// ============================================================================

Square Board::kingSquare(Color c) const {
    Bitboard kingBB = pieces(c, KING);
    assert(kingBB);  // King must exist
    return bitboard::lsb(kingBB);
}

bool Board::isInCheck(Color c) const {
    return attacks::isSquareAttackedBy(
        kingSquare(c), ~c, pieceBBs_, occupancy()
    );
}

// ============================================================================
// Display
// ============================================================================

void Board::print() const {
    std::cout << toString();
}

std::string Board::toString() const {
    std::string result;
    result += "\n  +---+---+---+---+---+---+---+---+\n";

    for (int rank = RANK_8; rank >= RANK_1; --rank) {
        result += std::to_string(rank + 1) + " |";
        for (int file = FILE_A; file <= FILE_H; ++file) {
            Square sq = makeSquare(static_cast<File>(file), static_cast<Rank>(rank));
            Piece p = mailbox_[sq];
            result += ' ';
            result += (p != NO_PIECE) ? PIECE_CHARS[p] : '.';
            result += " |";
        }
        result += "\n  +---+---+---+---+---+---+---+---+\n";
    }
    result += "    a   b   c   d   e   f   g   h\n\n";

    result += "FEN: " + toFEN() + "\n";

    return result;
}

// ============================================================================
// Validation
// ============================================================================

bool Board::isConsistent() const {
    // Check that piece bitboards don't overlap
    for (int i = 0; i < NUM_PIECES; ++i) {
        for (int j = i + 1; j < NUM_PIECES; ++j) {
            if (pieceBBs_[i] & pieceBBs_[j]) return false;
        }
    }

    // Check that color bitboards are correct
    Bitboard whiteAll = EMPTY_BB, blackAll = EMPTY_BB;
    for (int pt = PAWN; pt <= KING; ++pt) {
        whiteAll |= pieceBBs_[makePiece(WHITE, static_cast<PieceType>(pt))];
        blackAll |= pieceBBs_[makePiece(BLACK, static_cast<PieceType>(pt))];
    }
    if (whiteAll != colorBBs_[WHITE]) return false;
    if (blackAll != colorBBs_[BLACK]) return false;

    // Check mailbox consistency
    for (int sq = 0; sq < NUM_SQUARES; ++sq) {
        Piece p = mailbox_[sq];
        if (p == NO_PIECE) {
            if (occupancy() & squareBB(static_cast<Square>(sq))) return false;
        } else {
            if (!(pieceBBs_[p] & squareBB(static_cast<Square>(sq)))) return false;
        }
    }

    // Each side must have exactly one king
    if (bitboard::popcount(pieces(WHITE, KING)) != 1) return false;
    if (bitboard::popcount(pieces(BLACK, KING)) != 1) return false;

    return true;
}

} // namespace chess
