# ♔ Chess-Verse

<p align="center">
  <strong>A UCI chess engine in modern C++17, with a desktop app to play against it</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-v0.1.0-blue" alt="Version">
  <img src="https://img.shields.io/badge/language-C%2B%2B17-orange" alt="C++17">
  <img src="https://img.shields.io/badge/license-MIT-green" alt="License">
  <img src="https://img.shields.io/badge/build-CMake-red" alt="CMake">
  <a href="https://github.com/yann-gamedev/chess-verse/actions/workflows/ci.yml"><img src="https://github.com/yann-gamedev/chess-verse/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
</p>

<p align="center">
  <a href="https://github.com/yann-gamedev/chess-verse/releases/latest"><strong>Download for Windows</strong></a>
</p>

<p align="center">
  <img src="docs/images/gui.png" width="800" alt="The Chess-Verse app during a game: an orange arrow on the board shows the suggested move, next to the clocks, the move list and the button Pass the Controller to AI">
</p>

---

## 📖 Description

**Chess-Verse** is a chess engine built from scratch in C++17, designed for clarity and correctness. It features bitboard-based board representation, magic bitboard move generation, and an alpha-beta search engine with iterative deepening and quiescence search.

This project demonstrates expertise in:
- Low-level bitwise programming and memory-efficient data structures
- Game tree search algorithms and pruning techniques
- Software architecture and modular design in C++

## ✨ Features

- **Bitboard Board Representation** — 12 bitboards with mailbox redundancy for O(1) lookups
- **Magic Bitboards** — O(1) sliding piece attack generation (bishop, rook, queen)
- **Complete Legal Move Generation** — Castling, en passant, promotions, check detection
- **Alpha-Beta Search with Iterative Deepening** — Finds the best move within time constraints
- **Quiescence Search** — Eliminates the horizon effect by searching capture sequences
- **Transposition Table** — Zobrist hash-based caching of search results (configurable size)
- **Move Ordering** — Hash move, MVV-LVA captures, killer moves, history heuristic
- **Tapered Evaluation** — Interpolates between middlegame and endgame piece-square tables
- **Positional Evaluation** — Pawn structure, king safety, bishop pair bonus
- **Desktop App** — Play with move hints, and hand your side over to the engine at any time
- **UCI Protocol Support** — Compatible with Arena, CuteChess, and other chess GUIs
- **Interactive CLI** — Play against the engine from the command line
- **Perft Testing** — Built-in move generation validation

## 🏗️ Architecture

```
chess-verse/
│
├── src/
│   ├── core/                    # Chess fundamentals
│   │   ├── board/               # Board representation & bitboard utilities
│   │   │   ├── types.hpp        # Fundamental types (Square, Color, Piece, etc.)
│   │   │   ├── bitboard.hpp/cpp # Bit manipulation & precomputed tables
│   │   │   └── board.hpp/cpp    # Board class with FEN support
│   │   │
│   │   ├── pieces/              # Piece attack generation
│   │   │   └── attacks.hpp/cpp  # Magic bitboards for sliding pieces
│   │   │
│   │   ├── move/                # Move encoding & generation
│   │   │   ├── move.hpp         # 16-bit move encoding
│   │   │   ├── movelist.hpp     # Stack-allocated move list
│   │   │   └── movegen.hpp/cpp  # Legal move generator
│   │   │
│   │   └── game/                # Game state management
│   │       ├── gamestate.hpp/cpp # Make/unmake, draw detection
│   │       └── zobrist.hpp/cpp  # Position hashing
│   │
│   ├── engine/                  # Search & evaluation
│   │   ├── evaluation/          # Position evaluation
│   │   │   ├── pst.hpp          # Piece-square tables (PeSTO)
│   │   │   └── evaluation.hpp/cpp # Tapered eval function
│   │   │
│   │   ├── search/              # Game tree search
│   │   │   ├── search.hpp/cpp   # Alpha-beta + iterative deepening
│   │   │   └── timeman.hpp      # Time per move from the game clock
│   │   │
│   │   ├── ordering/            # Move ordering heuristics
│   │   │   └── moveorder.hpp/cpp # MVV-LVA, killers, history
│   │   │
│   │   └── transposition/       # Hash table for caching
│   │       └── tt.hpp/cpp       # Transposition table
│   │
│   ├── utils/                   # Utilities
│   │   ├── notation.hpp/cpp     # Algebraic notation parsing
│   │   ├── output.hpp           # Thread-safe line output
│   │   └── timer.hpp            # RAII timer
│   │
│   └── main.cpp                 # Entry point (UCI + CLI)
│
├── tests/                       # Google Test unit tests & UCI end-to-end tests
├── .github/workflows/           # CI: build and test on Linux and Windows
├── gui/                         # Desktop app (Tauri + React)
├── docs/                        # Documentation
├── CMakeLists.txt               # Build configuration
├── .gitignore
├── LICENSE                      # MIT License
└── README.md
```

### Component Responsibilities

| Component | Responsibility |
|-----------|---------------|
| `core/board` | Board state representation, bitboard operations, FEN I/O |
| `core/pieces` | Attack generation via magic bitboards |
| `core/move` | Move encoding, legal move generation with all special rules |
| `core/game` | Game state with make/unmake, Zobrist hashing, draw detection |
| `engine/evaluation` | Static position evaluation with tapered PST |
| `engine/search` | Alpha-beta search with iterative deepening & quiescence |
| `engine/ordering` | Move ordering heuristics (MVV-LVA, killers, history) |
| `engine/transposition` | Hash table for caching search results |
| `utils` | Notation parsing, timer utility |

## 🧠 Algorithms

### Board Representation: Bitboards
Each piece type for each color gets a 64-bit integer where each bit represents one square. This enables O(1) bulk operations via bitwise AND/OR/XOR/shift. Sliding piece attacks use **magic bitboards** for O(1) lookups.

### Search: Iterative Deepening Alpha-Beta
- **Minimax** with **Alpha-Beta pruning**: Searches the game tree, pruning branches that can't affect the result
- **Iterative Deepening**: Searches to depth 1, 2, 3... allowing time management and better move ordering
- **Quiescence Search**: At leaf nodes, continues searching captures to stabilize evaluation
- **Transposition Table**: Caches positions using Zobrist hashing to avoid redundant work

### Move Ordering
Good move ordering is critical for pruning efficiency:
1. **Hash move** from transposition table
2. **Captures** ordered by MVV-LVA (Most Valuable Victim – Least Valuable Attacker)
3. **Killer moves** — quiet moves that caused beta cutoffs at the same depth
4. **History heuristic** — tracks moves that frequently cause cutoffs

### Evaluation: Tapered PeSTO
- **Material balance** (P=100, N=320, B=330, R=500, Q=900)
- **Piece-Square Tables** with separate middlegame and endgame values
- **Game phase interpolation** between MG and EG evaluations
- **Pawn structure** (doubled, isolated, passed pawn bonuses)
- **King safety** (pawn shield evaluation)
- **Bishop pair bonus**

## 🚀 How to Build

### Prerequisites
- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.16+
- Git (for fetching Google Test)

### Build Steps

```bash
# Clone the repository
git clone https://github.com/yann-gamedev/chess-verse.git
cd chess-verse

# Create build directory
mkdir build && cd build

# Configure (Release mode for performance)
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build . --config Release

# Run the engine
./chess-verse          # Linux/macOS
chess-verse.exe        # Windows
```

### Run Tests

```bash
cd build
cmake --build . --config Debug
ctest -C Debug --output-on-failure
```

Python 3 is optional; with it, `ctest` also runs end-to-end UCI tests (`tests/uci_test.py`).

## 🎮 Usage

### Desktop App

Download the installer from the [latest release](https://github.com/yann-gamedev/chess-verse/releases/latest).
The engine is included and the app works offline. The installer is not signed
yet, so Windows may show a warning. The interface is in Indonesian.

- Play White or Black at three levels, with or without a clock
- See the suggested move as an arrow, with its score
- **Pass the Controller to AI** lets the engine play your side; take back control at any time
- Undo moves and save the game as PGN

To build the app yourself, see [gui/README.md](gui/README.md).

### UCI Mode (for Chess GUIs)
Connect the engine to any UCI-compatible chess GUI (Arena, CuteChess, etc.):

```
uci
> id name Chess-Verse 0.1.0
> id author Chess-Verse Contributors
> uciok

isready
> readyok

position startpos
go depth 8
> info depth 1 score cp 32 nodes 21 time 0 nps 0 ...
> info depth 2 score cp 0 nodes 84 time 1 nps 84000 ...
> ...
> bestmove e2e4
```

### Interactive Play Mode

```
play
> Chess-Verse Interactive Mode
> Enter moves in algebraic notation (e.g., e2e4)

White to move: e2e4
> [board display]

Engine thinking...
> Engine plays: e7e5 (score: cp -20, depth: 6)
```

### CLI Commands

| Command | Description |
|---------|-------------|
| `uci` | Start UCI protocol mode |
| `play` | Interactive play mode (`undo`, `display`, `quit` inside) |
| `d` / `display` | Print current board state |
| `moves` | List all legal moves |
| `perft N` | Run perft test at depth N |
| `eval` | Show static evaluation |
| `bench` | Quick performance benchmark |
| `quit` | Exit the engine |

### Example Gameplay

```
$ ./chess-verse
play

  +---+---+---+---+---+---+---+---+
8 | r | n | b | q | k | b | n | r |
  +---+---+---+---+---+---+---+---+
7 | p | p | p | p | p | p | p | p |
  +---+---+---+---+---+---+---+---+
6 |   |   |   |   |   |   |   |   |
  +---+---+---+---+---+---+---+---+
5 |   |   |   |   |   |   |   |   |
  +---+---+---+---+---+---+---+---+
4 |   |   |   |   |   |   |   |   |
  +---+---+---+---+---+---+---+---+
3 |   |   |   |   |   |   |   |   |
  +---+---+---+---+---+---+---+---+
2 | P | P | P | P | P | P | P | P |
  +---+---+---+---+---+---+---+---+
1 | R | N | B | Q | K | B | N | R |
  +---+---+---+---+---+---+---+---+
    a   b   c   d   e   f   g   h

White to move: e2e4

Engine thinking...
Engine plays: e7e5 (score: cp -20, depth: 6)
```

## 🔮 Future Improvements

- [ ] **Null Move Pruning** — Prune positions where even passing the turn stays above beta
- [ ] **Late Move Reductions (LMR)** — Search later moves at reduced depth
- [ ] **Aspiration Windows** — Narrow alpha-beta window for faster search
- [ ] **Pondering** — Think on opponent's time
- [ ] **Opening Book** — Database of known openings
- [ ] **Endgame Tablebases** — Perfect play in endgames (Syzygy)
- [ ] **Multi-threaded Search** — Lazy SMP for parallel search
- [ ] **NNUE Evaluation** — Neural network-based evaluation
- [ ] **SEE (Static Exchange Evaluation)** — Better capture pruning
- [ ] **Texel Tuning** — Automatic parameter optimization

## 🤝 Contributing

Contributions are welcome! Here's how to get started:

1. **Fork** the repository
2. **Create** a feature branch: `git checkout -b feature/amazing-feature`
3. **Commit** your changes: `git commit -m 'Add amazing feature'`
4. **Push** to the branch: `git push origin feature/amazing-feature`
5. **Open** a Pull Request

### Code Style
- Modern C++17 features encouraged
- Consistent naming: `camelCase` for functions, `PascalCase` for types, `UPPER_CASE` for constants
- Meaningful comments, especially for algorithmic logic
- Include unit tests for new features

## 📄 License

This project is licensed under the MIT License — see the [LICENSE](LICENSE) file for details.

## 📚 References

- [Chess Programming Wiki](https://www.chessprogramming.org/) — Comprehensive chess programming resource
- [PeSTO Evaluation](https://www.chessprogramming.org/PeSTO%27s_Evaluation_Function) — Piece-square table values
- [Magic Bitboards](https://www.chessprogramming.org/Magic_Bitboards) — Sliding piece attack generation
- [Stockfish](https://github.com/official-stockfish/Stockfish) — The strongest open-source engine

---

<p align="center">
  <em>Built with ♟️ and C++17</em>
</p>
