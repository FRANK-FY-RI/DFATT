#pragma once

#include "dfa.hpp"

#include <array>
#include <string>

using SymbolNames = std::array<std::string, 257>;

bool load_symbol_names(const std::string& path, SymbolNames& names);
bool write_transition_table(const DFA& dfa,
                            const SymbolNames& names,
                            const std::string& output_path);