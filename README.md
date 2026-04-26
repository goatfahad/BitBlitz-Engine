# BitBlitz Chess Engine v1.0

A high-performance, CCRL 2000+ ELO chess engine built in C.

## 🚀 Features
- **12-Bitboard LERF Representation**: Industry-standard bitboard system for maximum speed.
- **Magic Bitboards**: Constant-time (O(1)) sliding piece attack generation.
- **PVS Search**: Principal Variation Search with Iterative Deepening.
- **Pruning Algorithms**:
  - Null Move Pruning (R=3)
  - Late Move Reduction (LMR)
  - Quiescence Search (to handle captures)
- **Tapered Evaluation**: Smooth interpolation between Midgame and Endgame scoring.
- **Zobrist Hashing**: Efficient position tracking and Transposition Table support.
- **UCI Protocol**: Fully compatible with GUIs like Arena, CuteChess, and Lichess.

## 🛠 Build Instructions

### Windows (MSVC)
To compile the engine using the Microsoft C++ compiler:
1. Open a terminal.
2. Run the `vcvars64.bat` script to set up the environment.
3. Compile with:
   ```bash
   cl.exe /O2 /Fe:bitblitz.exe bitblitz.c
   ```

### Windows (GCC/MinGW)
```bash
gcc -O3 -march=native -flto bitblitz.c -o bitblitz.exe
```

## 🎮 How to Play
1. Download a Chess GUI (e.g., [Arena](http://www.playwitharena.de/) or [CuteChess](https://cutechess.com/)).
2. Install a new **UCI** engine and point it to `bitblitz.exe`.
3. Challenge the engine!

## 📜 Documentation & Record Claims
- **BUILDS.md**: Detailed construction log of the 7 architectural phases.
- **TECHNIQUES.md**: Citations and explanations for the algorithms implemented.

---
*Created by Fahad (with AI Assistance).*
