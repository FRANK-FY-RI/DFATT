#include "flex_adapter.hpp"

#include <algorithm>
#include <cstdint>

using YY_CHAR = unsigned int;
using flex_int16_t = int16_t;

#include "flex_table.hpp"

namespace {

constexpr int raw_state_count() {
    return static_cast<int>(sizeof(yy_base) / sizeof(yy_base[0]));
}

constexpr int reduced_state_count() {
    return static_cast<int>(sizeof(yy_accept) / sizeof(yy_accept[0]));
}

int next_state(int state, uint8_t input) {
    constexpr int bound = reduced_state_count();
    uint8_t c = yy_ec[input];

    while (yy_chk[yy_base[state] + c] != state) {
        state = yy_def[state];
        if (state == 0) return 0;
        if (state >= bound) c = yy_meta[c];
    }

    return yy_nxt[yy_base[state] + c];
}

int accept_of(int state) {
    constexpr int n = reduced_state_count();
    if (state < 0 || state >= n) return 0;

    static const int max_rule =
        (n > 0) ? *std::max_element(yy_accept, yy_accept + n) : 0;

    if (yy_accept[state] > 0 && yy_accept[state] <= max_rule - 2) {
        return yy_accept[state];
    }
    return 0;
}

} // namespace

DFA extract_raw_dfa(OptLevel opt) {
    DFA dfa;

    int other_char = -1;
    for (int i = 0; i < 256; ++i) {
        if (yy_ec[i] > 1) {
            dfa.symbols.push_back(i);
        } else if (yy_ec[i] == 1 && other_char == -1) {
            other_char = i;
        }
    }

    if (other_char != -1) {
        dfa.other_col = static_cast<int>(dfa.symbols.size());
        dfa.symbols.push_back(other_char);
    }

    const int n = (opt == OptLevel::O0) ? raw_state_count() : reduced_state_count();
    const size_t num_syms = dfa.symbols.size();

    dfa.transitions.assign(n, std::vector<int>(num_syms, 0));
    dfa.accept.assign(n, 0);

    for (int i = 1; i < n; ++i) {
        dfa.accept[i] = accept_of(i);
        for (size_t j = 0; j < num_syms; ++j) {
            dfa.transitions[i][j] = next_state(i, static_cast<uint8_t>(dfa.symbols[j]));
        }
    }

    return dfa;
}