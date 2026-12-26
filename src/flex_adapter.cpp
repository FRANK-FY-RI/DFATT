#include "flex_adapter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace {

int next_state_ec(const FlexTables& t, int state, int ec) {
    const int bound = static_cast<int>(t.yy_accept.size());
    int c = (state >= bound) ? t.yy_meta[ec] : ec;

    while (t.yy_chk[t.yy_base[state] + c] != state) {
        state = t.yy_def[state];
        if (state == 0) return 0;
        if (state >= bound) c = t.yy_meta[c];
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

// Identifies the equivalence class to represent as the fallback ("other") column.
// Selects the largest equivalence class (freq > 1), breaking ties in favor of an
// equivalence class that transitions from start state 1 directly to a non-accepting
// sink/ECHO state, and then by lowest class ID.
int select_fallback_ec(const FlexTables& t,
                       const std::array<int, 256>& byte_ec,
                       int max_rule) {
    const int meta_n = static_cast<int>(t.yy_meta.size());
    std::vector<int> freq(static_cast<size_t>(meta_n), 0);
    for (int b = 0; b < 256; ++b) {
        if (byte_ec[b] >= 1 && byte_ec[b] < meta_n) {
            ++freq[byte_ec[b]];
        }
    }

    const int accept_n = static_cast<int>(t.yy_accept.size());
    const int jam_base = (accept_n > 1) ? t.yy_base[accept_n - 1] : -1;

    auto is_dead_from_start = [&](int ec) -> bool {
        if (accept_n <= 1) return true;
        const int dst = next_state_ec(t, 1, ec);
        if (dst == 0) return true;
        if (accept_of(t, dst, max_rule) != 0) return false;
        return dst == accept_n - 1 || (dst < accept_n && t.yy_base[dst] == jam_base);
    };

    int best_ec = -1;
    int best_freq = 1; // Only collapse a class containing >= 2 bytes
    bool best_dead = false;

    for (int ec = 1; ec < meta_n; ++ec) {
        if (freq[ec] <= 1) continue;
        const bool dead = is_dead_from_start(ec);
        if (freq[ec] > best_freq || (freq[ec] == best_freq && dead && !best_dead)) {
            best_ec = ec;
            best_freq = freq[ec];
            best_dead = dead;
        }
    }

    return best_ec;
}

} // namespace

DFA extract_raw_dfa(const FlexTables& tables, OptLevel opt) {
    DFA dfa;

    const int max_rule = tables.yy_accept.empty()
                             ? 0
                             : *std::max_element(tables.yy_accept.begin(), tables.yy_accept.end());

    std::array<int, 256> byte_ec{};
    byte_ec[0] = (tables.nul_ec >= 1) ? tables.nul_ec : 0;
    for (int b = 1; b < 256; ++b) {
        byte_ec[b] = tables.yy_ec[b];
    }

    const int fallback_ec = select_fallback_ec(tables, byte_ec, max_rule);

    std::vector<int> sym_ecs;
    int other_byte = -1;

    for (int b = 0; b < 256; ++b) {
        const int ec = byte_ec[b];
        if (ec <= 0) continue;
        if (ec != fallback_ec) {
            dfa.symbols.push_back(b);
            sym_ecs.push_back(ec);
        } else if (other_byte == -1) {
            other_byte = b;
        }
    }

    if (other_byte != -1) {
        dfa.other_col = static_cast<int>(dfa.symbols.size());
        dfa.symbols.push_back(other_byte);
        sym_ecs.push_back(fallback_ec);
    }

    const int n = (opt == OptLevel::O0)
                      ? static_cast<int>(tables.yy_base.size())
                      : static_cast<int>(tables.yy_accept.size());
    const size_t num_syms = dfa.symbols.size();

    dfa.transitions.assign(n, std::vector<int>(num_syms, 0));
    dfa.accept.assign(n, 0);

    for (int i = 1; i < n; ++i) {
        dfa.accept[i] = accept_of(tables, i, max_rule);
        for (size_t j = 0; j < num_syms; ++j) {
            dfa.transitions[i][j] = next_state_ec(tables, i, sym_ecs[j]);
        }
    }

    return dfa;
}
