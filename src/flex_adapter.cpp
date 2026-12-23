#include "flex_adapter.hpp"

#include <algorithm>
#include <cstdint>

namespace {

int next_state(const FlexTables& t, int state, uint8_t input) {
    const int bound = static_cast<int>(t.yy_accept.size());
    uint8_t c = static_cast<uint8_t>(t.yy_ec[input]);

    while (t.yy_chk[t.yy_base[state] + c] != state) {
        state = t.yy_def[state];
        if (state == 0) return 0;
        if (state >= bound) c = static_cast<uint8_t>(t.yy_meta[c]);
    }

    return t.yy_nxt[t.yy_base[state] + c];
}

int accept_of(const FlexTables& t, int state, int max_rule) {
    const int n = static_cast<int>(t.yy_accept.size());
    if (state < 0 || state >= n) return 0;

    if (t.yy_accept[state] > 0 && t.yy_accept[state] <= max_rule - 2) {
        return t.yy_accept[state];
    }
    return 0;
}

} // namespace

DFA extract_raw_dfa(const FlexTables& tables, OptLevel opt) {
    DFA dfa;

    int other_char = -1;
    for (int i = 0; i < 256; ++i) {
        if (tables.yy_ec[i] > 1) {
            dfa.symbols.push_back(i);
        } else if (tables.yy_ec[i] == 1 && other_char == -1) {
            other_char = i;
        }
    }

    if (other_char != -1) {
        dfa.other_col = static_cast<int>(dfa.symbols.size());
        dfa.symbols.push_back(other_char);
    }

    const int n = (opt == OptLevel::O0)
                      ? static_cast<int>(tables.yy_base.size())
                      : static_cast<int>(tables.yy_accept.size());
    const size_t num_syms = dfa.symbols.size();

    const int max_rule = tables.yy_accept.empty()
                             ? 0
                             : *std::max_element(tables.yy_accept.begin(), tables.yy_accept.end());

    dfa.transitions.assign(n, std::vector<int>(num_syms, 0));
    dfa.accept.assign(n, 0);

    for (int i = 1; i < n; ++i) {
        dfa.accept[i] = accept_of(tables, i, max_rule);
        for (size_t j = 0; j < num_syms; ++j) {
            dfa.transitions[i][j] = next_state(tables, i, static_cast<uint8_t>(dfa.symbols[j]));
        }
    }

    return dfa;
}
