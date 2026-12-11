#!/usr/bin/env python3

import subprocess
import sys
import tempfile
from pathlib import Path

argc = int(len(sys.argv))

if argc < 2 or argc > 3:
    print(f"Usage: {sys.argv[0]} <lex_file.l> [ -O0 | -O1 | -O2 | -O3 ]")
    exit(1)

if argc == 3 and sys.argv[2] not in ("-O0", "-O1", "-O2", "-O3"):
    print("Invalid optimization level", file=sys.stderr)
    sys.exit(1)


TEMP_DIR = tempfile.TemporaryDirectory(prefix="dfatt-")
TEMP_PATH = Path(TEMP_DIR.name)

PROJECT_ROOT = Path(__file__).resolve().parent.parent

optimization_level = sys.argv[2] if argc == 3 else None


"""
Scanner Generation
Input: sample lex file
Output: temporary C scanner file - lex.yy.c
"""
LEX_OUTPUT = Path(TEMP_DIR.name) / "lex.yy.c"

try:
    subprocess.run(["lex", "-o", str(LEX_OUTPUT), sys.argv[1]], check=True)
except (OSError, subprocess.CalledProcessError):
    print("lex file has error", file=sys.stderr)
    sys.exit(1)


"""
Table Extraction
Input: lex.yy.c
Output: temporary hpp header file - dfa_table.hpp
"""
DFA_HEADER = TEMP_PATH / "dfa_table.hpp"
TABLE_LEXER = PROJECT_ROOT / "build" / "tools" / "table_lexer"

# compile the table lexer
try:
    subprocess.run(
        ["make", "table_lexer"],
        cwd=PROJECT_ROOT,
        check=True,
    )
except (OSError, subprocess.CalledProcessError):
    print("Unable to compile table lexer", file=sys.stderr)
    sys.exit(1)


# extract the tables from the C scanner file
try:
    with DFA_HEADER.open("w", encoding="utf-8") as header:
        header.write(
            "#pragma once\n"
            "#include <cstdint>\n"
            "using YY_CHAR = unsigned int;\n"
            "using flex_int16_t = int16_t;\n"
        )
        header.flush()

        with LEX_OUTPUT.open("rb") as scanner:
            subprocess.run(
                [str(TABLE_LEXER)],
                stdin=scanner,
                stdout=header,
                check=True,
            )
except (OSError, subprocess.CalledProcessError):
    print("Table Extraction failed", file=sys.stderr)
    sys.exit(1)


"""
Transition Table Generation
Input: dfa_table.hpp, optimization level
Output: temporary text file containing transition table and final states - tt.txt
"""
TT_GENERATOR = TEMP_PATH / "transition_table"
TT_OUTPUT = TEMP_PATH / "tt.txt"

try:
    subprocess.run(
        ["make",
         "transition_table",
         f"DFA_HEADER={DFA_HEADER}",
         f"TEMP_DIR={TEMP_PATH}"],
        cwd=PROJECT_ROOT,
        check=True
    )
except (OSError, subprocess.CalledProcessError):
    print("Compilation of Transition table generator failed", file=sys.stderr)
    sys.exit(1)


SYMBOL_MAPPING = PROJECT_ROOT / "data" / "symbol_names.tsv"
cmd = [str(TT_GENERATOR), str(SYMBOL_MAPPING)]
if optimization_level:
    cmd.append(optimization_level)
cmd.append(str(TT_OUTPUT))

try:
    subprocess.run(cmd, cwd=TEMP_PATH, check=True)
except (OSError, subprocess.CalledProcessError):
    print("Transition table generation failed", file=sys.stderr)
    sys.exit(1)

"""
DFA Plot Generation
Input: tt.txt
Output: permanent PNG image file of the Automata - build/graph.png
"""
PLOT_ENGINE = PROJECT_ROOT / "scripts" / "plot.py"
VENV_PYTHON = PROJECT_ROOT / ".venv" / "bin" / "python"

try:
    with TT_OUTPUT.open("r", encoding="utf-8") as tt_file:
        subprocess.run(
            [str(VENV_PYTHON), str(PLOT_ENGINE)],
            stdin=tt_file,
            cwd=PROJECT_ROOT,
            check=True,
        )
except (OSError, subprocess.CalledProcessError):
    print("Graph generation failed", file=sys.stderr)
    sys.exit(1)
