#include "optimizer.hpp"

#include <map>
#include <queue>
#include <utility>

DFA prune_unreachable(const DFA& dfa) {
    const int n = dfa.num_states();
    const size_t m = dfa.symbols.size();

    std::vector<bool> vis(n, false);
    std::queue<int> q;

    if (n > 1) {
        q.push(1);
        vis[1] = true;
    }

    while (!q.empty()) {
        int u = q.front();
        q.pop();

        for (size_t j = 0; j < m; ++j) {
            int v = dfa.transitions[u][j];
            if (v > 0 && v < n && !vis[v]) {
                vis[v] = true;
                q.push(v);
            }
        }
    }

    std::vector<int> remap(n, 0);
    int cnt = 1;
    for (int i = 1; i < n; ++i) {
        if (vis[i]) remap[i] = cnt++;
    }

    DFA out;
    out.symbols = dfa.symbols;
    out.other_col = dfa.other_col;
    out.transitions.assign(cnt, std::vector<int>(m, 0));
    out.accept.assign(cnt, 0);

    for (int i = 1; i < n; ++i) {
        if (!vis[i]) continue;
        int ni = remap[i];
        out.accept[ni] = dfa.accept[i];
        for (size_t j = 0; j < m; ++j) {
            int to = dfa.transitions[i][j];
            out.transitions[ni][j] = (to > 0 && to < n) ? remap[to] : 0;
        }
    }

    return out;
}

DFA minimize_dfa(const DFA& dfa) {
    const int n = dfa.num_states();
    const size_t m = dfa.symbols.size();
    if (n == 0) return dfa;

    std::vector<int> group(n, 0);
    int groups = 1;

    while (true) {
        std::map<std::vector<int>, int> mp;
        std::vector<int> new_group(n);

        for (int i = 0; i < n; ++i) {
            std::vector<int> key;
            key.reserve(m + 2);
            key.push_back(group[i]);
            key.push_back(dfa.accept[i]);

            for (size_t j = 0; j < m; ++j) {
                int nxt = dfa.transitions[i][j];
                if (nxt < 0 || nxt >= n) nxt = 0;
                key.push_back(group[nxt]);
            }

            auto [it, inserted] = mp.emplace(std::move(key), static_cast<int>(mp.size()));
            new_group[i] = it->second;
        }

        int cnt = static_cast<int>(mp.size());
        group = std::move(new_group);
        if (cnt == groups) break;
        groups = cnt;
    }

    const int dead = group[0];
    if (n > 1 && group[1] == dead) {
        // Empty language from start state 1: preserve a canonical 1-state
        // non-accepting automaton (state 0 = dead sink, state 1 = start -> 0)
        // so start_state == 1 remains valid for serialization and DOT export.
        DFA out;
        out.symbols = dfa.symbols;
        out.other_col = dfa.other_col;
        out.transitions.assign(2, std::vector<int>(m, 0));
        out.accept.assign(2, 0);
        return out;
    }

    std::vector<int> id(groups, -1);
    id[dead] = 0;

    int nxt = 1;
    if (n > 1) {
        int start = group[1];
        if (start != dead) id[start] = nxt++;
    }
    for (int i = 0; i < groups; ++i) {
        if (id[i] == -1) id[i] = nxt++;
    }

    std::vector<int> rep(groups, -1);
    for (int i = 0; i < n; ++i) {
        if (rep[group[i]] == -1) rep[group[i]] = i;
    }

    DFA out;
    out.symbols = dfa.symbols;
    out.other_col = dfa.other_col;
    out.transitions.assign(nxt, std::vector<int>(m, 0));
    out.accept.assign(nxt, 0);

    for (int i = 0; i < groups; ++i) {
        int s = rep[i];
        int ni = id[i];

        for (size_t j = 0; j < m; ++j) {
            int to = dfa.transitions[s][j];
            if (to < 0 || to >= n) to = 0;
            out.transitions[ni][j] = id[group[to]];
        }

        if (ni != 0) {
            out.accept[ni] = dfa.accept[s];
        }
    }

    return out;
}

void finalize_other_column(DFA& dfa) {
    if (dfa.other_col < 0) return;

    bool other_used = false;
    for (int i = 0; i < dfa.num_states(); ++i) {
        if (dfa.transitions[i][dfa.other_col] != 0) {
            other_used = true;
            break;
        }
    }

    if (other_used) {
        dfa.symbols[dfa.other_col] = 256;
    } else {
        dfa.symbols.erase(dfa.symbols.begin() + dfa.other_col);
        for (auto& row : dfa.transitions) {
            row.erase(row.begin() + dfa.other_col);
        }
        dfa.other_col = -1;
    }
}

DFA optimize_dfa(DFA dfa, OptLevel opt) {
    if (opt == OptLevel::O2 || opt == OptLevel::O3) {
        dfa = prune_unreachable(dfa);
    }
    if (opt == OptLevel::O3) {
        dfa = minimize_dfa(dfa);
    }
    finalize_other_column(dfa);
    return dfa;
}