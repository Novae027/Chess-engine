# Chess Engine

A UCI chess engine written from scratch in C++20, with its own board GUI. It scores about 50% against Stockfish limited to 2500 Elo.

I built it for a two-part YouTube series, where I keep improving it until it beats me.

<!-- ![The GUI](docs/gui.png) -->

## Strength

Played with [fastchess](https://github.com/Disservin/fastchess) against Stockfish with `UCI_LimitStrength` on, 2 seconds per move:

| Stockfish `UCI_Elo` | Score |
|---|---|
| 2400 | 63% |
| 2500 | 50% |
| 2600 | 28% |

This is Stockfish's own scale, so it's not the same as a FIDE or chess.com rating.

## Features

**Board**
- Bitboards, one for each piece type and colour
- Magic bitboards for rook, bishop and queen moves
- Full move generation: castling, en passant and promotions
- Checked with perft against known values

**Search**
- Negamax with alpha-beta pruning
- Iterative deepening with a time limit
- Move ordering: table move, captures (MVV-LVA), promotions, killer moves
- Quiescence search
- Transposition table with Zobrist hashing
- Null move pruning
- Late move reductions
- Check extensions
- Repetition and 50-move rule detection

**Evaluation**
- Material and piece-square tables (PeSTO), blended between middlegame and endgame
- Passed pawn bonus

**GUI**
- Play against the engine as white or black
- Eval bar, search depth and node count
- Bitboard overlay that shows what the engine sees

## How much pruning helps

Nodes searched at depth 4 from the [Kiwipete](https://www.chessprogramming.org/Perft_Results) position, counting material only:

| Search | Nodes |
|---|---|
| Plain minimax | 4,185,553 |
| Alpha-beta with move ordering | 7,021 |

Both find the same score.

## Build

You need Windows and Visual Studio with the C++ desktop workload.

1. Clone the repo and open `Chess_Engine.slnx`.
2. Choose **Release** and **x64**. Debug is much slower.
3. Right-click the project you want and choose **Set as Startup Project**:
   - `Chess_Engine` is the engine in a console
   - `ChessGUI` is the board
4. Press **Ctrl+F5**.

`ChessGUI` also needs [GLFW](https://www.glfw.org/download.html). Download the 64-bit Windows binaries and set its `include` and `lib-vc2022` folders in the project properties.

## Use it in a chess program

The engine speaks UCI, so it works in programs like Cute Chess, Arena and En Croissant. Add the engine's `.exe` as a new UCI engine.

You can also type commands in the console:

```
position startpos moves e2e4 e7e5
go movetime 2000
```

| Command | What it does |
|---|---|
| `go depth 8` | search to a fixed depth |
| `go movetime 2000` | search for 2 seconds |
| `d` | print the board |
| `perft 5` | count all positions 5 plies deep |
| `test` | run the built-in tests |

## Code

| File | What's in it |
|---|---|
| `types.h` | pieces, moves and basic types |
| `board.cpp` | bitboards, magics, move generation, making moves, hashing |
| `search.cpp` | evaluation and search |
| `main.cpp` | UCI and tests |
| `ChessGUI/gui.cpp` | the GUI |

The GUI uses the same `board.cpp` and `search.cpp` as the engine, so every change to the engine shows up there too.

## Credits

- [Chess Programming Wiki](https://www.chessprogramming.org/) for most of the ideas
- PeSTO piece-square tables by Ronald Friederich, from the Chess Programming Wiki (CC BY-SA 3.0)
- Chess pieces by Colin M.L. Burnett (CC BY-SA 3.0)
- [Dear ImGui](https://github.com/ocornut/imgui), [GLFW](https://www.glfw.org/) and [stb_image](https://github.com/nothings/stb)
