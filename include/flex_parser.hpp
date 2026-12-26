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
    int nul_ec = -1;          // Equivalence class for byte 0x00 (from YY_NUL_EC / yy_try_NUL_trans)
    bool has_acclist = false; // True if scanner emitted yy_acclist (REJECT / variable trailing ctx)
};

// Parses and validates the 7 inline Flex DFA arrays from a Flex-generated C file.
// Returns false and populates `error` if the file cannot be read, uses unsupported
// table formats (e.g., yy_acclist), or fails bounds/acyclicity validation.
bool parse_flex_tables(const std::string& path, FlexTables& out, std::string& error);
