# Chess-Verse Architecture

## Overview

Chess-Verse follows a layered architecture with clear separation of concerns:

```
┌─────────────────────────────────────────┐
│              main.cpp                   │
│         (UCI + CLI Interface)           │
├──────────────────┬──────────────────────┤
│    Engine Layer   │                     │
│  ┌──────────┐    │    ┌──────────────┐  │
│  │  Search  │◄───┼───►│     TT       │  │
│  │  α-β+ID  │    │    │ Transposition│  │
│  └────┬─────┘    │    └──────────────┘  │
│       │          │                      │
│  ┌────▼─────┐   │    ┌──────────────┐  │
│  │  Eval    │   │    │ Move Ordering │  │
│  │ PST+Mat  │   │    │ MVV-LVA+Kill │  │
│  └──────────┘   │    └──────────────┘  │
├──────────────────┴──────────────────────┤
│              Core Layer                 │
│  ┌──────────────────────────────────┐   │
│  │           GameState              │   │
│  │   make/unmake + draw detection   │   │
│  ├──────────────────────────────────┤   │
│  │          Board + MoveGen         │   │
│  │    bitboards + legal moves       │   │
│  ├──────────────────────────────────┤   │
│  │      Types + Attacks + Zobrist   │   │
│  │  enums, magic BB, hash tables    │   │
│  └──────────────────────────────────┘   │
└─────────────────────────────────────────┘
```

## Data Flow

### Move Generation Pipeline
```
Board State → Pseudo-Legal Generator → Legality Filter → Legal Move List
                    ↓                         ↓
             Attack Tables           Make/Check/Unmake
            (magic bitboards)         (copy approach)
```

### Search Pipeline
```
Position → Iterative Deepening Loop
                   ↓
           Alpha-Beta (depth d)
                   ↓
         ┌─────────┼──────────┐
         ↓         ↓          ↓
      TT Probe  Generate   Evaluate
         ↓      Moves        ↓
      Cutoff?  Order Moves  Static
         ↓         ↓        Score
       Return   Recurse
                   ↓
              Quiescence
            (captures only)
```

### Threads
The main thread only reads commands. `go` runs the search in one background
thread on a copy of the position (`SearchThread` in `main.cpp`), so `stop`,
`isready` and `quit` are answered while the engine is thinking.

## Key Design Decisions

### Why Bitboards?
- Standard industry approach (Stockfish, etc.)
- Enables **O(1) bulk operations** for attack generation
- Cache-friendly 64-bit operations map to hardware registers
- Magic bitboards provide O(1) sliding piece attacks

### Why Copy-Make for Legality?
- Simpler than tracking pins explicitly
- Correct by construction: make move → check king → unmake
- Trade-off: slightly slower but much easier to debug
- Suitable for this engine's strength level

### Why Tapered Evaluation?
- Single evaluation handles all game phases
- Smooth transition from opening/middlegame to endgame
- Separate PST tables capture phase-specific piece placement
- PeSTO values are well-tuned and widely validated

### Why Always-Replace TT?
- Simplest replacement scheme
- Works well in practice with age-based weighting
- More complex schemes (bucket, depth-preferred) offer marginal gains
  at the cost of significant complexity
