/**
 * @file evaluation.cpp
 * @brief Static position evaluation.
 *
 * Evaluation components:
 * 1. Material balance (piece values)
 * 2. Piece-square tables (positional bonuses/penalties)
 * 3. Game phase interpolation (middlegame ↔ endgame)
 * 4. Pawn structure (doubled, isolated, passed pawns)
 * 5. King safety (pawn shield)
 * 6. Mobility bonus
 *
 * The evaluation uses a "tapered" approach (PeSTO-style): compute both
 * middlegame and endgame scores, then interpolate based on the game phase
 * (determined by remaining material).
 */

#include "evaluation.hpp"
#include "pst.hpp"
#include "../../core/board/bitboard.hpp"
#include "../../core/pieces/attacks.hpp"
#include "../../core/move/movegen.hpp"
#include <algorithm>

namespace chess {
namespace eval {

// ============================================================================
// Game Phase Calculation
// ============================================================================

// Phase weights per piece type (pawns contribute nothing to game phase)
static constexpr int PHASE_WEIGHTS[NUM_PIECE_TYPES] = {
    0, 1, 1, 2, 4, 0  // P, N, B, R, Q, K
};
static constexpr int TOTAL_PHASE = 4 * 1 + 4 * 1 + 4 * 2 + 2 * 4;  // = 24

/**
 * @brief Calculate the game phase (0 = endgame, TOTAL_PHASE = middlegame).
 */
static int calculatePhase(const Board& board) {
    int phase = 0;

    for (int pt = KNIGHT; pt <= QUEEN; ++pt) {
        auto pieceType = static_cast<PieceType>(pt);
        int count = bitboard::popcount(board.pieces(WHITE, pieceType))
                  + bitboard::popcount(board.pieces(BLACK, pieceType));
        phase += count * PHASE_WEIGHTS[pt];
    }

    return std::min(TOTAL_PHASE, phase);  // Promotions can exceed the starting material
}

// ============================================================================
// Material + PST Evaluation
// ============================================================================

/**
 * @brief Compute material + PST score for one side.
 * @param mgScore Output: middlegame score
 * @param egScore Output: endgame score
 */
static void evaluatePieces(const Board& board, Color color,
                           int& mgScore, int& egScore) {
    for (int pt = PAWN; pt <= KING; ++pt) {
        auto pieceType = static_cast<PieceType>(pt);
        Bitboard bb = board.pieces(color, pieceType);
        const int* mgPST = pst::mgTable(pieceType);
        const int* egPST = pst::egTable(pieceType);

        while (bb) {
            Square sq = bitboard::popLsb(bb);
            // Tables are written with rank 8 first, so White needs the flip
            Square tableSq = (color == WHITE) ? pst::mirror(sq) : sq;

            mgScore += PIECE_VALUES[pt] + mgPST[tableSq];
            egScore += PIECE_VALUES[pt] + egPST[tableSq];
        }
    }
}

// ============================================================================
// Pawn Structure
// ============================================================================

/**
 * @brief Evaluate pawn structure for one side.
 * - Doubled pawns: penalty (pawns on the same file)
 * - Isolated pawns: penalty (no friendly pawns on adjacent files)
 * - Passed pawns: bonus (no enemy pawns can block/capture on path to promotion)
 */
static int evaluatePawnStructure(const Board& board, Color color) {
    int score = 0;
    Color them = ~color;
    Bitboard ourPawns = board.pieces(color, PAWN);
    Bitboard theirPawns = board.pieces(them, PAWN);

    Bitboard pawns = ourPawns;
    while (pawns) {
        Square sq = bitboard::popLsb(pawns);
        File f = fileOf(sq);
        Rank r = rankOf(sq);

        // Doubled pawns: another friendly pawn on the same file
        Bitboard sameFile = ourPawns & fileBB(f) & ~squareBB(sq);
        if (sameFile) {
            score -= 10;
        }

        // Isolated pawns: no friendly pawns on adjacent files
        Bitboard adjacentFiles = EMPTY_BB;
        if (f > FILE_A) adjacentFiles |= fileBB(static_cast<File>(f - 1));
        if (f < FILE_H) adjacentFiles |= fileBB(static_cast<File>(f + 1));

        if (!(ourPawns & adjacentFiles)) {
            score -= 15;
        }

        // Passed pawns: no enemy pawns on same or adjacent files ahead
        Bitboard passedMask = adjacentFiles | fileBB(f);
        Bitboard aheadMask = EMPTY_BB;
        if (color == WHITE) {
            for (int rank = r + 1; rank <= RANK_8; ++rank) {
                aheadMask |= rankBB(static_cast<Rank>(rank));
            }
        } else {
            for (int rank = r - 1; rank >= RANK_1; --rank) {
                aheadMask |= rankBB(static_cast<Rank>(rank));
            }
        }

        if (!(theirPawns & passedMask & aheadMask)) {
            // Bonus increases as pawn advances
            int rankBonus = (color == WHITE) ? r : (RANK_8 - r);
            score += 10 + rankBonus * rankBonus * 3;
        }
    }

    return score;
}

// ============================================================================
// King Safety
// ============================================================================

/**
 * @brief Basic king safety evaluation.
 * Rewards having pawns in front of the castled king.
 */
static int evaluateKingSafety(const Board& board, Color color) {
    int score = 0;
    Square kingSq = board.kingSquare(color);
    File kingFile = fileOf(kingSq);

    Bitboard ourPawns = board.pieces(color, PAWN);

    // Check pawn shield (pawns directly in front of king)
    for (int df = -1; df <= 1; ++df) {
        int f = kingFile + df;
        if (f < FILE_A || f > FILE_H) continue;

        Bitboard shieldFile = fileBB(static_cast<File>(f));
        Bitboard shieldPawns = ourPawns & shieldFile;

        if (shieldPawns) {
            score += 10;  // Bonus for having a pawn shield
        } else {
            score -= 15;  // Penalty for open file near king
        }
    }

    return score;
}

// ============================================================================
// Main Evaluation Function
// ============================================================================

int evaluate(const GameState& state) {
    const Board& board = state.board();
    Color us = board.sideToMove();
    Color them = ~us;

    // Phase for tapered evaluation
    int phase = calculatePhase(board);

    // Material + PST scores
    int mgWhite = 0, egWhite = 0, mgBlack = 0, egBlack = 0;
    evaluatePieces(board, WHITE, mgWhite, egWhite);
    evaluatePieces(board, BLACK, mgBlack, egBlack);

    int mgScore = mgWhite - mgBlack;
    int egScore = egWhite - egBlack;

    // Pawn structure
    int pawnScore = evaluatePawnStructure(board, WHITE)
                  - evaluatePawnStructure(board, BLACK);
    mgScore += pawnScore;
    egScore += pawnScore;

    // King safety (more important in middlegame)
    int kingSafety = evaluateKingSafety(board, WHITE)
                   - evaluateKingSafety(board, BLACK);
    mgScore += kingSafety;

    // Bishop pair bonus
    if (bitboard::popcount(board.pieces(WHITE, BISHOP)) >= 2) {
        mgScore += 30;
        egScore += 50;
    }
    if (bitboard::popcount(board.pieces(BLACK, BISHOP)) >= 2) {
        mgScore -= 30;
        egScore -= 50;
    }

    // Tapered evaluation: interpolate between MG and EG based on phase
    // phase = TOTAL_PHASE → pure middlegame, phase = 0 → pure endgame
    int score = (mgScore * phase + egScore * (TOTAL_PHASE - phase)) / TOTAL_PHASE;

    // Return from side-to-move perspective
    return (us == WHITE) ? score : -score;
}

} // namespace eval
} // namespace chess
