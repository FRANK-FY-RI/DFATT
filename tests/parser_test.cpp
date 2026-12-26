#include "flex_parser.hpp"
#include "test_helpers.hpp"

#include <gtest/gtest.h>

#include <string>

namespace {

using dfatt_test::TempDir;
using dfatt_test::generate_flex_c;
using dfatt_test::write_text_file;

TEST(FlexParserTest, ParsesValidSingleRuleScanner) {
    TempDir dir("parser-single");
    const auto c_path = generate_flex_c(
        dir, "ab",
        "%option noyywrap\n"
        "%%\n"
        "\"ab\" { }\n"
        "%%\n"
        "int main(void) { return 0; }\n");

    FlexTables tables;
    std::string error;
    ASSERT_TRUE(parse_flex_tables(c_path.string(), tables, error)) << error;
    EXPECT_EQ(tables.yy_ec.size(), 256u);
    EXPECT_FALSE(tables.yy_accept.empty());
    EXPECT_FALSE(tables.yy_meta.empty());
    EXPECT_EQ(tables.yy_base.size(), tables.yy_def.size());
    EXPECT_EQ(tables.yy_nxt.size(), tables.yy_chk.size());
    EXPECT_GE(tables.yy_base.size(), tables.yy_accept.size());
}

TEST(FlexParserTest, ParsesValidMultiRuleScanner) {
    TempDir dir("parser-multi");
    const auto c_path = generate_flex_c(
        dir, "multi",
        "%option noyywrap\n"
        "%%\n"
        "\"if\" { }\n"
        "\"while\" { }\n"
        "[a-zA-Z_][a-zA-Z0-9_]* { }\n"
        "[0-9]+ { }\n"
        "%%\n");

    FlexTables tables;
    std::string error;
    ASSERT_TRUE(parse_flex_tables(c_path.string(), tables, error)) << error;
    EXPECT_EQ(tables.yy_ec.size(), 256u);
    EXPECT_GT(tables.yy_accept.size(), 5u);
    EXPECT_EQ(tables.yy_base.size(), tables.yy_def.size());
    EXPECT_EQ(tables.yy_nxt.size(), tables.yy_chk.size());
}

TEST(FlexParserTest, FailsOnMissingFile) {
    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables("/tmp/dfatt-definitely-missing-file.c", tables, error));
    EXPECT_NE(error.find("Unable to open"), std::string::npos);
}

TEST(FlexParserTest, FailsOnNonFlexCFile) {
    TempDir dir("parser-nonflex");
    const auto c_path = write_text_file(dir.path / "plain.c", "int main(void) { return 0; }\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_accept"), std::string::npos);
}

TEST(FlexParserTest, FailsOnExternalSerializedTables) {
    TempDir dir("parser-ext");
    const auto tables_file = dir.path / "ext.tables";
    const auto c_path = generate_flex_c(
        dir, "ext",
        "%option noyywrap\n"
        "%%\n"
        "[a-z]+ { }\n"
        "%%\n",
        {"--tables-file=" + tables_file.string()});

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("inline Flex DFA tables"), std::string::npos);
}

TEST(FlexParserTest, FailsOnUncompressedFullTables) {
    TempDir dir("parser-full");
    const auto c_path = generate_flex_c(
        dir, "full",
        "%option noyywrap\n"
        "%%\n"
        "ab { }\n"
        "%%\n",
        {"-Cf"});

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_ec"), std::string::npos);
}

TEST(FlexParserTest, FailsOnInvalidEcSize) {
    TempDir dir("parser-bad-ec");
    const auto c_path = write_text_file(
        dir.path / "bad_ec.c",
        "static const int yy_accept[3] = { 0, 0, 1 };\n"
        "static const int yy_ec[4] = { 0, 1, 2, 3 };\n"
        "static const int yy_meta[2] = { 0, 1 };\n"
        "static const int yy_base[3] = { 0, 0, 0 };\n"
        "static const int yy_def[3] = { 0, 0, 0 };\n"
        "static const int yy_nxt[3] = { 0, 0, 0 };\n"
        "static const int yy_chk[3] = { 0, 0, 0 };\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("256"), std::string::npos);
}

TEST(FlexParserTest, FailsOnMismatchedBaseDefSizes) {
    TempDir dir("parser-bad-base");
    std::string ec = "static const int yy_ec[256] = { 0";
    for (int i = 1; i < 256; ++i) ec += ", 1";
    ec += " };\n";

    const auto c_path = write_text_file(
        dir.path / "bad_base.c",
        "static const int yy_accept[3] = { 0, 0, 1 };\n" + ec +
        "static const int yy_meta[2] = { 0, 1 };\n"
        "static const int yy_base[3] = { 0, 0, 0 };\n"
        "static const int yy_def[2] = { 0, 0 };\n"
        "static const int yy_nxt[3] = { 0, 0, 0 };\n"
        "static const int yy_chk[3] = { 0, 0, 0 };\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_base and yy_def"), std::string::npos);
}

TEST(FlexParserTest, FailsOnMismatchedNxtChkSizes) {
    TempDir dir("parser-bad-nxt");
    std::string ec = "static const int yy_ec[256] = { 0";
    for (int i = 1; i < 256; ++i) ec += ", 1";
    ec += " };\n";

    const auto c_path = write_text_file(
        dir.path / "bad_nxt.c",
        "static const int yy_accept[3] = { 0, 0, 1 };\n" + ec +
        "static const int yy_meta[2] = { 0, 1 };\n"
        "static const int yy_base[3] = { 0, 0, 0 };\n"
        "static const int yy_def[3] = { 0, 0, 0 };\n"
        "static const int yy_nxt[4] = { 0, 0, 0, 0 };\n"
        "static const int yy_chk[3] = { 0, 0, 0 };\n");

    FlexTables tables;
    std::string error;
    EXPECT_FALSE(parse_flex_tables(c_path.string(), tables, error));
    EXPECT_NE(error.find("yy_nxt and yy_chk"), std::string::npos);
}

} // namespace
