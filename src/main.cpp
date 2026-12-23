#include "dot_exporter.hpp"
#include "flex_adapter.hpp"
#include "flex_parser.hpp"
#include "optimizer.hpp"
#include "serializer.hpp"

#include <CLI/CLI11.hpp>

#include <filesystem>
#include <iostream>
#include <string>
#include <utility>

int main(int argc, char* argv[]) {
    CLI::App app{"Extract, optimize, and export DFAs from Flex-generated C scanners.", "dfatt"};
    app.set_version_flag("-V,--version", "0.2.0");

    std::string input_path;
    int opt_level = 0;
    std::string graph_output;
    std::string table_output;

    app.add_option("input", input_path, "Flex-generated C scanner file (.c)")
        ->required()
        ->check(CLI::ExistingFile)
        ->check(CLI::Validator(
            [](const std::string& s) {
                return std::filesystem::path(s).extension() == ".c"
                           ? std::string()
                           : std::string("dfatt strictly accepts Flex-generated .c files (e.g. lex.yy.c)");
            },
            "FLEX_C_FILE"));
    app.add_option("-O", opt_level, "Optimization level: -O0..-O3 or -O 0..3")
        ->check(CLI::Range(0, 3))
        ->default_val(0)
        ->option_text("{0,1,2,3}");
    app.add_option("-g,--graph", graph_output, "Write Graphviz DOT graph to PATH")
        ->option_text("PATH");
    app.add_option("-o,--output", table_output, "Write numeric transition table to PATH")
        ->option_text("PATH");

    CLI11_PARSE(app, argc, argv);

    std::string error;

    FlexTables tables;
    if (!parse_flex_tables(input_path, tables, error)) {
        std::cerr << "error: " << error << '\n';
        return 1;
    }

    const auto opt = static_cast<OptLevel>(opt_level);
    DFA dfa = extract_raw_dfa(tables, opt);
    dfa = optimize_dfa(std::move(dfa), opt);

    print_transition_table(dfa, std::cout);

    if (!table_output.empty() && !write_transition_table(dfa, table_output, error)) {
        std::cerr << "error: " << error << '\n';
        return 1;
    }

    if (!graph_output.empty() && !write_dot_graph(dfa, graph_output, error)) {
        std::cerr << "error: " << error << '\n';
        return 1;
    }

    return 0;
}
