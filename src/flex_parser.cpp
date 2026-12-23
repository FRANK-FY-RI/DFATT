#include "flex_parser.hpp"

#include <cctype>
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

} // namespace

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

    auto* vec = select_table(*g_target, sv.substr(name_start, name_end - name_start));
    if (!vec) return;

    const size_t lbrace = sv.find('{', lbrack);
    const size_t rbrace = sv.rfind('}');
    if (lbrace == std::string_view::npos || rbrace == std::string_view::npos || rbrace <= lbrace) {
        return;
    }

    vec->clear();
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

    return true;
}
