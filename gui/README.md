# Chess-Verse GUI

Desktop app for playing against Chess-Verse, with move hints and
"Pass the Controller to AI". Works offline.

Needs Node 24, Rust, CMake and a C++17 compiler.

| Command (in `gui/`) | What it does |
|---|---|
| `npm ci` | Install the libraries |
| `npm run dev` | Build the engine and open the app |
| `npm test` | Test the interface and play one game with the real engine |
| `npm run package` | Build the Windows installer |

The installer appears in `src-tauri/target/release/bundle/nsis/`.
Run `npm run engine` once before `npm test` or `cargo test`.

## Structure

- `src/game/`: rules, clocks, undo and PGN (`game.ts`); who moves next (`controller.ts`)
- `src/players/`: anything that can choose a move. A new kind of player, such
  as an LLM, implements `Player` in `types.ts`; its moves are always checked
- `src/ui/`, `src/App.tsx`: what you see
- `src-tauri/`: runs the engine processes and saves PGN files
