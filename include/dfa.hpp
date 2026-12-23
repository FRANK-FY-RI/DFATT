#pragma once

#include <vector>

enum class OptLevel { O0 = 0, O1 = 1, O2 = 2, O3 = 3 };

struct DFA {
    std::vector<int> symbols;
    std::vector<std::vector<int>> transitions; // [state][sym_idx], state 0 = dead
    std::vector<int> accept;                   // [state], 0 = non-accepting, >0 = rule ID
    int other_col = -1;                        // index in `symbols` for fallback class

    int num_states() const {
        return static_cast<int>(transitions.size());
    }

    std::vector<int> final_states() const {
        std::vector<int> finals;
        for (int i = 1; i < num_states(); ++i) {
            if (accept[i] != 0) finals.push_back(i);
        }
        return finals;
    }
};