
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <cstdint>
#include <array>

#include "dfatt/optimizations.hpp"

bool load_symbol_names(const std::string& symbol_mapping_path,
                       std::array<std::string, 257>& names) {
    std::ifstream file(symbol_mapping_path);
    if (!file) {
        std::cerr << "Unable to open symbol mapping file: " << symbol_mapping_path << '\n';
        return false;
    }
    int code;
    std::string name;
    while (file >> code >> name) {
        if (code >= 0 && code <= 256) names[code] = name;
    }

    names[256] = "other";

    return true;
}

int main(int argc, char* argv[]) {
    int optimization = 0;

    if (argc < 3 || argc > 4) {
        std::cerr << "Usage: transition_table "
                     "<symbol_mapping_file> [-O0|-O1|-O2|-O3] <output_file>\n";
        return 1;
    }

    std::array<std::string, 257> symbol_names;
    if (!load_symbol_names(argv[1], symbol_names)) return 1;

    if (argc == 4) {
        std::string flag = argv[2];

        if (flag == "-O0") optimization = 0;
        else if (flag == "-O1") optimization = 1;
        else if (flag == "-O2") optimization = 2;
        else if (flag == "-O3") optimization = 3;
        else {
            std::cerr << "Invalid optimization flag\n";
            return 1;
        }
    }

    std::string output_path = argv[argc - 1];

    std::vector<int> symbols;
    int other_char = -1;
    for(int i = 0; i<256; i++) {
        if(yy_ec[i] > 1) symbols.emplace_back(i);
        else if(yy_ec[i] == 1 && other_char == -1) other_char = i;
    }

    int other_col = -1;
    if(other_char != -1) {
        other_col = static_cast<int>(symbols.size());
        symbols.emplace_back(other_char);
    }

    int no_of_states = get_no_of_states(optimization);

    auto result = getDFA(no_of_states,symbols,optimization);

    std::vector<std::vector<int>> dfa = result.first;
    std::vector<int> finals = result.second;

    if(other_char != -1) {
        bool other_used = false;
        for(int i = 0; i<no_of_states; i++) {
            if(dfa[i][other_col] != 0) {
                other_used = true;
                break;
            }
        }
        if(other_used) symbols.back() = 256;
        else {
            symbols.erase(symbols.begin() + other_col);
            for(int i = 0; i<no_of_states; i++) {
                dfa[i].erase(dfa[i].begin() + other_col);
            }
        }
    }

    std::ofstream fout(output_path);
    if(!fout) {
        std::cout<<"Unable to open/create file tt.txt\n";
        return 1;
    }
    std::cout<<"State\t";
    fout<<no_of_states-1<<'\n'<<symbols.size()<<'\n';
    for(const int a:symbols) {
        fout<<a<<'\t';
        std::cout<<symbol_names[a]<<'\t';
    }
    fout<<'\n';
    std::cout<<'\n';

    for(int i = 1; i<no_of_states; i++) {
        fout<<i<<'\t';
        std::cout<<i<<'\t';
        for(size_t j = 0; j<symbols.size(); j++) {
            fout<<dfa[i][j]<<'\t';
            std::cout<<dfa[i][j]<<'\t';
        }
        fout<<'\n';
        std::cout<<'\n';
    }

    fout<<1<<"\n";
    for(auto&i:finals)
    {
        fout<<i<<" ";
    }
    fout<<"\n";

    return 0;
}
