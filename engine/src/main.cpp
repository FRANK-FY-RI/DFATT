#include "flex_adapter.hpp"
#include "optimizer.hpp"
#include "serializer.hpp"

#include <iostream>
#include <string>
#include <utility>

namespace {

bool parse_opt_level(const std::string& flag, OptLevel& out) {
    if (flag == "-O0") { out = OptLevel::O0; return true; }
    if (flag == "-O1") { out = OptLevel::O1; return true; }
    if (flag == "-O2") { out = OptLevel::O2; return true; }
    if (flag == "-O3") { out = OptLevel::O3; return true; }
    return false;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: transition_table [-O0|-O1|-O2|-O3] <output_file>\n";
        return 1;
    }

    OptLevel opt = OptLevel::O0;
    if (argc == 3 && !parse_opt_level(argv[1], opt)) {
        std::cerr << "Invalid optimization flag: " << argv[1] << '\n';
        return 1;
    }

    const std::string output_path = argv[argc - 1];

    DFA dfa = extract_raw_dfa(opt);
    dfa = optimize_dfa(std::move(dfa), opt);

    if (!write_transition_table(dfa, output_path)) {
        return 1;
    }

    return 0;
}