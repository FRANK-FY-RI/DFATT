# DFA Transition Table Generator (DFATT)

DFATT is a standalone, zero-dependency C++ command-line tool that extracts the compressed DFA (Deterministic Finite Automaton) transition tables from a Flex-generated C scanner (`lex.yy.c`), reconstructs and optionally optimizes the automaton, and outputs it in up to three forms:

- A human-readable transition table printed to the terminal (`stdout`).
- A Graphviz `.dot` directed graph file (optional, via `-g`).
- A numeric transition table file (optional, via `-o`).

DFATT strictly accepts Flex-generated `.c` scanner files with inline tables rather than `.l` specifications, so end users need **zero external runtime tools** (no `flex`, `make`, `g++`, `python`, or `dot`).

## Features

- **Standalone native executable:** Single C++17 binary with no runtime dependencies beyond the standard C/C++ runtime.
- **Built-in Flex table parser:** Links a pre-generated Flex extraction scanner (`engine/src/scanner/extractor.c`) directly into the binary to parse Flex's 7 inline DFA arrays (`yy_accept`, `yy_ec`, `yy_meta`, `yy_base`, `yy_def`, `yy_nxt`, `yy_chk`) at runtime.
- **Transition reconstruction:** Reconstructs state transitions using Flex's equivalence classes, meta-equivalence classes, base offsets, fallback states, check table, and next-state table.
- **Optimization levels:** Supports `-O0`, `-O1`, `-O2` (BFS unreachable-state pruning), and `-O3` (Moore's partition refinement minimization).
- **Graphviz DOT export (`-g`):** Emits a `.dot` file with merged parallel edges, regex-style character-class range compression (e.g., `[a-z,0-9]`), start arrow, and double-circle accepting states. Does not auto-run Graphviz.
- **Readable symbol naming:** Maps bytes `0–255` (plus `256` for `other`) to printable ASCII, control mnemonics (`NUL`, `TAB`, `LF`, `SP`, `DEL`), and high-byte hex (`0x80`–`0xFF`) via `engine/include/symbol_table.hpp`.

## Architecture

![DFATT Architecture](./assests/DFATT_architecture.png)

## Requirements

### To run the compiled binary
- None (standard C/C++ runtime only).

### To build from source
- **CMake 3.16+**
- **C11 & C++17 compilers** (`gcc`/`g++` or `clang`/`clang++`)

## Building & Installing

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

This produces the standalone executable at `build/dfatt`.

### Install system-wide (optional)

```bash
sudo cmake --install build
```

To install to a custom prefix (default is `/usr/local`):

```bash
cmake --install build --prefix ~/.local
```

## Usage

First generate a C scanner from your Flex specification (if you don't already have one):

```bash
flex -o lex.yy.c scanner.l
```

Then run `dfatt` on the generated `.c` file:

```bash
dfatt lex.yy.c
```

With optimization, DOT graph output, and numeric table output:

```bash
dfatt lex.yy.c -O3 -g dfa.dot -o tt.txt
```

To render the `.dot` file later with Graphviz (optional, external):

```bash
dot -Tpng dfa.dot -o dfa.png
```

### Command-line arguments

```text
dfatt [OPTIONS] <lex.yy.c>
```

| Option | Purpose |
| --- | --- |
| `<lex.yy.c>` | Flex-generated C scanner file (`.c`, required). |
| `-O {0,1,2,3}` | Optimization level: `-O0`..`-O3` or `-O 0`..`3` (default `-O0`). |
| `-g`, `--graph PATH` | Write the DFA Graphviz `.dot` file to `PATH`. |
| `-o`, `--output PATH` | Write the numeric transition table to `PATH`. |
| `-h`, `--help` | Print usage information and exit. |
| `-V`, `--version` | Print version and exit. |

## Optimization levels

| Flag | Behavior |
| --- | --- |
| `-O0` | Uses the raw number of entries in Flex's `yy_base` array, including the external ghost-state range. |
| `-O1` | Uses the number of entries in Flex's `yy_accept` array, excluding the external ghost-state range. No reachability or minimization pass is applied. |
| `-O2` | Starts from the reduced state range and performs a breadth-first traversal from start state `1`. Unreachable states are removed, and the remaining states are compactly renumbered. |
| `-O3` | Performs the same reachability reduction as `-O2`, then applies Moore's partition refinement algorithm to minimize the DFA while preserving distinct accepting rule IDs. |

In all modes, state `0` is the dead-state destination, and emitted state rows are numbered from `1`.

## Repository Structure

```text
DFATT/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── assests/                      # Diagrams and images
├── third_party/
│   └── CLI/CLI11.hpp             # Vendored header-only CLI11 argument parser (BSD-3-Clause)
└── engine/
    ├── include/
    │   ├── dfa.hpp               # Core DFA struct & OptLevel enum
    │   ├── dot_exporter.hpp      # Graphviz DOT exporter interface
    │   ├── flex_adapter.hpp      # Flex table decompression interface
    │   ├── flex_parser.hpp       # Runtime Flex C-table parser interface
    │   ├── optimizer.hpp         # -O0..-O3 optimization passes
    │   ├── serializer.hpp        # Terminal & numeric table serialization
    │   └── symbol_table.hpp      # Byte-to-label lookup table (0..256)
    └── src/
        ├── main.cpp              # CLI entry point & pipeline orchestration
        ├── flex_parser.cpp       # Bridges extractor.c into FlexTables vectors
        ├── flex_adapter.cpp      # Reconstructs DFA transitions from FlexTables
        ├── optimizer.cpp         # Unreachable pruning, Moore minimization, other-col finalization
        ├── serializer.cpp        # stdout table & optional -o numeric file writer
        ├── dot_exporter.cpp      # Optional -g Graphviz DOT writer
        └── scanner/
            └── extractor.c       # Pre-generated Flex array extraction scanner
```

## License

DFATT is distributed under the [MIT License](LICENSE).

Copyright (c) 2026 Omkar Singh, Ayush Agarwal, Swaraj Somnath Unde
