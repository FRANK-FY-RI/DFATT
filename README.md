# DFA Transition Table Generator (DFATT)

DFATT is a standalone, zero-dependency C++17 command-line tool that extracts the compressed DFA (Deterministic Finite Automaton) transition tables from a Flex-generated C scanner (`lex.yy.c`), reconstructs and optionally optimizes the rule-labeled automaton across all 256 byte inputs, and outputs it in up to three forms:

- A human-readable transition table printed to the terminal (`stdout`).
- A Graphviz `.dot` directed graph file (optional, via `-g`).
- A numeric transition table file (optional, via `-o`).

DFATT strictly accepts Flex-generated `.c` scanner files with inline compressed tables (`-Cem`, Flex's default) rather than `.l` specifications, so running the compiled binary requires **zero external runtime tools** (no `flex`, `make`, `g++`, `python`, or `dot`).

## Features

- **Standalone native executable:** Single C++17 binary (`dfatt`) backed by a reusable static library (`dfatt_core`), with no runtime dependencies beyond the standard C/C++ runtime.
- **Built-in Flex table parser & validator:** Links a pre-generated C11 Flex extraction scanner (`src/scanner/extractor.c`) directly into the binary—skipping C comments and string/char literals—to parse Flex's 7 inline DFA arrays (`yy_accept`, `yy_ec`, `yy_meta`, `yy_base`, `yy_def`, `yy_nxt`, `yy_chk`) plus `YY_NUL_EC` (or Flex 2.6 `yy_try_NUL_trans`). Upfront validation checks array dimensions, index bounds, `yy_def` acyclicity, and rejects unsupported `yy_acclist` tables.
- **Full 256-byte transition reconstruction:** Decompresses Flex's equivalence classes, meta-equivalence classes, base offsets, default fallback chains, and `NUL` (`0x00`) transitions, while dynamically selecting the largest equivalence class as the `"other"` fallback column.
- **Optimization levels (`-O0`–`-O3`):** Supports raw table inspection (`-O0`), template-prototype removal (`-O1`), BFS unreachable-state pruning (`-O2`), and Moore partition-refinement minimization preserving distinct accepting rule IDs (`-O3`).
- **Graphviz DOT export (`-g`):** Emits a `.dot` file with merged parallel edges, regex-style character-class range compression (e.g., `[0-9,A-Z,a-z]`, `[0x00-0x1F]`), start arrow, and double-circle accepting states. Does not auto-run Graphviz.
- **Readable symbol naming:** Maps bytes `0–255` (plus `256` for `other`) to printable ASCII, control mnemonics (`NUL`, `TAB`, `LF`, `SP`, `DEL`), and high-byte hex (`0x80`–`0xFF`) via `include/symbol_table.hpp`.

## Architecture

![DFATT Architecture](./assests/DFATT_architecture.png)

## Requirements

### To run the compiled binary
- None (standard C/C++ runtime only).

### To build `dfatt` from source
- **CMake 3.16+**
- **C11 & C++17 compilers** (`gcc`/`g++` or `clang`/`clang++`)

### Optional (for tests and benchmarks)
- **GoogleTest** (`DFATT_BUILD_TESTS=ON`, default) + `flex` and `gcc` (used by test fixtures and differential tests)
- **Google Benchmark** (`DFATT_BUILD_BENCHMARKS=ON`, default) + `flex` (generates the 20-scanner benchmark corpus)

## Building & Installing

### Full build (CLI + tests + benchmarks)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### CLI-only build (no GoogleTest, Google Benchmark, or Flex required)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DDFATT_BUILD_TESTS=OFF -DDFATT_BUILD_BENCHMARKS=OFF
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

## Optimization Levels

| Flag | Behavior |
| --- | --- |
| `-O0` | Enumerates all entries in Flex's `yy_base` array, including Flex's meta-equivalence-indexed row-compression template prototypes (`state >= \|yy_accept\|`). |
| `-O1` | Restricts rows to Flex's DFA state range (`1 .. \|yy_accept\| - 1`), removing template prototypes while still using them during decompression. No reachability or minimization pass is applied. |
| `-O2` | Starts from `-O1` and performs a breadth-first traversal from start state `1`. Unreachable states (such as Flex's `BOL` start state `2` and `EOB` state `3`) are removed and remaining states are compactly renumbered. |
| `-O3` | Applies `-O2` reachability pruning followed by Moore's partition-refinement algorithm, preserving distinct accepting rule IDs and collapsing non-accepting dead-end `ECHO` and `jamstate` sinks into dead state `0` (dropping unused `other` columns). |

In all modes, state `0` represents the dead-state destination, and emitted state rows are numbered from `1`.

## Testing & Benchmarking

### Run the GoogleTest suite (52 tests)

```bash
ctest --test-dir build --output-on-failure
```

The test suite covers Flex table parsing and negative/malformed-table checks, optimizer unit tests, full 256-byte `O1 == O2 == O3` product-automaton bisimulation and `-O3` minimality checks across 17 grammars, differential tokenization tests against compiled Flex oracle binaries across 9 grammars, and serializer/DOT export validation.

### Run the Google Benchmark suite (20-scanner corpus)

```bash
# Export static state-count, memory footprint, and compression-ratio CSV
./build/dfatt_bench --summary-csv

# Run stage latency and compressed-vs-dense lookup throughput benchmarks
./build/dfatt_bench
```

## Technical Research Paper

A technical analysis of Flex's compressed table representation, DFATT's algorithms, formal correctness proofs, implementation heuristics, architectural evolution, and empirical evaluation is available in [`paper/dfatt_paper.pdf`](paper/dfatt_paper.pdf) (LaTeX source in [`paper/dfatt_paper.tex`](paper/dfatt_paper.tex)).

## Known Limitations

- **Single start state (`1`):** DFATT models a single-root DFA anchored at Flex's `INITIAL` non-BOL start state `1`. Rules reachable only from BOL start state `2` (`^`-anchored patterns) or exclusive start conditions (`%x`) are pruned at `-O2`/`-O3` (emitting a canonical 1-state empty-language DFA when no rules are reachable from state `1`).
- **`yy_acclist` tables:** Scanners using `REJECT`, `%option reject`, or variable-length head+tail trailing context (`a+/b+`) emit `yy_acclist` offset tables and are explicitly rejected rather than misinterpreted.
- **Fixed trailing context (`a/b`, `a$`):** Reconstructed as the lookahead-inclusive automaton because Flex performs `yy_cp` backup in generated C `switch` actions rather than in the 7 DFA arrays.
- **Non-`-Cem` Flex modes:** Full/fast uncompressed tables (`-Cf`, `-CF`, `-C`), external serialized tables (`--tables-file`), and C++ scanner classes (`.cc`) are not supported.
- **Per-byte table columns & implicit dead state `0`:** While `.dot` edges compress contiguous runs into character-class ranges, `stdout` and `-o` tables expand each non-fallback byte into its own column; dead state `0` is omitted as a source row and has no explicit `0 -> 0` self-loop in `.dot` graphs.

## Repository Structure

```text
DFATT/
├── CMakeLists.txt
├── LICENSE
├── README.md
├── assests/                      # Architecture and algorithm diagrams
├── benchmarks/
│   ├── corpus/                   # 20 reproducible Flex benchmark specifications (.l)
│   └── dfatt_bench.cpp           # Google Benchmark suite (latencies, footprints, lookup)
├── include/
│   ├── dfa.hpp                   # Core DFA struct & OptLevel enum
│   ├── dot_exporter.hpp          # Graphviz DOT exporter interface
│   ├── flex_adapter.hpp          # Flex table decompression interface
│   ├── flex_parser.hpp           # Runtime Flex C-table parser & validator interface
│   ├── optimizer.hpp             # -O0..-O3 optimization passes
│   ├── serializer.hpp            # Terminal & numeric table serialization
│   └── symbol_table.hpp          # Byte-to-label lookup table (0..256)
├── paper/
│   ├── dfatt_paper.pdf           # Compiled technical research paper
│   ├── dfatt_paper.tex           # LaTeX manuscript source
│   ├── references.bib            # BibTeX bibliography
│   └── figures/                  # Vector PDF figures & generator script
├── src/
│   ├── main.cpp                  # CLI11 entry point & pipeline orchestration
│   ├── flex_parser.cpp           # Bridges extractor.c into validated FlexTables
│   ├── flex_adapter.cpp          # Reconstructs DFA transitions from FlexTables
│   ├── optimizer.cpp             # Unreachable pruning, Moore minimization, other-col finalization
│   ├── serializer.cpp            # stdout table & optional -o numeric file writer
│   ├── dot_exporter.cpp          # Optional -g Graphviz DOT writer
│   └── scanner/
│       └── extractor.c           # Pre-generated C11 Flex array extraction scanner
├── tests/                        # GoogleTest suite (parser, optimizer, differential, edge cases)
└── third_party/
    └── CLI/CLI11.hpp             # Vendored header-only CLI11 argument parser (BSD-3-Clause)
```

## License

DFATT is distributed under the [MIT License](LICENSE).

Copyright (c) 2026 Omkar Singh, Ayush Agarwal, Swaraj Somnath Unde
