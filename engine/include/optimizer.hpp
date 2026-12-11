#pragma once

#include "dfa.hpp"

DFA prune_unreachable(const DFA& dfa);
DFA minimize_dfa(const DFA& dfa);
void finalize_other_column(DFA& dfa);

// Runs the optimization pipeline corresponding to `opt`.
DFA optimize_dfa(DFA dfa, OptLevel opt);