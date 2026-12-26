#pragma once

#include "dfa.hpp"
#include "flex_adapter.hpp"
#include "flex_parser.hpp"
#include "optimizer.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <queue>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace dfatt_test {

struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& tag = "test") {
        static std::atomic<int> counter{0};
        const int id = counter.fetch_add(1);
        path = std::filesystem::temp_directory_path() /
               ("dfatt-" + tag + "-" + std::to_string(::getpid()) + "-" + std::to_string(id));
        std::filesystem::create_directories(path);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

struct ProcessResult {
    int exit_code = -1;
    std::string output;
};

inline ProcessResult run_process(const std::vector<std::string>& args) {
    ProcessResult res;
    int pipefd[2];
    if (::pipe(pipefd) != 0) return res;

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        return res;
    }

    if (pid == 0) {
        ::close(pipefd[0]);
        ::dup2(pipefd[1], STDOUT_FILENO);
        ::dup2(pipefd[1], STDERR_FILENO);
        ::close(pipefd[1]);

        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& a : args) {
            argv.push_back(const_cast<char*>(a.c_str()));
        }
        argv.push_back(nullptr);
        ::execvp(argv[0], argv.data());
        ::_exit(127);
    }

    ::close(pipefd[1]);
    char buf[4096];
    ssize_t n = 0;
    while ((n = ::read(pipefd[0], buf, sizeof(buf))) > 0) {
        res.output.append(buf, static_cast<size_t>(n));
    }
    ::close(pipefd[0]);

    int status = 0;
    if (::waitpid(pid, &status, 0) > 0 && WIFEXITED(status)) {
        res.exit_code = WEXITSTATUS(status);
    }
    return res;
}

inline std::filesystem::path write_text_file(const std::filesystem::path& p,
                                             const std::string& content) {
    std::ofstream out(p, std::ios::binary);
    out << content;
    out.close();
    return p;
}

inline std::filesystem::path generate_flex_c(const TempDir& dir,
                                             const std::string& name,
                                             const std::string& spec,
                                             const std::vector<std::string>& extra_flags = {}) {
    const auto l_path = dir.path / (name + ".l");
    const auto c_path = dir.path / (name + ".c");
    write_text_file(l_path, spec);

    std::vector<std::string> cmd = {"flex"};
    cmd.insert(cmd.end(), extra_flags.begin(), extra_flags.end());
    cmd.push_back("-o");
    cmd.push_back(c_path.string());
    cmd.push_back(l_path.string());

    auto res = run_process(cmd);
    EXPECT_EQ(res.exit_code, 0) << "flex failed for " << name << ":\n" << res.output;
    return c_path;
}

inline DFA build_dfa_from_c(const std::filesystem::path& c_path, OptLevel opt) {
    FlexTables tables;
    std::string error;
    EXPECT_TRUE(parse_flex_tables(c_path.string(), tables, error)) << error;
    DFA dfa = extract_raw_dfa(tables, opt);
    return optimize_dfa(std::move(dfa), opt);
}

// Expands a DFATT DFA into a complete 256-byte transition matrix per state.
// State 0 is always the dead sink.
inline std::vector<std::array<int, 256>> expand_to_dense_256(const DFA& dfa) {
    const int n = std::max(1, dfa.num_states());
    std::vector<std::array<int, 256>> dense(n);
    for (auto& row : dense) {
        row.fill(0);
    }

    int other_idx = -1;
    std::array<int, 256> byte_to_col;
    byte_to_col.fill(-1);

    for (size_t j = 0; j < dfa.symbols.size(); ++j) {
        const int sym = dfa.symbols[j];
        if (sym >= 0 && sym < 256) {
            byte_to_col[sym] = static_cast<int>(j);
        } else if (sym == 256) {
            other_idx = static_cast<int>(j);
        }
    }

    for (int s = 1; s < dfa.num_states(); ++s) {
        for (int b = 0; b < 256; ++b) {
            int col = byte_to_col[b];
            if (col < 0) col = other_idx;
            if (col >= 0) {
                int dst = dfa.transitions[s][col];
                dense[s][b] = (dst >= 0 && dst < n) ? dst : 0;
            }
        }
    }

    return dense;
}

struct EquivalenceResult {
    bool equivalent = true;
    std::vector<uint8_t> witness;
    int accept_a = 0;
    int accept_b = 0;
};

// Product-automaton BFS bisimulation check preserving exact accepting rule IDs
// across all byte inputs in [min_byte, 255].
inline EquivalenceResult check_dfa_equivalence(const DFA& a, const DFA& b, int min_byte = 1) {
    const auto dense_a = expand_to_dense_256(a);
    const auto dense_b = expand_to_dense_256(b);
    const int na = static_cast<int>(dense_a.size());
    const int nb = static_cast<int>(dense_b.size());

    auto acc_a = [&](int s) -> int {
        return (s > 0 && s < static_cast<int>(a.accept.size())) ? a.accept[s] : 0;
    };
    auto acc_b = [&](int s) -> int {
        return (s > 0 && s < static_cast<int>(b.accept.size())) ? b.accept[s] : 0;
    };

    const int start_a = (a.num_states() > 1) ? 1 : 0;
    const int start_b = (b.num_states() > 1) ? 1 : 0;

    std::vector<bool> vis(static_cast<size_t>(na) * static_cast<size_t>(nb), false);
    std::vector<int> parent(static_cast<size_t>(na) * static_cast<size_t>(nb), -1);
    std::vector<uint8_t> parent_sym(static_cast<size_t>(na) * static_cast<size_t>(nb), 0);

    auto encode = [nb](int sa, int sb) -> int { return sa * nb + sb; };

    std::queue<int> q;
    const int root = encode(start_a, start_b);
    vis[root] = true;
    q.push(root);

    while (!q.empty()) {
        const int cur = q.front();
        q.pop();
        const int sa = cur / nb;
        const int sb = cur % nb;

        if (acc_a(sa) != acc_b(sb)) {
            EquivalenceResult res;
            res.equivalent = false;
            res.accept_a = acc_a(sa);
            res.accept_b = acc_b(sb);
            for (int node = cur; parent[node] != -1; node = parent[node]) {
                res.witness.push_back(parent_sym[node]);
            }
            std::reverse(res.witness.begin(), res.witness.end());
            return res;
        }

        for (int ch = min_byte; ch < 256; ++ch) {
            const int nsa = dense_a[sa][ch];
            const int nsb = dense_b[sb][ch];
            const int nxt = encode(nsa, nsb);
            if (!vis[nxt]) {
                vis[nxt] = true;
                parent[nxt] = cur;
                parent_sym[nxt] = static_cast<uint8_t>(ch);
                q.push(nxt);
            }
        }
    }

    return {};
}

// Verifies that no two distinct states in `dfa` (including dead state 0) are
// pairwise Myhill-Nerode equivalent across [min_byte, 255].
inline bool is_minimal_dfa(const DFA& dfa, int min_byte = 1) {
    const auto dense = expand_to_dense_256(dfa);
    const int n = static_cast<int>(dense.size());
    std::vector<int> group(n, 0);
    int groups = 1;

    while (true) {
        std::map<std::vector<int>, int> mp;
        std::vector<int> next_group(n);
        for (int s = 0; s < n; ++s) {
            std::vector<int> key;
            key.reserve(258);
            key.push_back(group[s]);
            key.push_back(s > 0 && s < static_cast<int>(dfa.accept.size()) ? dfa.accept[s] : 0);
            for (int b = min_byte; b < 256; ++b) {
                key.push_back(group[dense[s][b]]);
            }
            auto [it, inserted] = mp.emplace(std::move(key), static_cast<int>(mp.size()));
            next_group[s] = it->second;
        }
        int cnt = static_cast<int>(mp.size());
        group = std::move(next_group);
        if (cnt == groups) break;
        groups = cnt;
    }

    return groups == n;
}

struct TokenMatch {
    int rule_id = 0; // 0 = default unmatched single byte
    int length = 0;

    bool operator==(const TokenMatch& o) const {
        return rule_id == o.rule_id && length == o.length;
    }
};

// Simulates Flex maximal-munch tokenization for the first token of `input`.
inline TokenMatch match_first_token(const std::vector<std::array<int, 256>>& dense,
                                    const DFA& dfa,
                                    const std::string& input) {
    if (input.empty()) return {0, 0};

    int state = (dfa.num_states() > 1) ? 1 : 0;
    int last_rule = 0;
    int last_len = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        const uint8_t b = static_cast<uint8_t>(input[i]);
        state = dense[state][b];
        if (state == 0) break;
        if (state < static_cast<int>(dfa.accept.size()) && dfa.accept[state] != 0) {
            last_rule = dfa.accept[state];
            last_len = static_cast<int>(i + 1);
        }
    }

    if (last_rule == 0) {
        return {0, 1}; // Flex implicit ECHO default rule consumes 1 byte
    }
    return {last_rule, last_len};
}

} // namespace dfatt_test
