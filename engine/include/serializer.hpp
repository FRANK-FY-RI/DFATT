#pragma once

#include "dfa.hpp"
#include <string>

bool write_transition_table(const DFA& dfa, const std::string& output_path);
