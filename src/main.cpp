/**
 * @file main.cpp
 * @brief Chess-Verse engine entry point.
 *
 * Supports two modes of operation:
 * 1. UCI Protocol: Standard interface for chess GUIs (Arena, CuteChess, etc.)
 * 2. Interactive CLI: Human-friendly mode with board display
 *
 * UCI Commands supported:
 *   uci       → Engine identification
 *   isready   → Readiness check
 *   ucinewgame → Reset engine state
 *   position  → Set position (startpos or FEN)
 *   go        → Start searching
 *   stop      → Stop searching
 *   quit      → Exit
 *
 * CLI Commands (non-UCI):
 *   display / d  → Print current board
 *   moves        → List all legal moves
 *   perft N      → Run perft test at depth N
 *   play         → Enter interactive play mode
 */

#include "core/board/bitboard.hpp"
#include "core/pieces/attacks.hpp"
#include "core/game/zobrist.hpp"
#include "core/game/gamestate.hpp"
#include "core/move/movegen.hpp"
#include "engine/search/search.hpp"
#include "engine/search/timeman.hpp"
#include "engine/evaluation/evaluation.hpp"
#include "utils/notation.hpp"
#include "utils/output.hpp"
#include "utils/timer.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace chess;

// Range advertised for the UCI "Hash" option
static constexpr int MIN_HASH_MB = 1;
static constexpr int MAX_HASH_MB = 1024;

// ============================================================================
// Initialization
// ============================================================================

/**
 * @brief Initialize all subsystems. Must be called once before anything else.
 */
static void initAll() {
    bitboard::init();
    attacks::init();
    zobrist::init();
}

// ============================================================================
// Perft: Move Generation Correctness Test
// ============================================================================

/**
 * @brief Count total leaf nodes at a given depth.
 *
 * Perft (PERFormance Test) is the gold standard for validating move generation.
 * The node counts at each depth for the starting position are well-known.
 *
 * @param state Current game state.
 * @param depth Remaining depth.
 * @return Number of leaf nodes.
 */
static uint64_t perft(GameState& state, int depth) {
    if (depth == 0) return 1;

    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    uint64_t nodes = 0;
    for (int i = 0; i < moves.size(); ++i) {
        UndoInfo undo = state.makeMove(moves[i]);
        nodes += perft(state, depth - 1);
        state.unmakeMove(moves[i], undo);
    }

    return nodes;
}

/**
 * @brief Run perft with detailed per-move breakdown (divide).
 */
static void perftDivide(GameState& state, int depth) {
    MoveList moves;
    movegen::generateLegalMoves(state.board(), moves);

    uint64_t totalNodes = 0;

    for (int i = 0; i < moves.size(); ++i) {
        UndoInfo undo = state.makeMove(moves[i]);
        uint64_t nodes = perft(state, depth - 1);
        state.unmakeMove(moves[i], undo);

        std::cout << notation::moveToUCI(moves[i]) << ": " << nodes << std::endl;
        totalNodes += nodes;
    }

    std::cout << "\nTotal: " << totalNodes << " nodes" << std::endl;
}

// ============================================================================
// UCI Protocol Handler
// ============================================================================

/**
 * @brief Handle the "position" UCI command.
 *
 * Format:
 *   position startpos [moves e2e4 d7d5 ...]
 *   position fen <fen-string> [moves e2e4 d7d5 ...]
 */
static void handlePosition(GameState& state, std::istringstream& ss) {
    std::string token;
    ss >> token;

    if (token == "startpos") {
        state.setStartPosition();
    } else if (token == "fen") {
        std::string fen;
        // Read 6 FEN components
        for (int i = 0; i < 6 && (ss >> token); ++i) {
            if (token == "moves") {
                // "moves" appeared before all 6 FEN parts
                // Re-parse from what we have
                break;
            }
            if (i > 0) fen += " ";
            fen += token;
        }
        if (!state.setFromFEN(fen)) {
            std::cerr << "Invalid FEN: " << fen << std::endl;
            return;
        }
    }

    // Apply moves if present
    if (token != "moves") {
        ss >> token;
    }

    if (token == "moves") {
        while (ss >> token) {
            Move move = notation::UCIToMove(token, state.board());
            if (move.isNull()) {
                std::cerr << "Invalid move: " << token << std::endl;
                break;
            }
            state.makeMove(move);
        }
    }
}

/**
 * @brief Runs searches in the background so that the main loop keeps reading input.
 *
 * While a search is running, only this class may touch the engine. Commands that
 * need the engine must call stop() first.
 */
class SearchThread {
public:
    explicit SearchThread(Search& engine) : engine_(engine) {}
    ~SearchThread() { stop(); }

    SearchThread(const SearchThread&) = delete;
    SearchThread& operator=(const SearchThread&) = delete;

    /** @brief Start searching a copy of the position; prints "bestmove" when done. */
    void start(GameState state, SearchLimits limits) {
        stop();
        thread_ = std::thread([this, state, limits]() mutable {
            SearchResult result = engine_.findBestMove(state, limits);
            // UCI: "go infinite" must not answer before "stop"
            while (limits.infinite && !engine_.stopRequested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            printLine("bestmove " + notation::moveToUCI(result.bestMove));
        });
    }

    /** @brief Stop any running search and wait until it has printed its move. */
    void stop() {
        if (!thread_.joinable()) return;
        engine_.stop();
        thread_.join();
        engine_.clearStop();
    }

private:
    Search& engine_;
    std::thread thread_;
};

/**
 * @brief Handle the "go" UCI command.
 *
 * Format:
 *   go depth N
 *   go movetime N
 *   go infinite
 *   go wtime N btime N [winc N] [binc N] [movestogo N]
 */
static void handleGo(const GameState& state, SearchThread& search, std::istringstream& ss) {
    SearchLimits limits;
    int depth = 0, movesToGo = 0;
    int64_t moveTime = 0, remaining = 0, increment = 0;
    bool hasDepth = false, hasMoveTime = false, hasClock = false;
    const bool white = state.sideToMove() == WHITE;

    std::string token;
    while (ss >> token) {
        if (token == "depth") hasDepth = static_cast<bool>(ss >> depth);
        else if (token == "movetime") hasMoveTime = static_cast<bool>(ss >> moveTime);
        else if (token == "infinite") limits.infinite = true;
        else if (token == (white ? "wtime" : "btime")) hasClock = static_cast<bool>(ss >> remaining);
        else if (token == (white ? "winc" : "binc")) ss >> increment;
        else if (token == "movestogo") ss >> movesToGo;
    }

    if (hasDepth) limits.maxDepth = std::max(1, depth);

    // "infinite" overrides the clock; an explicit move time overrides it too
    if (!limits.infinite) {
        if (hasMoveTime) limits.moveTimeMs = std::max<int64_t>(1, moveTime);
        else if (hasClock) limits.moveTimeMs = allocateTime(remaining, increment, movesToGo);
        else if (!hasDepth) limits.maxDepth = 6;  // Default when no limit is given
    }

    search.start(state, limits);
}

/**
 * @brief Handle the "setoption" UCI command.
 *
 * Format:
 *   setoption name Hash value N
 */
static void handleSetOption(SearchThread& search, Search& engine, std::istringstream& ss) {
    std::string nameKeyword, name, valueKeyword;
    int64_t sizeMB = 0;
    ss >> nameKeyword >> name >> valueKeyword;
    if (name != "Hash") return;

    if (!(ss >> sizeMB)) {
        std::cerr << "Invalid Hash value" << std::endl;
        return;
    }
    search.stop();
    engine.setHashSize(static_cast<size_t>(
        std::clamp<int64_t>(sizeMB, MIN_HASH_MB, MAX_HASH_MB)));
}

// ============================================================================
// Interactive Play Mode
// ============================================================================

static void playInteractive(GameState& state, Search& engine) {
    std::cout << "\n===========================================\n";
    std::cout << "  Chess-Verse Interactive Mode\n";
    std::cout << "  Enter moves in algebraic notation (e.g., e2e4)\n";
    std::cout << "  Commands: quit, undo, display\n";
    std::cout << "===========================================\n\n";

    state.setStartPosition();
    state.board().print();

    // Moves played so far, so that "undo" can take them back
    std::vector<std::pair<Move, UndoInfo>> played;

    while (true) {
        Color side = state.sideToMove();
        std::cout << "\n" << (side == WHITE ? "White" : "Black") << " to move: ";

        std::string input;
        if (!std::getline(std::cin, input) || input == "quit") break;
        if (input.empty()) continue;

        if (input == "display" || input == "d") {
            state.board().print();
            continue;
        }

        if (input == "undo") {
            if (played.empty()) {
                std::cout << "Nothing to undo.\n";
                continue;
            }
            // Take back the engine's reply and the player's move
            for (int i = 0; i < 2; ++i) {
                state.unmakeMove(played.back().first, played.back().second);
                played.pop_back();
            }
            state.board().print();
            continue;
        }

        // Try to parse as a move
        Move move = notation::UCIToMove(input, state.board());
        if (move.isNull()) {
            std::cout << "Invalid move. Legal moves: ";
            MoveList moves;
            movegen::generateLegalMoves(state.board(), moves);
            for (int i = 0; i < moves.size(); ++i) {
                std::cout << notation::moveToUCI(moves[i]);
                if (i < moves.size() - 1) std::cout << ", ";
            }
            std::cout << std::endl;
            continue;
        }

        played.emplace_back(move, state.makeMove(move));
        state.board().print();

        // Check for game over
        if (movegen::isCheckmate(state.board())) {
            std::cout << (side == WHITE ? "White" : "Black") << " wins by checkmate!\n";
            break;
        }
        if (movegen::isStalemate(state.board())) {
            std::cout << "Draw by stalemate!\n";
            break;
        }
        if (state.isDraw()) {
            std::cout << "Draw!\n";
            break;
        }

        // Engine responds
        std::cout << "\nEngine thinking...\n";
        SearchLimits limits;
        limits.maxDepth = 6;
        limits.moveTimeMs = 5000;  // 5 seconds max

        SearchResult result = engine.findBestMove(state, limits);
        if (result.bestMove.isNull()) {
            std::cout << "Engine has no legal moves.\n";
            break;
        }

        std::cout << "Engine plays: " << notation::moveToUCI(result.bestMove)
                  << " (score: " << scoreToUCI(result.score) << ", depth: " << result.depth << ")\n\n";

        played.emplace_back(result.bestMove, state.makeMove(result.bestMove));
        state.board().print();

        // Check game over after engine move
        if (movegen::isCheckmate(state.board())) {
            std::cout << "Engine wins by checkmate!\n";
            break;
        }
        if (movegen::isStalemate(state.board())) {
            std::cout << "Draw by stalemate!\n";
            break;
        }
        if (state.isDraw()) {
            std::cout << "Draw!\n";
            break;
        }
    }
}

// ============================================================================
// Main Loop
// ============================================================================

int main() {
    initAll();

    GameState state;
    Search engine;
    SearchThread search(engine);

    std::string line;

    while (std::getline(std::cin, line)) {
        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if (cmd.empty()) continue;

        // ---- UCI Protocol Commands ----

        if (cmd == "uci") {
            std::cout << "id name Chess-Verse 0.1.0" << std::endl;
            std::cout << "id author Chess-Verse Contributors" << std::endl;
            std::cout << "option name Hash type spin default 64 min " << MIN_HASH_MB
                      << " max " << MAX_HASH_MB << std::endl;
            std::cout << "uciok" << std::endl;
        }
        else if (cmd == "isready") {
            printLine("readyok");
        }
        else if (cmd == "ucinewgame") {
            search.stop();
            engine.clear();
            state.setStartPosition();
        }
        else if (cmd == "position") {
            handlePosition(state, ss);
        }
        else if (cmd == "go") {
            handleGo(state, search, ss);
        }
        else if (cmd == "stop") {
            search.stop();
        }
        else if (cmd == "setoption") {
            handleSetOption(search, engine, ss);
        }
        else if (cmd == "quit") {
            break;
        }

        // ---- CLI / Debug Commands ----

        else if (cmd == "display" || cmd == "d") {
            state.board().print();
        }
        else if (cmd == "moves") {
            MoveList moves;
            movegen::generateLegalMoves(state.board(), moves);
            std::cout << "Legal moves (" << moves.size() << "):" << std::endl;
            for (int i = 0; i < moves.size(); ++i) {
                std::cout << notation::moveToUCI(moves[i]);
                if (i < moves.size() - 1) std::cout << ", ";
            }
            std::cout << std::endl;
        }
        else if (cmd == "perft") {
            int depth = 5;
            ss >> depth;
            Timer t("Perft " + std::to_string(depth));
            perftDivide(state, depth);
        }
        else if (cmd == "eval") {
            int score = eval::evaluate(state);
            std::cout << "Evaluation: " << score << " cp (from "
                      << (state.sideToMove() == WHITE ? "White" : "Black")
                      << "'s perspective)" << std::endl;
        }
        else if (cmd == "play") {
            search.stop();
            playInteractive(state, engine);
        }
        else if (cmd == "bench") {
            // Quick benchmark: search starting position to depth 6
            search.stop();
            state.setStartPosition();
            SearchLimits limits;
            limits.maxDepth = 6;
            Timer t("Bench");
            SearchResult result = engine.findBestMove(state, limits);
            std::cout << "Best move: " << notation::moveToUCI(result.bestMove)
                      << " Score: " << result.score << " cp"
                      << " Nodes: " << result.nodes
                      << " Depth: " << result.depth << std::endl;
        }
        else {
            std::cerr << "Unknown command: " << cmd << std::endl;
        }
    }

    return 0;
}
