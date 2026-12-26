#include "dot_exporter.hpp"
#include "flex_adapter.hpp"
#include "flex_parser.hpp"
#include "optimizer.hpp"
#include "test_helpers.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace {

using dfatt_test::TempDir;
using dfatt_test::build_dfa_from_c;
using dfatt_test::generate_flex_c;
using dfatt_test::run_process;
using dfatt_test::write_text_file;

TEST(CliValidationTest, RejectsNonCExtensionAndOutOfRangeOpt) {
    TempDir dir("cli-val");
    const auto l_path = write_text_file(dir.path / "sample.l", "%option noyywrap\n%%\nab {}\n%%\n");
    const auto c_path = generate_flex_c(dir, "ok", "%option noyywrap\n%%\nab {}\n%%\n");

    auto bad_ext = run_process({DFATT_CLI_PATH, l_path.string()});
    EXPECT_NE(bad_ext.exit_code, 0);

    auto bad_opt = run_process({DFATT_CLI_PATH, c_path.string(), "-O5"});
    EXPECT_NE(bad_opt.exit_code, 0);

    auto ok_res = run_process({DFATT_CLI_PATH, c_path.string(), "-O3"});
    EXPECT_EQ(ok_res.exit_code, 0);
}

// ============================================================================
// Regression Tests for Proposals 2a-2e
// ============================================================================

// Proposal 2a: Flex emits yy_acclist when %option reject is active; yy_accept
// stores offsets rather than rule IDs and must not be silently misinterpreted.
TEST(EdgeCasesTest, RejectsYyAcclistOnRejectOption) {
    TempDir dir("edge-reject");
    const auto c_path = generate_flex_c(
        dir, "reject_opt",
        "%option noyywrap reject\n"
        "%%\n"
        "ab { }\n"
        "abc { }\n"
        "%%\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_acclist"), std::string::npos);
}

// Proposal 2a: Variable-length head + tail trailing context (a+/b+) also emits yy_acclist.
TEST(EdgeCasesTest, RejectsYyAcclistOnVariableTrailingContext) {
    TempDir dir("edge-var-trail");
    const auto c_path = generate_flex_c(
        dir, "var_trail",
        "%option noyywrap\n"
        "%%\n"
        "a+/b+ { }\n"
        "%%\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_acclist"), std::string::npos);
}

// Proposal 2b: Malformed Flex tables with out-of-range offsets or cyclic yy_def must fail safely.
TEST(EdgeCasesTest, RejectsMalformedOutOfBoundsAndCyclicTables) {
    TempDir dir("edge-malformed");
    std::string ec = "static const int yy_ec[256] = { 0";
    for (int i = 1; i < 256; ++i) ec += ", 1";
    ec += " };\n";

    // Cyclic yy_def: state 1 -> 2 -> 1
    const auto cyclic_c = write_text_file(
        dir.path / "cyclic.c",
        "static const int yy_accept[3] = { 0, 0, 3 };\n" + ec +
        "static const int yy_meta[2] = { 0, 1 };\n"
        "static const int yy_base[3] = { 0, 0, 0 };\n"
        "static const int yy_def[3] = { 0, 2, 1 };\n"
        "static const int yy_nxt[3] = { 0, 0, 0 };\n"
        "static const int yy_chk[3] = { 0, 99, 99 };\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(cyclic_c.string(), tables, error));

    // Out-of-bounds yy_base offset
    const auto oob_c = write_text_file(
        dir.path / "oob.c",
        "static const int yy_accept[3] = { 0, 0, 3 };\n" + ec +
        "static const int yy_meta[2] = { 0, 1 };\n"
        "static const int yy_base[3] = { 0, 9999, 0 };\n"
        "static const int yy_def[3] = { 0, 0, 0 };\n"
        "static const int yy_nxt[3] = { 0, 0, 0 };\n"
        "static const int yy_chk[3] = { 0, 0, 0 };\n");

    EXPECT_FALSE(parse_flex_tables(oob_c.string(), tables, error));
}

// Proposal 2c: Empty-language scanner from start state 1 (e.g., ^ab only) must
// still yield a valid 1-state minimized DFA (state 1 -> 0) and export DOT cleanly.
TEST(EdgeCasesTest, EmptyLanguageBolOnlyScannerProducesValidDfaAndDot) {
    TempDir dir("edge-bol-empty");
    const auto c_path = generate_flex_c(
        dir, "bol",
        "%option noyywrap\n"
        "%%\n"
        "^ab { }\n"
        "%%\n");

    const DFA d3 = build_dfa_from_c(c_path, OptLevel::O3);
    ASSERT_GE(d3.num_states(), 2); // state 0 (dead) + state 1 (start)
    EXPECT_TRUE(d3.final_states().empty());

    std::string error;
    const auto dot_path = dir.path / "bol.dot";
    EXPECT_TRUE(write_dot_graph(d3, dot_path.string(), error)) << error;
}

// Proposal 2d: When a rule explicitly matches bytes including 0x01 (SOH), Flex assigns
// yy_ec[1..5] = 1 and unmentioned bytes yy_ec[6..255] = 2. DFATT must not mislabel
// {0x01..0x05} as "other" or expand 250 dead bytes into explicit columns.
TEST(EdgeCasesTest, Byte0x01RuleNotMislabeledAsOther) {
    TempDir dir("edge-soh");
    const auto c_path = generate_flex_c(
        dir, "ctrl",
        "%option noyywrap\n"
        "%%\n"
        "[\\x01-\\x05] { }\n"
        "%%\n");

    const DFA d3 = build_dfa_from_c(c_path, OptLevel::O3);
    EXPECT_EQ(d3.symbols.size(), 5u);
    for (int b = 1; b <= 5; ++b) {
        EXPECT_NE(std::find(d3.symbols.begin(), d3.symbols.end(), b), d3.symbols.end())
            << "Missing explicit byte " << b;
    }
    EXPECT_EQ(std::find(d3.symbols.begin(), d3.symbols.end(), 256), d3.symbols.end());
}

// Proposal 2d: Explicit \0 rule uses YY_NUL_EC in Flex rather than yy_ec[0];
// DFATT should preserve byte 0 (NUL) transitions.
TEST(EdgeCasesTest, NulByteRulePreservedViaYyNulEc) {
    TempDir dir("edge-nul");
    const auto c_path = generate_flex_c(
        dir, "nul",
        "%option noyywrap\n"
        "%%\n"
        "\\0 { }\n"
        "a { }\n"
        "%%\n");

    const DFA d3 = build_dfa_from_c(c_path, OptLevel::O3);
    auto it = std::find(d3.symbols.begin(), d3.symbols.end(), 0);
    ASSERT_NE(it, d3.symbols.end()) << "NUL (byte 0) symbol missing from DFA";
    const size_t nul_col = static_cast<size_t>(std::distance(d3.symbols.begin(), it));
    const int dst = d3.transitions[1][nul_col];
    ASSERT_GT(dst, 0);
    EXPECT_EQ(d3.accept[dst], 1);
}

// Proposal 2d: In -O0, querying template state rows (i >= |yy_accept|) must index
// via yy_meta[c] rather than unconverted yy_ec[input].
TEST(EdgeCasesTest, O0TemplateRowsUseMetaEquivalenceClasses) {
    TempDir dir("edge-o0-meta");
    const auto c_path = generate_flex_c(
        dir, "ab_o0",
        "%option noyywrap\n"
        "%%\n"
        "\"ab\" { }\n"
        "%%\n");

    FlexTables tables;
    std::string error;
    ASSERT_TRUE(parse_flex_tables(c_path.string(), tables, error)) << error;
    ASSERT_GT(tables.yy_base.size(), tables.yy_accept.size());

    const DFA d0 = build_dfa_from_c(c_path, OptLevel::O0);
    // In ab.l, template state 8 handles default transitions for start states (1 and 2):
    // on 'b' (yy_ec['b']=3 -> yy_meta[3]=2), template 8 maps to state 4 (ECHO), not jamstate 7.
    auto it_b = std::find(d0.symbols.begin(), d0.symbols.end(), 'b');
    ASSERT_NE(it_b, d0.symbols.end());
    const size_t col_b = static_cast<size_t>(std::distance(d0.symbols.begin(), it_b));
    EXPECT_EQ(d0.transitions[8][col_b], 4);
}

// Proposal 2e: extractor.c must ignore fake yy_* arrays inside C comments or string literals.
TEST(EdgeCasesTest, ExtractorIgnoresCommentedOutFakeArrays) {
    TempDir dir("edge-comment");
    const auto c_path = generate_flex_c(
        dir, "comment_spoof",
        "%option noyywrap\n"
        "%%\n"
        "\"ab\" { }\n"
        "%%\n"
        "/* static const int yy_accept[2] = { 0, 99 }; */\n"
        "const char* fake = \"static const int yy_base[2] = { 0, 99 };\";\n");

    FlexTables tables;
    std::string error;
    ASSERT_TRUE(parse_flex_tables(c_path.string(), tables, error)) << error;
    EXPECT_GT(tables.yy_accept.size(), 2u);
    EXPECT_EQ(tables.yy_base.size(), tables.yy_def.size());
}

// Proposal 2b/2d: All 256 distinct single-byte rules force YY_NUL_EC == 256 (> UINT8_MAX).
// Widening c to int and handling nul_ec preserves all 256 bytes without truncation.
TEST(EdgeCasesTest, All256DistinctByteRulesPreserveEveryByteIncludingNul) {
    TempDir dir("edge-all256");
    std::string spec = "%option noyywrap\n%%\n\\0 { }\n";
    for (int b = 1; b < 256; ++b) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "\\x%02x { }\n", b);
        spec += buf;
    }
    spec += "%%\n";

    const auto c_path = generate_flex_c(dir, "all256", spec);
    const DFA d3 = build_dfa_from_c(c_path, OptLevel::O3);
    ASSERT_EQ(d3.symbols.size(), 256u);
    EXPECT_EQ(d3.other_col, -1);
    for (int b = 0; b < 256; ++b) {
        EXPECT_EQ(d3.symbols[static_cast<size_t>(b)], b);
        const int dst = d3.transitions[1][static_cast<size_t>(b)];
        ASSERT_GT(dst, 0) << "Dead transition for byte " << b;
        EXPECT_EQ(d3.accept[dst], b + 1) << "Wrong rule ID for byte " << b;
    }
}

} // namespace
