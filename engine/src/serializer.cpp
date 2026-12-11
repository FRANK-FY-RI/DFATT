#include "serializer.hpp"
#include "symbol_table.hpp"

#include <fstream>
#include <iostream>

bool write_transition_table(const DFA& dfa, const std::string& output_path) {
    std::ofstream fout(output_path);
    if (!fout) {
        std::cerr << "Unable to open/create output file: " << output_path << '\n';
        return false;
    }

    const int n = dfa.num_states();
    fout << (n - 1) << '\n' << dfa.symbols.size() << '\n';

    std::cout << "State\t";
    for (int sym : dfa.symbols) {
        fout << sym << '\t';
        std::cout << symbol_name(sym) << '\t';
    }
    fout << '\n';
    std::cout << '\n';

    for (int i = 1; i < n; ++i) {
        fout << i << '\t';
        std::cout << i << '\t';
        for (size_t j = 0; j < dfa.symbols.size(); ++j) {
            fout << dfa.transitions[i][j] << '\t';
            std::cout << dfa.transitions[i][j] << '\t';
        }
        fout << '\n';
        std::cout << '\n';
    }

    fout << 1 << '\n';
    for (int f : dfa.final_states()) {
        fout << f << ' ';
    }
    fout << '\n';

    return true;
}