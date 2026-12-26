#include "dot_exporter.hpp"
#include "serializer.hpp"
#include "symbol_table.hpp"
#include "test_helpers.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using dfatt_test::TempDir;
using dfatt_test::build_dfa_from_c;
using dfatt_test::generate_flex_c;
using dfatt_test::run_process;

TEST(SymbolTableTest, CoversAll257ByteAndFallbackEntries) {
    EXPECT_EQ(symbol_name(0), "NUL");
    EXPECT_EQ(symbol_name(9), "TAB");
    EXPECT_EQ(symbol_name(10), "LF");
    EXPECT_EQ(symbol_name(13), "CR");
    EXPECT_EQ(symbol_name(32), "SP");
    EXPECT_EQ(symbol_name('A'), "A");
    EXPECT_EQ(symbol_name('~'), "~");
    EXPECT_EQ(symbol_name(127), "DEL");
    EXPECT_EQ(symbol_name(0x80), "0x80");
    EXPECT_EQ(symbol_name(0xFF), "0xFF");
    EXPECT_EQ(symbol_name(256), "other");
    EXPECT_EQ(symbol_name(-1), "?");
    EXPECT_EQ(symbol_name(257), "?");
}

TEST(SerializerTest, PrintsHumanReadableTableAndWritesNumericFile) {
    TempDir dir("ser-ab");
    const auto c_path = generate_flex_c(
        dir, "ab",
        "%option noyywrap\n"
        "%%\n"
        "\"ab\" { }\n"
        "%%\n");

    const DFA dfa = build_dfa_from_c(c_path, OptLevel::O3);

    std::ostringstream oss;
    print_transition_table(dfa, oss);
    EXPECT_EQ(oss.str(),
              "State\ta\tb\t\n"
              "1\t2\t0\t\n"
              "2\t0\t3\t\n"
              "3\t0\t0\t\n");

    const auto out_path = dir.path / "nested" / "tt.txt";
    std::string error;
    ASSERT_TRUE(write_transition_table(dfa, out_path.string(), error)) << error;

    std::ifstream in(out_path);
    ASSERT_TRUE(in.is_open());
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);

    ASSERT_EQ(lines.size(), 8u);
    EXPECT_EQ(lines[0], "3");          // num_states (excluding dead 0)
    EXPECT_EQ(lines[1], "2");          // num_symbols
    EXPECT_EQ(lines[2], "97\t98\t");   // 'a', 'b'
    EXPECT_EQ(lines[6], "1");          // start state
    EXPECT_EQ(lines[7], "3 ");         // final states
}

TEST(DotExporterTest, MergesEdgesCompressesRangesAndProducesValidDot) {
    // Construct a DFA with printable range a-c, control range 0x01-0x03,
    // escaped metacharacters ('-', '[', '\\'), and final state 2.
    DFA dfa;
    dfa.symbols = {1, 2, 3, '-', '[', '\\', 'a', 'b', 'c'};
    dfa.transitions = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0}, // 0
        {2, 2, 2, 2, 2, 2, 2, 2, 2}, // 1 -> 2 on all symbols
        {0, 0, 0, 0, 0, 0, 0, 0, 0}, // 2 (final)
    };
    dfa.accept = {0, 0, 1};

    TempDir dir("dot-export");
    const auto dot_path = dir.path / "out" / "graph.dot";
    std::string error;
    ASSERT_TRUE(write_dot_graph(dfa, dot_path.string(), error)) << error;

    std::ifstream in(dot_path);
    std::stringstream buf;
    buf << in.rdbuf();
    const std::string dot = buf.str();

    EXPECT_NE(dot.find("digraph DFA {"), std::string::npos);
    EXPECT_NE(dot.find("rankdir=LR;"), std::string::npos);
    EXPECT_NE(dot.find("__start -> 1 [label=\"start\"];"), std::string::npos);
    EXPECT_NE(dot.find("1 [fillcolor=\"#b7e4c7\"];"), std::string::npos);
    EXPECT_NE(dot.find("2 [shape=doublecircle];"), std::string::npos);
    // Compressed control range 0x01-0x03 and printable range a-c
    EXPECT_NE(dot.find("0x01-0x03"), std::string::npos);
    EXPECT_NE(dot.find("a-c"), std::string::npos);

    // If Graphviz `dot` is installed, verify syntactic validity directly
    if (std::filesystem::exists("/usr/bin/dot")) {
        auto res = run_process({"/usr/bin/dot", "-Tsvg", dot_path.string()});
        EXPECT_EQ(res.exit_code, 0) << "Graphviz dot rejected generated DOT:\n" << res.output;
    }
}

} // namespace
