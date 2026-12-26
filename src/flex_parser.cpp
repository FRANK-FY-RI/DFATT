#include "flex_parser.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

extern "C" {
void yyrestart(FILE* input_file);
int yylex(void);
int yylex_destroy(void);
}

namespace {

FlexTables* g_target = nullptr;

std::vector<int>* select_table(FlexTables& t, std::string_view name) {
    if (name == "yy_accept") return &t.yy_accept;
    if (name == "yy_ec")     return &t.yy_ec;
    if (name == "yy_meta")   return &t.yy_meta;
    if (name == "yy_base")   return &t.yy_base;
    if (name == "yy_def")    return &t.yy_def;
    if (name == "yy_nxt")    return &t.yy_nxt;
    if (name == "yy_chk")    return &t.yy_chk;
    return nullptr;
}

bool validate_tables(FlexTables& out, std::string& error) {
    if (out.has_acclist) {
        error = "Unsupported Flex table format: scanner uses yy_acclist (REJECT or "
                "variable-length trailing context), where yy_accept stores list offsets "
                "rather than rule IDs.";
        return false;
    }

    std::vector<std::string> missing;
    if (out.yy_accept.empty()) missing.push_back("yy_accept");
    if (out.yy_ec.empty())     missing.push_back("yy_ec");
    if (out.yy_meta.empty())   missing.push_back("yy_meta");
    if (out.yy_base.empty())   missing.push_back("yy_base");
    if (out.yy_def.empty())    missing.push_back("yy_def");
    if (out.yy_nxt.empty())    missing.push_back("yy_nxt");
    if (out.yy_chk.empty())    missing.push_back("yy_chk");

    if (!missing.empty()) {
        error = "Input file does not contain required inline Flex DFA tables (missing: ";
        for (size_t i = 0; i < missing.size(); ++i) {
            if (i > 0) error += ", ";
            error += missing[i];
        }
        error += "). Ensure the file is a standard Flex-generated lex.yy.c with inline tables.";
        return false;
    }

    if (out.yy_ec.size() != 256) {
        error = "Invalid Flex table: expected yy_ec to have 256 entries, found " +
                std::to_string(out.yy_ec.size());
        return false;
    }
    if (out.yy_base.size() != out.yy_def.size()) {
        error = "Invalid Flex tables: yy_base and yy_def sizes do not match.";
        return false;
    }
    if (out.yy_nxt.size() != out.yy_chk.size()) {
        error = "Invalid Flex tables: yy_nxt and yy_chk sizes do not match.";
        return false;
    }
    if (out.yy_accept.size() > out.yy_base.size()) {
        error = "Invalid Flex tables: yy_accept size exceeds yy_base size.";
        return false;
    }

    const int accept_n = static_cast<int>(out.yy_accept.size());
    const int base_n = static_cast<int>(out.yy_base.size());
    const int chk_n = static_cast<int>(out.yy_chk.size());
    const int meta_n = static_cast<int>(out.yy_meta.size());

    if (out.nul_ec < 0) {
        out.nul_ec = (meta_n > 1) ? 1 : 0;
    }

    int max_ec = out.nul_ec;
    if (out.nul_ec < 0 || out.nul_ec >= meta_n) {
        error = "Invalid Flex tables: NUL equivalence class out of yy_meta bounds.";
        return false;
    }
    for (int ec : out.yy_ec) {
        if (ec < 0 || ec >= meta_n) {
            error = "Invalid Flex tables: yy_ec entry out of yy_meta bounds.";
            return false;
        }
        if (ec > max_ec) max_ec = ec;
    }

    int max_meta = 0;
    for (int m : out.yy_meta) {
        if (m < 0 || m >= meta_n) {
            error = "Invalid Flex tables: yy_meta entry out of bounds.";
            return false;
        }
        if (m > max_meta) max_meta = m;
    }

    // Validate yy_def indices and verify acyclicity (every fallback chain reaches 0).
    for (int s = 0; s < base_n; ++s) {
        if (out.yy_def[s] < 0 || out.yy_def[s] >= base_n) {
            error = "Invalid Flex tables: yy_def entry out of yy_base bounds.";
            return false;
        }
    }
    std::vector<uint8_t> color(static_cast<size_t>(base_n), 0); // 0=unvisited, 1=visiting, 2=safe
    color[0] = 2;
    std::vector<int> path;
    for (int s = 1; s < base_n; ++s) {
        if (color[s] == 2) continue;
        path.clear();
        int cur = s;
        while (color[cur] == 0) {
            color[cur] = 1;
            path.push_back(cur);
            cur = out.yy_def[cur];
        }
        if (color[cur] == 1) {
            error = "Invalid Flex tables: cyclic yy_def fallback chain detected.";
            return false;
        }
        for (int node : path) {
            color[node] = 2;
        }
    }

    // Validate yy_base offset bounds against yy_chk/yy_nxt for all states and templates.
    for (int s = 1; s < accept_n; ++s) {
        if (out.yy_base[s] < 0 || out.yy_base[s] + max_ec >= chk_n) {
            error = "Invalid Flex tables: yy_base[" + std::to_string(s) +
                    "] offset exceeds yy_chk bounds.";
            return false;
        }
    }
    for (int s = accept_n; s < base_n; ++s) {
        if (out.yy_base[s] < 0 || out.yy_base[s] + max_meta >= chk_n) {
            error = "Invalid Flex tables: template yy_base[" + std::to_string(s) +
                    "] offset exceeds yy_chk bounds.";
            return false;
        }
    }

    return true;
}

} // namespace

extern "C" void dfatt_on_nul_ec(int ec) {
    if (!g_target) return;
    if (g_target->nul_ec < 0) {
        g_target->nul_ec = ec;
    }
}

extern "C" void dfatt_on_array(const char* text, size_t len) {
    if (!g_target || !text || len == 0) return;
    std::string_view sv(text, len);

    const size_t lbrack = sv.find('[');
    if (lbrack == std::string_view::npos) return;

    size_t name_end = lbrack;
    while (name_end > 0 && std::isspace(static_cast<unsigned char>(sv[name_end - 1]))) {
        --name_end;
    }
    size_t name_start = name_end;
    while (name_start > 0 &&
           (std::isalnum(static_cast<unsigned char>(sv[name_start - 1])) ||
            sv[name_start - 1] == '_')) {
        --name_start;
    }

    const std::string_view arr_name = sv.substr(name_start, name_end - name_start);
    if (arr_name == "yy_acclist") {
        g_target->has_acclist = true;
        return;
    }

    auto* vec = select_table(*g_target, arr_name);
    if (!vec || !vec->empty()) return;

    const size_t lbrace = sv.find('{', lbrack);
    const size_t rbrace = sv.rfind('}');
    if (lbrace == std::string_view::npos || rbrace == std::string_view::npos || rbrace <= lbrace) {
        return;
    }

    const char* p = text + lbrace + 1;
    const char* end = text + rbrace;
    while (p < end) {
        while (p < end && !std::isdigit(static_cast<unsigned char>(*p))) {
            ++p;
        }
        if (p >= end) break;
        char* next = nullptr;
        long val = std::strtol(p, &next, 10);
        if (next == p) break;
        vec->push_back(static_cast<int>(val));
        p = next;
    }
}

bool parse_flex_tables(const std::string& path, FlexTables& out, std::string& error) {
    FILE* fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        error = "Unable to open input file: " + path;
        return false;
    }

    out = FlexTables{};
    g_target = &out;
    yyrestart(fp);
    yylex();
    yylex_destroy();
    g_target = nullptr;
    std::fclose(fp);

    return validate_tables(out, error);
}
