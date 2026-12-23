#pragma once

#include "dfa.hpp"
#include <ostream>
#include <string>

void print_transition_table(const DFA& dfa, std::ostream& out);
bool write_transition_table(const DFA& dfa, const std::string& output_path, std::string& error);
