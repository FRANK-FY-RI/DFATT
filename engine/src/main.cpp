#include "dot_exporter.hpp"
#include "flex_adapter.hpp"
#include "flex_parser.hpp"
#include "optimizer.hpp"
#include "serializer.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

namespace {

struct CliOptions {
    std::string input_path;
    OptLevel opt_level = OptLevel::O0;
    std::string table_output;
    std::string graph_output;
    bool show_help = false;
};

void print_usage(std::ostream& out) {
    out << "Usage: dfatt <lex.yy.c> [-O {0,1,2,3}] [-g <graph.dot>] [-o <table.txt>] [-h]\n"
        << "\n"
        << "Extract, optimize, and export DFAs from Flex-generated C scanners.\n"
        << "\n"
        << "Positional arguments:\n"
        << "  <lex.yy.c>            Flex-generated C scanner file (.c)\n"
        << "\n"
        << "Options:\n"
        << "  -O {0,1,2,3}          Optimization level: -O0..-O3 or -O 0..3 (default: -O0)\n"
        << "  -g, --graph PATH      Write Graphviz DOT graph to PATH\n"
        << "  -o, --output PATH     Write numeric transition table to PATH\n"
        << "  -h, --help            Show this help message and exit\n";
}

bool parse_opt_digit(const std::string& val, OptLevel& out) {
    if (val == "0") { out = OptLevel::O0; return true; }
    if (val == "1") { out = OptLevel::O1; return true; }
    if (val == "2") { out = OptLevel::O2; return true; }
    if (val == "3") { out = OptLevel::O3; return true; }
    return false;
}

bool parse_args(int argc, char* argv[], CliOptions& opts, std::string& error) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            opts.show_help = true;
            return true;
        }

        if (arg == "-O") {
            if (i + 1 >= argc) {
                error = "Missing value after -O (expected 0, 1, 2, or 3).";
                return false;
            }
            if (!parse_opt_digit(argv[++i], opts.opt_level)) {
                error = std::string("Invalid optimization level: ") + argv[i] +
                        " (expected 0, 1, 2, or 3).";
                return false;
            }
            continue;
        }

        if (arg.size() >= 3 && arg[0] == '-' && arg[1] == 'O') {
            if (!parse_opt_digit(arg.substr(2), opts.opt_level)) {
                error = "Invalid optimization flag: " + arg + " (expected -O0, -O1, -O2, or -O3).";
                return false;
            }
            continue;
        }

        if (arg == "-g" || arg == "--graph") {
            if (i + 1 >= argc) {
                error = "Missing output path after " + arg + ".";
                return false;
            }
            opts.graph_output = argv[++i];
            continue;
        }

        if (arg == "-o" || arg == "--output") {
            if (i + 1 >= argc) {
                error = "Missing output path after " + arg + ".";
                return false;
            }
            opts.table_output = argv[++i];
            continue;
        }

        if (!arg.empty() && arg[0] == '-') {
            error = "Unknown option: " + arg;
            return false;
        }

        if (!opts.input_path.empty()) {
            error = "Unexpected extra positional argument: " + arg;
            return false;
        }
        opts.input_path = std::move(arg);
    }

    if (opts.input_path.empty()) {
        error = "Missing required input file (<lex.yy.c>).";
        return false;
    }

    std::filesystem::path p(opts.input_path);
    if (p.extension() != ".c") {
        error = "Unsupported input format '" + p.filename().string() +
                "': dfatt strictly accepts Flex-generated .c files (e.g. lex.yy.c).";
        return false;
    }

    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    CliOptions opts;
    std::string error;

    if (!parse_args(argc, argv, opts, error)) {
        std::cerr << "error: " << error << '\n';
        print_usage(std::cerr);
        return 1;
    }

    if (opts.show_help) {
        print_usage(std::cout);
        return 0;
    }

    FlexTables tables;
    if (!parse_flex_tables(opts.input_path, tables, error)) {
        std::cerr << "error: " << error << '\n';
        return 1;
    }

    DFA dfa = extract_raw_dfa(tables, opts.opt_level);
    dfa = optimize_dfa(std::move(dfa), opts.opt_level);

    print_transition_table(dfa, std::cout);

    if (!opts.table_output.empty()) {
        if (!write_transition_table(dfa, opts.table_output, error)) {
            std::cerr << "error: " << error << '\n';
            return 1;
        }
    }

    if (!opts.graph_output.empty()) {
        if (!write_dot_graph(dfa, opts.graph_output, error)) {
            std::cerr << "error: " << error << '\n';
            return 1;
        }
    }

    return 0;
}
