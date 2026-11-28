#! /bin/bash

set -e

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ $# < 1 || $# > 2 ]]; then
    echo "Usage: $0 <lex_file.l> [ -O0 | -O1 | -O2 | -O3 ]"
    exit 1
fi
cd "$ROOT_DIR"
mkdir -p temp
mkdir -p build

lex -o temp/lex.yy.c $1
status=$?
if [[ $status != 0 ]]; then
    echo "lex file has error"
    exit 1
fi

gcc src/table_lexer.c -o temp/table_lexer
status=$?
if [[ $status != 0 ]]; then
    echo "Compilation failed"
    exit 1
fi
trap "rm -rf temp/" EXIT

# $1 is the lex file (.l) for which a Transition Table is to be made
touch temp/dfa_table.hpp
echo "#pragma once" >> temp/dfa_table.hpp
trap "rm -rf temp/" EXIT
echo "#include <cstdint>" >> temp/dfa_table.hpp
echo "using YY_CHAR = unsigned int;" >> temp/dfa_table.hpp
echo "using flex_int16_t = int16_t;" >> temp/dfa_table.hpp
temp/table_lexer <temp/lex.yy.c >> temp/dfa_table.hpp

g++ -std=c++11 -Iinclude -Itemp src/main.cpp -o temp/main
status=$?
if [[ $status != 0 ]]; then
    echo "Compilation failed"
    exit 1
fi

trap "rm -rf temp/" EXIT

if [[ $# == 1 ]]; then
    temp/main
fi

if [[ $# == 2 ]]; then
    temp/main "$2"
fi

trap "rm -rf temp/" EXIT

# save the plot of the DFA as an Image
python3 scripts/plot.py < temp/tt.txt

echo "The Automaton generated for the given Regular Expression is saved as build/graph.png"
