#pragma once

#include <string>
#include <vector>

struct FlexTables {
    std::vector<int> yy_accept;
    std::vector<int> yy_ec;
    std::vector<int> yy_meta;
    std::vector<int> yy_base;
    std::vector<int> yy_def;
    std::vector<int> yy_nxt;
    std::vector<int> yy_chk;
};

// Parses the 7 inline Flex DFA arrays from a Flex-generated C file.
// Returns false and populates `error` if the file cannot be read or is missing tables.
bool parse_flex_tables(const std::string& path, FlexTables& out, std::string& error);
