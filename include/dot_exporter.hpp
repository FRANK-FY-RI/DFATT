#pragma once

#include "dfa.hpp"
#include <string>

// Writes a Graphviz DOT representation of `dfa` to `output_path`.
bool write_dot_graph(const DFA& dfa, const std::string& output_path, std::string& error);
