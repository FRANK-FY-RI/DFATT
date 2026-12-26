#include "test_helpers.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

using dfatt_test::TempDir;
using dfatt_test::TokenMatch;
using dfatt_test::build_dfa_from_c;
using dfatt_test::expand_to_dense_256;
using dfatt_test::match_first_token;
using dfatt_test::run_process;
using dfatt_test::write_text_file;

struct DiffCase {
    std::string name;
    std::vector<std::string> rules;
    std::vector<uint8_t> alphabet;
    int exhaustive_max_len;
};

// Generates a Flex scanner C file with a batch main() that evaluates the first
// token (rule_id, yyleng) for each hex-encoded input line, compiles it with gcc,
// and returns the path to the generated .c file and compiled oracle binary.
void build_flex_oracle(const TempDir& dir,
                       const DiffCase& tc,
                       std::filesystem::path& out_c,
                       std::filesystem::path& out_bin) {
    std::ostringstream lspec;
    lspec << "%option noyywrap nounput noinput\n"
          << "%{\n"
          << "#include <stdio.h>\n"
          << "#include <stdlib.h>\n"
          << "static int g_len = 0;\n"
          << "#define ECHO do { g_len = (int)yyleng; return 0; } while (0)\n"
          << "%}\n"
          << "%%\n";
    for (size_t i = 0; i < tc.rules.size(); ++i) {
        lspec << tc.rules[i] << " { g_len = (int)yyleng; return " << (i + 1) << "; }\n";
    }
    lspec << "%%\n"
          << "int main(int argc, char** argv) {\n"
          << "    if (argc < 2) return 2;\n"
          << "    FILE* fp = fopen(argv[1], \"r\");\n"
          << "    if (!fp) return 3;\n"
          << "    int n = 0;\n"
          << "    while (fscanf(fp, \"%d\", &n) == 1) {\n"
          << "        char* buf = (char*)malloc((size_t)(n + 1));\n"
          << "        for (int i = 0; i < n; ++i) {\n"
          << "            unsigned int byte_val = 0;\n"
          << "            if (fscanf(fp, \"%x\", &byte_val) != 1) return 4;\n"
          << "            buf[i] = (char)byte_val;\n"
          << "        }\n"
          << "        buf[n] = '\\0';\n"
          << "        YY_BUFFER_STATE bs = yy_scan_bytes(buf, n);\n"
          << "        g_len = 0;\n"
          << "        int rule = yylex();\n"
          << "        printf(\"%d %d\\n\", rule, g_len);\n"
          << "        yy_delete_buffer(bs);\n"
          << "        free(buf);\n"
          << "    }\n"
          << "    fclose(fp);\n"
          << "    return 0;\n"
          << "}\n";

    const auto l_path = write_text_file(dir.path / (tc.name + ".l"), lspec.str());
    out_c = dir.path / (tc.name + ".c");
    out_bin = dir.path / (tc.name + "_oracle");

    auto flex_res = run_process({"flex", "-o", out_c.string(), l_path.string()});
    ASSERT_EQ(flex_res.exit_code, 0) << "flex failed:\n" << flex_res.output;

    auto gcc_res = run_process({"gcc", "-O2", out_c.string(), "-o", out_bin.string()});
    ASSERT_EQ(gcc_res.exit_code, 0) << "gcc failed:\n" << gcc_res.output;
}

void append_exhaustive_strings(const std::vector<uint8_t>& alphabet,
                               int max_len,
                               std::string& cur,
                               std::vector<std::string>& out) {
    if (!cur.empty()) out.push_back(cur);
    if (static_cast<int>(cur.size()) == max_len) return;
    for (uint8_t ch : alphabet) {
        cur.push_back(static_cast<char>(ch));
        append_exhaustive_strings(alphabet, max_len, cur, out);
        cur.pop_back();
    }
}

class DifferentialFlexTest : public ::testing::TestWithParam<DiffCase> {};

TEST_P(DifferentialFlexTest, MatchesCompiledFlexScannerAcrossAllOptLevels) {
    const auto& tc = GetParam();
    TempDir dir("diff-" + tc.name);

    std::filesystem::path c_path;
    std::filesystem::path bin_path;
    build_flex_oracle(dir, tc, c_path, bin_path);
    ASSERT_FALSE(HasFatalFailure());

    // Build exhaustive + seeded random test corpus
    std::vector<std::string> inputs;
    std::string scratch;
    append_exhaustive_strings(tc.alphabet, tc.exhaustive_max_len, scratch, inputs);

    std::mt19937 rng(20261226u);
    std::uniform_int_distribution<size_t> sym_dist(0, tc.alphabet.size() - 1);
    std::uniform_int_distribution<int> len_dist(1, 20);
    for (int i = 0; i < 400; ++i) {
        const int len = len_dist(rng);
        std::string s;
        s.reserve(static_cast<size_t>(len));
        for (int k = 0; k < len; ++k) {
            s.push_back(static_cast<char>(tc.alphabet[sym_dist(rng)]));
        }
        inputs.push_back(std::move(s));
    }

    // Write batch input file for the compiled Flex oracle
    std::ostringstream batch;
    for (const auto& s : inputs) {
        batch << s.size();
        for (unsigned char c : s) {
            char hex[8];
            std::snprintf(hex, sizeof(hex), " %02x", c);
            batch << hex;
        }
        batch << '\n';
    }
    const auto batch_path = write_text_file(dir.path / "inputs.txt", batch.str());

    auto oracle_res = run_process({bin_path.string(), batch_path.string()});
    ASSERT_EQ(oracle_res.exit_code, 0) << "oracle failed:\n" << oracle_res.output;

    std::vector<TokenMatch> expected;
    expected.reserve(inputs.size());
    std::istringstream iss(oracle_res.output);
    int r = 0, l = 0;
    while (iss >> r >> l) {
        expected.push_back({r, l});
    }
    ASSERT_EQ(expected.size(), inputs.size());

    for (OptLevel opt : {OptLevel::O1, OptLevel::O2, OptLevel::O3}) {
        const DFA dfa = build_dfa_from_c(c_path, opt);
        const auto dense = expand_to_dense_256(dfa);

        for (size_t i = 0; i < inputs.size(); ++i) {
            const TokenMatch got = match_first_token(dense, dfa, inputs[i]);
            ASSERT_EQ(got, expected[i])
                << "Mismatch in " << tc.name << " at -O" << static_cast<int>(opt)
                << " on input index " << i << " (len=" << inputs[i].size() << ")"
                << ": DFATT=(" << got.rule_id << "," << got.length << ")"
                << " vs Flex=(" << expected[i].rule_id << "," << expected[i].length << ")";
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
    FlexOracleSuite,
    DifferentialFlexTest,
    ::testing::Values(
        DiffCase{"literal_ab", {"\"ab\""}, {'a', 'b', 'c'}, 5},
        DiffCase{"kleene_a_star_b", {"a*b"}, {'a', 'b', 'x'}, 5},
        DiffCase{"alternation_plus", {"(aab|cab|bab)+"}, {'a', 'b', 'c', 'z'}, 4},
        DiffCase{"bounded_rep", {"a{2,4}b"}, {'a', 'b', 'x'}, 5},
        DiffCase{"negated_class", {"[^abc]"}, {'a', 'b', 'c', 'd', '\n'}, 4},
        DiffCase{"dot_star", {".*"}, {'a', 'b', '\n', ' '}, 4},
        DiffCase{"tab_and_dot", {"\\t", "."}, {'\t', '\n', 'a', ' '}, 4},
        DiffCase{"multi_overlap", {"ab", "cd", "(a*b|c*d)"}, {'a', 'b', 'c', 'd', 'z'}, 4},
        DiffCase{"keywords_ident", {"\"if\"", "\"in\"", "[a-z]+"}, {'i', 'f', 'n', 'a', '0'}, 4}
    ),
    [](const ::testing::TestParamInfo<DiffCase>& info) { return info.param.name; });

} // namespace
