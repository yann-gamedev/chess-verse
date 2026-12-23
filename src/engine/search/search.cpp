/**
 * @file search.cpp
 * @brief Search algorithm implementation.
 *
 * This is the core thinking engine. It combines:
 * - Iterative deepening for time management
 * - Alpha-beta pruning for efficient tree search
 * - Quiescence search to stabilize leaf evaluations
 * - Transposition table for avoiding redundant work
 * - Move ordering for maximizing pruning
 *
 * The search reports its progress via UCI-compatible "info" lines,
 * showing depth, score, nodes, time, and principal variation.
 */

#include "search.hpp"
#include "../evaluation/evaluation.hpp"
#include "../evaluation/pst.hpp"
#include "../../core/move/movegen.hpp"
#include "../../utils/notation.hpp"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace chess {

static_assert(eval::MATE_SCORE <= INT16_MAX, "TTEntry stores scores as int16_t");

// Mate scores count plies from the root, but a TT entry can be reached at any
// ply. Store them relative to the node and convert back when probing.
static int scoreToTT(int score, int ply) {
    if (score > eval::MATE_THRESHOLD) return score + ply;
    if (score < -eval::MATE_THRESHOLD) return score - ply;
    return score;
}

static int scoreFromTT(int score, int ply) {
    if (score > eval::MATE_THRESHOLD) return score - ply;
    if (score < -eval::MATE_THRESHOLD) return score + ply;
    return score;
}

Search::Search()
    : tt_(64), stopped_(false), nodes_(0), startTime_(0), timeLimitMs_(0) {
    clear();
}

void Search::clear() {
    tt_.clear();
    orderer_.clear();
    stopped_ = false;
    nodes_ = 0;
}

int64_t Search::currentTimeMs() {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
}

bool Search::shouldStop() const {
    if (stopped_) return true;
    if (timeLimitMs_ > 0) {
        return (currentTimeMs() - startTime_) >= timeLimitMs_;
    }
    return false;
}

// ============================================================================
// Iterative Deepening
// ============================================================================

SearchResult Search::findBestMove(GameState& state, const SearchLimits& limits) {
    stopped_ = false;
    nodes_ = 0;
    startTime_ = currentTimeMs();
    timeLimitMs_ = limits.moveTimeMs;

    tt_.newSearch();

    // Initialize PV
    for (int i = 0; i < MAX_DEPTH; ++i) {
        pvLength_[i] = 0;
    }

    SearchResult result;
    result.bestMove = Move::none();
    result.score = 0;
    result.depth = 0;
    result.nodes = 0;
    result.timeMs = 0;

    // Generate moves first to handle edge cases
    MoveList rootMoves;
    movegen::generateLegalMoves(state.board(), rootMoves);

    if (rootMoves.empty()) {
        // No legal moves: checkmate or stalemate
        return result;
    }
    if (rootMoves.size() == 1) {
        // Only one legal move: play it immediately
        result.bestMove = rootMoves[0];
        return result;
    }

    // Iterative deepening: search depth 1, 2, 3, ... up to max
    for (int depth = 1; depth <= limits.maxDepth; ++depth) {
        int score = alphaBeta(state, depth, -eval::MATE_SCORE, eval::MATE_SCORE, 0);

        // Check if search was aborted
        if (shouldStop() && depth > 1) break;

        // Update result with the completed depth
        result.depth = depth;
        result.score = score;
        result.nodes = nodes_;
        result.timeMs = currentTimeMs() - startTime_;

        // Extract PV best move
        if (pvLength_[0] > 0) {
            result.bestMove = pvTable_[0][0];
        }

        // UCI info output
        int64_t elapsed = result.timeMs;
        int64_t nps = (elapsed > 0) ? (static_cast<int64_t>(nodes_) * 1000 / elapsed) : 0;

        std::cout << "info depth " << depth
                  << " score cp " << score
                  << " nodes " << nodes_
                  << " time " << elapsed
                  << " nps " << nps
                  << " hashfull " << tt_.hashfull();

        // Print PV
        std::cout << " pv";
        for (int i = 0; i < pvLength_[0]; ++i) {
            std::cout << " " << notation::moveToUCI(pvTable_[0][i]);
        }
        std::cout << std::endl;

        // Mate found: no need to search deeper
        if (std::abs(score) > eval::MATE_SCORE - 100) break;
    }

    return result;
}

// ============================================================================
// Alpha-Beta Search
// ============================================================================

int Search::alphaBeta(GameState& state, int depth, int alpha, int beta, int ply) {
    // Initialize PV length for this ply
    pvLength_[ply] = ply;

    // Check for draw
    if (ply > 0 && state.isDraw()) {
        return eval::DRAW_SCORE;
    }

    // Leaf node: drop into quiescence search
    if (depth <= 0) {
        return quiescence(state, alpha, beta, ply);
    }

    // Periodically check time (every 4096 nodes to avoid overhead)
    nodes_++;
    if ((nodes_ & 4095) == 0 && shouldStop()) {
        return 0;
    }

    // ---- Transposition Table Probe ----
    TTEntry ttEntry;
    Move hashMove = Move::none();
    bool ttHit = tt_.probe(state.hash(), ttEntry);

    if (ttHit) {
        hashMove = Move::fromRaw(ttEntry.bestMove);

        // Use the TT entry if the stored depth is sufficient
        if (ttEntry.depth >= depth && ply > 0) {
            int ttScore = scoreFromTT(ttEntry.score, ply);

            if (ttEntry.flag == TT_EXACT) return ttScore;
            if (ttEntry.flag == TT_ALPHA && ttScore <= alpha) return alpha;
            if (ttEntry.flag == TT_BETA  && ttScore >= beta) return beta;
        }
    }

    // ---- Generate and order moves ----
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    // No legal moves: checkmate or stalemate
    if (moves.empty()) {
        if (state.board().isInCheck(state.sideToMove())) {
            return -(eval::MATE_SCORE - ply);  // Checkmate (closer = worse)
        }
        return eval::DRAW_SCORE;  // Stalemate
    }

    // Score moves for ordering
    orderer_.scoreMoves(moves, state.board(), hashMove, ply);

    // ---- Search each move ----
    Move bestMove = Move::none();
    int bestScore = -eval::MATE_SCORE;
    TTFlag ttFlag = TT_ALPHA;

    for (int i = 0; i < moves.size(); ++i) {
        // Incremental sort: pick the best-scored move
        moves.pickBest(i);
        Move move = moves[i];

        // Make the move
        UndoInfo undo = state.makeMove(move);

        // Recurse
        int score = -alphaBeta(state, depth - 1, -beta, -alpha, ply + 1);

        // Unmake the move
        state.unmakeMove(move, undo);

        // Time check
        if (shouldStop()) return 0;

        if (score > bestScore) {
            bestScore = score;
            bestMove = move;

            if (score > alpha) {
                alpha = score;
                ttFlag = TT_EXACT;

                // Update PV
                pvTable_[ply][ply] = move;
                for (int j = ply + 1; j < pvLength_[ply + 1]; ++j) {
                    pvTable_[ply][j] = pvTable_[ply + 1][j];
                }
                pvLength_[ply] = pvLength_[ply + 1];

                // Beta cutoff: this move is "too good" — opponent won't allow it
                if (score >= beta) {
                    ttFlag = TT_BETA;

                    // Record killer and history for quiet moves
                    if (!move.isCapture()) {
                        orderer_.addKillerMove(move, ply);
                        orderer_.addHistory(state.sideToMove(), move, depth);
                    }
                    break;
                }
            }
        }
    }

    // Store result in TT
    tt_.store(state.hash(), depth, scoreToTT(bestScore, ply), ttFlag, bestMove);

    return bestScore;
}

// ============================================================================
// Quiescence Search
// ============================================================================

int Search::quiescence(GameState& state, int alpha, int beta, int ply) {
    nodes_++;

    // Stand-pat: evaluate the position as-is
    int standPat = eval::evaluate(state);

    if (standPat >= beta) {
        return beta;  // Position is already too good; prune
    }

    if (standPat > alpha) {
        alpha = standPat;
    }

    // Generate only captures
    MoveList captures;
    movegen::generateCaptures(state.board(), captures);

    // Score captures for ordering
    orderer_.scoreMoves(captures, state.board(), Move::none(), ply);

    for (int i = 0; i < captures.size(); ++i) {
        captures.pickBest(i);
        Move move = captures[i];

        // Delta pruning: if the captured piece + a margin can't beat alpha,
        // skip this capture (it can't improve our position enough)
        // Skip this for promotions which can gain significant material
        if (!move.isPromotion()) {
            PieceType victim;
            if (move.isEnPassant()) {
                victim = PAWN;
            } else {
                Piece captured = state.board().pieceAt(move.to());
                if (captured == NO_PIECE) continue;
                victim = typeOf(captured);
            }
            if (standPat + PIECE_VALUES[victim] + 200 < alpha) {
                continue;  // Delta prune
            }
        }

        UndoInfo undo = state.makeMove(move);
        int score = -quiescence(state, -beta, -alpha, ply + 1);
        state.unmakeMove(move, undo);

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }

    return alpha;
}

} // namespace chess
