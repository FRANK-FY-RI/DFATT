#include "serializer.hpp"
#include "symbol_table.hpp"

#include <filesystem>
#include <fstream>

void print_transition_table(const DFA& dfa, std::ostream& out) {
    const int n = dfa.num_states();

    out << "State\t";
    for (int sym : dfa.symbols) {
        out << symbol_name(sym) << '\t';
    }
    out << '\n';

    for (int i = 1; i < n; ++i) {
        out << i << '\t';
        for (size_t j = 0; j < dfa.symbols.size(); ++j) {
            out << dfa.transitions[i][j] << '\t';
        }
        out << '\n';
    }
}

bool write_transition_table(const DFA& dfa, const std::string& output_path, std::string& error) {
    std::filesystem::path out_fs(output_path);
    if (out_fs.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(out_fs.parent_path(), ec);
        if (ec) {
            error = "Unable to create directory for output file: " + ec.message();
            return false;
        }
    }

    std::ofstream fout(output_path);
    if (!fout) {
        error = "Unable to open/create output file: " + output_path;
        return false;
    }

    const int n = dfa.num_states();
    fout << (n - 1) << '\n' << dfa.symbols.size() << '\n';

    for (int sym : dfa.symbols) {
        fout << sym << '\t';
    }
    fout << '\n';

    for (int i = 1; i < n; ++i) {
        fout << i << '\t';
        for (size_t j = 0; j < dfa.symbols.size(); ++j) {
            fout << dfa.transitions[i][j] << '\t';
        }
        fout << '\n';
    }

    fout << 1 << '\n';
    for (int f : dfa.final_states()) {
        fout << f << ' ';
    }
    fout << '\n';

    if (!fout) {
        error = "Failed while writing output file: " + output_path;
        return false;
    }

    return true;
}
