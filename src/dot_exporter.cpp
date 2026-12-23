#include "dot_exporter.hpp"
#include "symbol_table.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

enum class SymbolCategory { Printable, High, Control, SpecialAscii, Other };

SymbolCategory symbol_category(int code) {
    if (code >= 33 && code <= 126) return SymbolCategory::Printable;
    if (code >= 128 && code <= 255) return SymbolCategory::High;
    if (code >= 0 && code <= 31) return SymbolCategory::Control;
    if (code == 32 || code == 127) return SymbolCategory::SpecialAscii;
    return SymbolCategory::Other;
}

std::string escape_char_class(std::string_view text) {
    if (text.size() == 1) {
        switch (text[0]) {
            case '\\': return R"(\\)";
            case '-':  return R"(\-)";
            case ']':  return R"(\])";
            case '[':  return R"(\[)";
            case '^':  return R"(\^)";
            case ',':  return R"(\,)";
            default:   break;
        }
    }
    return std::string(text);
}

std::string format_hex(int code) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "0x%02X", code);
    return std::string(buf);
}

std::string format_edge_label(std::vector<int> codes) {
    if (codes.empty()) return "";
    std::sort(codes.begin(), codes.end());
    codes.erase(std::unique(codes.begin(), codes.end()), codes.end());

    if (codes.size() == 1) {
        return std::string(symbol_name(codes[0]));
    }

    std::vector<std::string> parts;
    const size_t n = codes.size();
    for (size_t i = 0; i < n; ++i) {
        const int start = codes[i];
        const SymbolCategory cat = symbol_category(start);

        if (cat == SymbolCategory::Printable || cat == SymbolCategory::High ||
            cat == SymbolCategory::Control) {
            int end = start;
            while (i + 1 < n && codes[i + 1] == end + 1 && symbol_category(codes[i + 1]) == cat) {
                ++i;
                end = codes[i];
            }

            const int run_len = end - start + 1;
            if (cat == SymbolCategory::Control) {
                if (run_len >= 3) {
                    parts.push_back(format_hex(start) + "-" + format_hex(end));
                } else {
                    for (int c = start; c <= end; ++c) {
                        parts.push_back(escape_char_class(symbol_name(c)));
                    }
                }
            } else if (run_len >= 2) {
                parts.push_back(escape_char_class(symbol_name(start)) + "-" +
                                escape_char_class(symbol_name(end)));
            } else {
                parts.push_back(escape_char_class(symbol_name(start)));
            }
        } else {
            parts.push_back(escape_char_class(symbol_name(start)));
        }
    }

    std::string out = "[";
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += ',';
        out += parts[i];
    }
    out += ']';
    return out;
}

std::string escape_dot_string(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        if (ch == '\\' || ch == '"') {
            out += '\\';
        }
        out += ch;
    }
    return out;
}

} // namespace

bool write_dot_graph(const DFA& dfa, const std::string& output_path, std::string& error) {
    const int n = dfa.num_states();
    if (n <= 1) {
        error = "Cannot export an empty DFA to DOT.";
        return false;
    }

    std::filesystem::path out_fs(output_path);
    if (out_fs.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(out_fs.parent_path(), ec);
        if (ec) {
            error = "Unable to create directory for DOT output: " + ec.message();
            return false;
        }
    }

    std::ofstream fout(output_path);
    if (!fout) {
        error = "Unable to open/create DOT output file: " + output_path;
        return false;
    }

    std::set<int> nodes;
    std::map<std::pair<int, int>, std::vector<int>> edge_symbols;

    for (int src = 1; src < n; ++src) {
        nodes.insert(src);
        for (size_t j = 0; j < dfa.symbols.size(); ++j) {
            const int dst = dfa.transitions[src][j];
            nodes.insert(dst);
            edge_symbols[{src, dst}].push_back(dfa.symbols[j]);
        }
    }

    std::set<int> finals;
    for (int f : dfa.final_states()) {
        finals.insert(f);
        nodes.insert(f);
    }

    fout << "digraph DFA {\n";
    fout << "    rankdir=LR;\n";
    fout << "    node [shape=circle, style=filled, fillcolor=\"#cfe8fc\", fontname=\"Helvetica\"];\n";
    fout << "    edge [fontname=\"Helvetica\"];\n\n";

    fout << "    __start [shape=point, style=invis];\n";
    fout << "    __start -> 1 [label=\"start\"];\n\n";

    for (int s : nodes) {
        const bool is_start = (s == 1);
        const bool is_final = (finals.count(s) > 0);
        if (is_start && is_final) {
            fout << "    " << s << " [shape=doublecircle, fillcolor=\"#b7e4c7\"];\n";
        } else if (is_start) {
            fout << "    " << s << " [fillcolor=\"#b7e4c7\"];\n";
        } else if (is_final) {
            fout << "    " << s << " [shape=doublecircle];\n";
        } else {
            fout << "    " << s << ";\n";
        }
    }

    fout << '\n';
    for (const auto& [edge, codes] : edge_symbols) {
        const std::string label = escape_dot_string(format_edge_label(codes));
        fout << "    " << edge.first << " -> " << edge.second
             << " [label=\"" << label << "\"];\n";
    }

    fout << "}\n";

    if (!fout) {
        error = "Failed while writing DOT output file: " + output_path;
        return false;
    }

    return true;
}
