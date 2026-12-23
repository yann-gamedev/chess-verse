/**
 * @file notation.cpp
 * @brief Notation parsing and formatting implementation.
 */

#include "notation.hpp"
#include "../core/move/movegen.hpp"

namespace chess {
namespace notation {

std::string squareToString(Square sq) {
    if (sq == NO_SQUARE) return "-";
    std::string result;
    result += static_cast<char>('a' + fileOf(sq));
    result += static_cast<char>('1' + rankOf(sq));
    return result;
}

Square stringToSquare(const std::string& str) {
    if (str.size() != 2) return NO_SQUARE;

    int file = str[0] - 'a';
    int rank = str[1] - '1';

    if (file < 0 || file > 7 || rank < 0 || rank > 7) return NO_SQUARE;
    return makeSquare(static_cast<File>(file), static_cast<Rank>(rank));
}

std::string moveToUCI(Move move) {
    if (move.isNull()) return "0000";

    std::string result;
    result += squareToString(move.from());
    result += squareToString(move.to());

    // Append promotion piece character
    if (move.isPromotion()) {
        constexpr char PROMO_CHARS[] = "nbrq";
        // promotionType() returns KNIGHT=1, BISHOP=2, ROOK=3, QUEEN=4
        // But encoded as 0,1,2,3 offset from KNIGHT
        result += PROMO_CHARS[move.promotionType() - KNIGHT];
    }

    return result;
}

Move UCIToMove(const std::string& str, const Board& board) {
    if (str.length() < 4) return Move::none();

    Square from = stringToSquare(str.substr(0, 2));
    Square to   = stringToSquare(str.substr(2, 2));

    if (from == NO_SQUARE || to == NO_SQUARE) return Move::none();

    // Check for promotion piece
    PieceType promoType = NO_PIECE_TYPE;
    if (str.length() >= 5) {
        switch (str[4]) {
            case 'n': case 'N': promoType = KNIGHT; break;
            case 'b': case 'B': promoType = BISHOP; break;
            case 'r': case 'R': promoType = ROOK;   break;
            case 'q': case 'Q': promoType = QUEEN;  break;
            default: return Move::none();
        }
    }

    // Find the matching legal move
    MoveList moves;
    movegen::generateLegalMoves(board, moves);

    for (int i = 0; i < moves.size(); ++i) {
        Move move = moves[i];
        if (move.from() == from && move.to() == to) {
            // Check promotion match
            if (move.isPromotion()) {
                if (move.promotionType() == promoType) return move;
            } else if (promoType == NO_PIECE_TYPE) {
                return move;
            }
        }
    }

    return Move::none();  // No matching legal move found
}

} // namespace notation
} // namespace chess
