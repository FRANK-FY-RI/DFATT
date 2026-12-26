#include "optimizer.hpp"
#include "test_helpers.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

using dfatt_test::TempDir;
using dfatt_test::build_dfa_from_c;
using dfatt_test::check_dfa_equivalence;
using dfatt_test::generate_flex_c;
using dfatt_test::is_minimal_dfa;

TEST(OptimizerUnitTest, PruneUnreachableRemovesDisconnectedStates) {
    // Symbols: 'a' (97), 'b' (98)
    // States: 0 (dead), 1 (start -> 3 on 'a'), 2 (unreachable -> 4 on 'b'),
    //         3 (accept rule 1), 4 (unreachable accept rule 2)
    DFA dfa;
    dfa.symbols = {'a', 'b'};
    dfa.transitions = {
        {0, 0}, // 0: dead
        {3, 0}, // 1: start
        {0, 4}, // 2: unreachable
        {0, 0}, // 3: accepting (rule 1)
        {0, 0}, // 4: unreachable accepting (rule 2)
    };
    dfa.accept = {0, 0, 0, 1, 2};

    DFA pruned = prune_unreachable(dfa);
    ASSERT_EQ(pruned.num_states(), 3); // 0 (dead), 1 (start), 2 (was 3)
    EXPECT_EQ(pruned.transitions[1][0], 2);
    EXPECT_EQ(pruned.transitions[1][1], 0);
    EXPECT_EQ(pruned.accept[1], 0);
    EXPECT_EQ(pruned.accept[2], 1);

    auto eq = check_dfa_equivalence(dfa, pruned, 0);
    EXPECT_TRUE(eq.equivalent);
}

TEST(OptimizerUnitTest, MinimizeMergesEquivalentStatesAndCollapsesSinkCycles) {
    // Symbols: 'a', 'b'
    // 1 (start) --a--> 2, --b--> 5 (dead sink cycle)
    // 2 --b--> 4 (accept 1), --a--> 3 (equivalent to 2!)
    // 3 --b--> 4 (accept 1), --a--> 2
    // 4 (accept 1) --a,b--> 5
    // 5 (non-accept sink) --a,b--> 5 (equivalent to dead 0!)
    DFA dfa;
    dfa.symbols = {'a', 'b'};
    dfa.transitions = {
        {0, 0}, // 0
        {2, 5}, // 1
        {3, 4}, // 2
        {2, 4}, // 3
        {5, 5}, // 4
        {5, 5}, // 5
    };
    dfa.accept = {0, 0, 0, 0, 1, 0};

    DFA min_dfa = minimize_dfa(dfa);
    // States 2 & 3 merge; state 5 merges with dead 0 -> {0, start(1), merged(2,3), accept(4)} = 4
    EXPECT_EQ(min_dfa.num_states(), 4);
    EXPECT_TRUE(check_dfa_equivalence(dfa, min_dfa, 0).equivalent);
    EXPECT_TRUE(is_minimal_dfa(min_dfa, 0));
}

TEST(OptimizerUnitTest, MinimizePreservesDistinctAcceptingRuleIds) {
    // State 2 accepts rule 1; State 3 accepts rule 2; both have identical transitions (0, 0).
    // Moore refinement MUST NOT merge state 2 and state 3.
    DFA dfa;
    dfa.symbols = {'a', 'b'};
    dfa.transitions = {
        {0, 0}, // 0
        {2, 3}, // 1
        {0, 0}, // 2 (rule 1)
        {0, 0}, // 3 (rule 2)
    };
    dfa.accept = {0, 0, 1, 2};

    DFA min_dfa = minimize_dfa(dfa);
    EXPECT_EQ(min_dfa.num_states(), 4);
    EXPECT_TRUE(check_dfa_equivalence(dfa, min_dfa, 0).equivalent);
    EXPECT_TRUE(is_minimal_dfa(min_dfa, 0));
}

TEST(OptimizerUnitTest, FinalizeOtherColumnKeepsUsedAndDropsUnused) {
    DFA used;
    used.symbols = {'a', 1};
    used.other_col = 1;
    used.transitions = {{0, 0}, {1, 1}};
    used.accept = {0, 1};
    finalize_other_column(used);
    ASSERT_EQ(used.symbols.size(), 2u);
    EXPECT_EQ(used.symbols[1], 256);

    DFA unused;
    unused.symbols = {'a', 1};
    unused.other_col = 1;
    unused.transitions = {{0, 0}, {1, 0}};
    unused.accept = {0, 1};
    finalize_other_column(unused);
    ASSERT_EQ(unused.symbols.size(), 1u);
    EXPECT_EQ(unused.symbols[0], 'a');
    EXPECT_EQ(unused.other_col, -1);
    EXPECT_EQ(unused.transitions[1].size(), 1u);
}

struct FlexSpecCase {
    std::string name;
    std::string rules;
};

class CrossLevelEquivalenceTest : public ::testing::TestWithParam<FlexSpecCase> {};

TEST_P(CrossLevelEquivalenceTest, O1O2O3AreBisimilarAndO3IsMinimal) {
    const auto& tc = GetParam();
    TempDir dir("eq-" + tc.name);
    const std::string spec = "%option noyywrap\n%%\n" + tc.rules + "\n%%\n";
    const auto c_path = generate_flex_c(dir, tc.name, spec);

    const DFA d0 = build_dfa_from_c(c_path, OptLevel::O0);
    const DFA d1 = build_dfa_from_c(c_path, OptLevel::O1);
    const DFA d2 = build_dfa_from_c(c_path, OptLevel::O2);
    const DFA d3 = build_dfa_from_c(c_path, OptLevel::O3);

    // State-count monotonicity across optimization levels
    EXPECT_LE(d1.num_states(), d0.num_states());
    EXPECT_LE(d2.num_states(), d1.num_states());
    EXPECT_LE(d3.num_states(), d2.num_states());

    // Exact rule-ID bisimulation equivalence over all 256 byte values (0..255)
    const auto eq_12 = check_dfa_equivalence(d1, d2, 0);
    EXPECT_TRUE(eq_12.equivalent)
        << tc.name << ": O1 vs O2 diverged (accept " << eq_12.accept_a << " vs " << eq_12.accept_b
        << ")";

    const auto eq_13 = check_dfa_equivalence(d1, d3, 0);
    EXPECT_TRUE(eq_13.equivalent)
        << tc.name << ": O1 vs O3 diverged (accept " << eq_13.accept_a << " vs " << eq_13.accept_b
        << ")";

    const auto eq_23 = check_dfa_equivalence(d2, d3, 0);
    EXPECT_TRUE(eq_23.equivalent)
        << tc.name << ": O2 vs O3 diverged (accept " << eq_23.accept_a << " vs " << eq_23.accept_b
        << ")";

    // O3 must be canonical minimal (every pair of states is distinguishable)
    EXPECT_TRUE(is_minimal_dfa(d3, 0)) << tc.name << ": O3 DFA is not minimal";
}

INSTANTIATE_TEST_SUITE_P(
    StandardFlexGrammars,
    CrossLevelEquivalenceTest,
    ::testing::Values(
        FlexSpecCase{"ab", "\"ab\" { }"},
        FlexSpecCase{"a_star_b", "a*b { }"},
        FlexSpecCase{"a_plus_b", "a+b { }"},
        FlexSpecCase{"negated_class", "[^abc] { }"},
        FlexSpecCase{"atoz", "abcdefghijklmnopqrstuvwxyz { }"},
        FlexSpecCase{"complex_lex", "(aab|cab|bab)+ { }"},
        FlexSpecCase{"dot_star", ".* { }"},
        FlexSpecCase{"double_overlap", "ab { }\ncd { }\n(a*b|c*d) { }"},
        FlexSpecCase{"tab_and_dot", "\\t { }\n. { }"},
        FlexSpecCase{"alnum_plus", "[a-zA-Z0-9]+ { }"},
        FlexSpecCase{"bounded_rep", "a{2,4}b { }"},
        FlexSpecCase{"simple_regex", "(a|b)*a { }"},
        FlexSpecCase{"two_rules", "\"cd\" { }\na+b { }"},
        FlexSpecCase{"ztoa", "zyxwvutsrqponmlkjihgfedcbaABC { }"},
        FlexSpecCase{"keywords_and_ident", "\"if\" { }\n\"else\" { }\n\"while\" { }\n[a-z]+ { }"},
        FlexSpecCase{"shadowed_rule", "[a-z]+ { }\n\"if\" { }"},
        FlexSpecCase{"high_bytes", "[\\x80-\\xff]+ { }"}
    ),
    [](const ::testing::TestParamInfo<FlexSpecCase>& info) { return info.param.name; });

} // namespace
