#include "dfa.hpp"
#include "flex_adapter.hpp"
#include "flex_parser.hpp"
#include "optimizer.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

struct CorpusEntry {
    std::string name;
    std::string c_path;
    FlexTables tables;
    DFA raw_o0;
    DFA raw_o1;
    DFA opt_o1;
    DFA opt_o2;
    DFA opt_o3;

    // Compact Flex-typed arrays (int16_t / uint8_t) matching Flex's actual memory layout
    std::vector<uint8_t> ec8;
    std::vector<int16_t> meta16;
    std::vector<int16_t> base16;
    std::vector<int16_t> def16;
    std::vector<int16_t> nxt16;
    std::vector<int16_t> chk16;
    int bound = 0;
    int jamstate = 0;

    // Dense 16-bit 2D transition matrix of the minimized O3 DFA: dense[state * 256 + byte]
    std::vector<int16_t> dense_o3;

    // Deterministic 64 KiB byte workload for transition-lookup benchmarks
    std::vector<uint8_t> workload;

    // Static footprint metrics (bytes)
    size_t flex_bytes = 0;
    size_t dense256_o1_bytes = 0;
    size_t dense256_o3_bytes = 0;
    size_t dfatt_o3_bytes = 0;
};

size_t compute_flex_table_bytes(const FlexTables& t) {
    // Flex emits flex_int16_t (2B) for yy_accept/yy_base/yy_def/yy_nxt/yy_chk
    // (or flex_int32_t if >32767) and YY_CHAR (1B) for yy_ec/yy_meta.
    const bool wide = (t.yy_nxt.size() > 32767 || t.yy_base.size() > 32767);
    const size_t int_w = wide ? 4u : 2u;
    return int_w * (t.yy_accept.size() + t.yy_base.size() + t.yy_def.size() +
                    t.yy_nxt.size() + t.yy_chk.size()) +
           1u * (t.yy_ec.size() + t.yy_meta.size());
}

std::vector<int16_t> build_dense_256(const DFA& dfa) {
    const int n = std::max(1, dfa.num_states());
    std::vector<int16_t> dense(static_cast<size_t>(n) * 256u, 0);

    int other_idx = -1;
    std::array<int, 256> byte_to_col;
    byte_to_col.fill(-1);
    for (size_t j = 0; j < dfa.symbols.size(); ++j) {
        const int sym = dfa.symbols[j];
        if (sym >= 0 && sym < 256) {
            byte_to_col[sym] = static_cast<int>(j);
        } else if (sym == 256) {
            other_idx = static_cast<int>(j);
        }
    }

    for (int s = 1; s < dfa.num_states(); ++s) {
        for (int b = 0; b < 256; ++b) {
            int col = byte_to_col[b];
            if (col < 0) col = other_idx;
            if (col >= 0) {
                dense[static_cast<size_t>(s) * 256u + static_cast<size_t>(b)] =
                    static_cast<int16_t>(dfa.transitions[s][col]);
            }
        }
    }
    return dense;
}

std::vector<uint8_t> build_workload(const DFA& dfa_o3, size_t size = 65536) {
    // Mix 80% bytes drawn from active symbols (if any) + 20% arbitrary non-NUL bytes
    // so the scanner exercises both deep state chains and fallback/jam resets.
    std::vector<uint8_t> active;
    for (int sym : dfa_o3.symbols) {
        if (sym >= 1 && sym < 256) {
            active.push_back(static_cast<uint8_t>(sym));
        }
    }
    if (active.empty()) {
        for (int b = 32; b < 127; ++b) active.push_back(static_cast<uint8_t>(b));
    }

    std::mt19937 rng(20261226u);
    std::uniform_int_distribution<size_t> act_dist(0, active.size() - 1);
    std::uniform_int_distribution<int> bg_dist(1, 255);
    std::uniform_int_distribution<int> coin(0, 99);

    std::vector<uint8_t> buf(size);
    for (size_t i = 0; i < size; ++i) {
        buf[i] = (coin(rng) < 80) ? active[act_dist(rng)] : static_cast<uint8_t>(bg_dist(rng));
    }
    return buf;
}

std::vector<std::shared_ptr<CorpusEntry>> load_corpus(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".c") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    std::vector<std::shared_ptr<CorpusEntry>> corpus;
    for (const auto& p : files) {
        auto item = std::make_shared<CorpusEntry>();
        std::string stem = p.filename().string();
        if (stem.size() > 5 && stem.substr(stem.size() - 5) == ".yy.c") {
            stem.resize(stem.size() - 5);
        }
        item->name = stem;
        item->c_path = p.string();

        std::string error;
        if (!parse_flex_tables(item->c_path, item->tables, error)) {
            std::cerr << "Skipping " << item->name << ": " << error << '\n';
            continue;
        }

        item->raw_o0 = extract_raw_dfa(item->tables, OptLevel::O0);
        item->raw_o1 = extract_raw_dfa(item->tables, OptLevel::O1);
        item->opt_o1 = optimize_dfa(item->raw_o1, OptLevel::O1);
        item->opt_o2 = optimize_dfa(item->raw_o1, OptLevel::O2);
        item->opt_o3 = optimize_dfa(item->raw_o1, OptLevel::O3);

        item->bound = static_cast<int>(item->tables.yy_accept.size());
        item->jamstate = item->bound - 1;

        item->ec8.resize(item->tables.yy_ec.size());
        for (size_t i = 0; i < item->tables.yy_ec.size(); ++i) {
            item->ec8[i] = static_cast<uint8_t>(item->tables.yy_ec[i]);
        }
        auto to_i16 = [](const std::vector<int>& src) {
            std::vector<int16_t> dst(src.size());
            for (size_t i = 0; i < src.size(); ++i) dst[i] = static_cast<int16_t>(src[i]);
            return dst;
        };
        item->meta16 = to_i16(item->tables.yy_meta);
        item->base16 = to_i16(item->tables.yy_base);
        item->def16 = to_i16(item->tables.yy_def);
        item->nxt16 = to_i16(item->tables.yy_nxt);
        item->chk16 = to_i16(item->tables.yy_chk);

        item->dense_o3 = build_dense_256(item->opt_o3);
        item->workload = build_workload(item->opt_o3);

        item->flex_bytes = compute_flex_table_bytes(item->tables);
        item->dense256_o1_bytes = 2u * 256u * static_cast<size_t>(item->opt_o1.num_states() - 1);
        item->dense256_o3_bytes = 2u * 256u * static_cast<size_t>(item->opt_o3.num_states() - 1);
        item->dfatt_o3_bytes = 2u * item->opt_o3.symbols.size() *
                               static_cast<size_t>(item->opt_o3.num_states() - 1);

        corpus.push_back(std::move(item));
    }
    return corpus;
}

void print_summary_csv(const std::vector<std::shared_ptr<CorpusEntry>>& corpus) {
    std::cout << "scanner,states_O0,states_O1,states_O2,states_O3,numtemps,numecs,nummecs,"
                 "yy_nxt_len,cols_O1,cols_O3,flex_bytes,dense256_O1_bytes,dense256_O3_bytes,"
                 "dfatt_O3_bytes,flex_compression_ratio,O0_to_O3_reduction_pct\n";
    for (const auto& c : corpus) {
        const int s0 = c->raw_o0.num_states() - 1;
        const int s1 = c->opt_o1.num_states() - 1;
        const int s2 = c->opt_o2.num_states() - 1;
        const int s3 = c->opt_o3.num_states() - 1;
        const int numtemps = static_cast<int>(c->tables.yy_base.size() - c->tables.yy_accept.size());
        const int numecs = static_cast<int>(c->tables.yy_meta.size()) - 1;
        const int nummecs = c->tables.yy_meta.empty()
                                ? 0
                                : *std::max_element(c->tables.yy_meta.begin(), c->tables.yy_meta.end());
        const double comp = c->flex_bytes > 0
                                ? static_cast<double>(c->dense256_o1_bytes) / static_cast<double>(c->flex_bytes)
                                : 0.0;
        const double red = s0 > 0 ? 100.0 * static_cast<double>(s0 - s3) / static_cast<double>(s0) : 0.0;

        std::cout << c->name << ',' << s0 << ',' << s1 << ',' << s2 << ',' << s3 << ','
                  << numtemps << ',' << numecs << ',' << nummecs << ','
                  << c->tables.yy_nxt.size() << ','
                  << c->opt_o1.symbols.size() << ',' << c->opt_o3.symbols.size() << ','
                  << c->flex_bytes << ',' << c->dense256_o1_bytes << ',' << c->dense256_o3_bytes << ','
                  << c->dfatt_o3_bytes << ','
                  << std::fixed << std::setprecision(2) << comp << ',' << red << '\n';
    }
}

void register_benchmarks(const std::vector<std::shared_ptr<CorpusEntry>>& corpus) {
    for (const auto& item : corpus) {
        benchmark::RegisterBenchmark(
            ("Parse/" + item->name).c_str(),
            [item](benchmark::State& st) {
                FlexTables tables;
                std::string error;
                for (auto _ : st) {
                    bool ok = parse_flex_tables(item->c_path, tables, error);
                    benchmark::DoNotOptimize(ok);
                    benchmark::DoNotOptimize(tables.yy_nxt.data());
                }
                st.counters["flex_bytes"] = static_cast<double>(item->flex_bytes);
            })
            ->Unit(benchmark::kMicrosecond);

        benchmark::RegisterBenchmark(
            ("Extract_O1/" + item->name).c_str(),
            [item](benchmark::State& st) {
                for (auto _ : st) {
                    DFA dfa = extract_raw_dfa(item->tables, OptLevel::O1);
                    benchmark::DoNotOptimize(dfa.transitions.data());
                }
                st.counters["states_O1"] = static_cast<double>(item->opt_o1.num_states() - 1);
                st.counters["cols_O1"] = static_cast<double>(item->opt_o1.symbols.size());
            })
            ->Unit(benchmark::kMicrosecond);

        benchmark::RegisterBenchmark(
            ("Optimize_O2/" + item->name).c_str(),
            [item](benchmark::State& st) {
                for (auto _ : st) {
                    DFA dfa = optimize_dfa(item->raw_o1, OptLevel::O2);
                    benchmark::DoNotOptimize(dfa.transitions.data());
                }
                st.counters["states_O2"] = static_cast<double>(item->opt_o2.num_states() - 1);
            })
            ->Unit(benchmark::kMicrosecond);

        benchmark::RegisterBenchmark(
            ("Optimize_O3/" + item->name).c_str(),
            [item](benchmark::State& st) {
                for (auto _ : st) {
                    DFA dfa = optimize_dfa(item->raw_o1, OptLevel::O3);
                    benchmark::DoNotOptimize(dfa.transitions.data());
                }
                const int s0 = item->raw_o0.num_states() - 1;
                const int s3 = item->opt_o3.num_states() - 1;
                st.counters["states_O0"] = static_cast<double>(s0);
                st.counters["states_O3"] = static_cast<double>(s3);
                st.counters["cols_O3"] = static_cast<double>(item->opt_o3.symbols.size());
                st.counters["reduction_pct"] =
                    s0 > 0 ? 100.0 * static_cast<double>(s0 - s3) / static_cast<double>(s0) : 0.0;
                st.counters["flex_bytes"] = static_cast<double>(item->flex_bytes);
                st.counters["dense256_O1_bytes"] = static_cast<double>(item->dense256_o1_bytes);
                st.counters["compression_x"] =
                    static_cast<double>(item->dense256_o1_bytes) /
                    static_cast<double>(item->flex_bytes);
            })
            ->Unit(benchmark::kMicrosecond);

        benchmark::RegisterBenchmark(
            ("Lookup_FlexCompressed/" + item->name).c_str(),
            [item](benchmark::State& st) {
                const uint8_t* ec = item->ec8.data();
                const int16_t* meta = item->meta16.data();
                const int16_t* base = item->base16.data();
                const int16_t* def = item->def16.data();
                const int16_t* nxt = item->nxt16.data();
                const int16_t* chk = item->chk16.data();
                const int bound = item->bound;
                const int jam = item->jamstate;
                const auto& buf = item->workload;
                const size_t len = buf.size();

                int64_t total_fallbacks = 0;
                int64_t total_steps = 0;

                for (auto _ : st) {
                    int state = 1;
                    int64_t acc = 0;
                    for (size_t i = 0; i < len; ++i) {
                        int c = ec[buf[i]];
                        while (chk[base[state] + c] != state) {
                            ++total_fallbacks;
                            state = def[state];
                            if (state >= bound) c = meta[c];
                        }
                        state = nxt[base[state] + c];
                        if (state == jam || state == 0) state = 1;
                        acc += state;
                    }
                    total_steps += static_cast<int64_t>(len);
                    benchmark::DoNotOptimize(acc);
                }
                st.SetItemsProcessed(total_steps);
                st.counters["avg_fallbacks"] =
                    static_cast<double>(total_fallbacks) / static_cast<double>(total_steps);
            })
            ->Unit(benchmark::kMicrosecond);

        benchmark::RegisterBenchmark(
            ("Lookup_Dense256/" + item->name).c_str(),
            [item](benchmark::State& st) {
                const int16_t* dense = item->dense_o3.data();
                const auto& buf = item->workload;
                const size_t len = buf.size();
                int64_t total_steps = 0;

                for (auto _ : st) {
                    int state = 1;
                    int64_t acc = 0;
                    for (size_t i = 0; i < len; ++i) {
                        state = dense[static_cast<size_t>(state) * 256u + buf[i]];
                        if (state == 0) state = 1;
                        acc += state;
                    }
                    total_steps += static_cast<int64_t>(len);
                    benchmark::DoNotOptimize(acc);
                }
                st.SetItemsProcessed(total_steps);
            })
            ->Unit(benchmark::kMicrosecond);
    }
}

} // namespace

int main(int argc, char** argv) {
    bool summary_only = false;
    std::vector<char*> filtered_argv;
    filtered_argv.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        if (std::string(argv[i]) == "--summary-csv") {
            summary_only = true;
        } else {
            filtered_argv.push_back(argv[i]);
        }
    }

    const std::filesystem::path corpus_dir(DFATT_BENCH_CORPUS_DIR);
    if (!std::filesystem::is_directory(corpus_dir)) {
        std::cerr << "Benchmark corpus directory not found: " << corpus_dir << '\n';
        return 1;
    }

    auto corpus = load_corpus(corpus_dir);
    if (corpus.empty()) {
        std::cerr << "No valid Flex scanners found in " << corpus_dir << '\n';
        return 1;
    }

    if (summary_only) {
        print_summary_csv(corpus);
        return 0;
    }

    register_benchmarks(corpus);
    int bench_argc = static_cast<int>(filtered_argv.size());
    benchmark::Initialize(&bench_argc, filtered_argv.data());
    if (benchmark::ReportUnrecognizedArguments(bench_argc, filtered_argv.data())) {
        return 1;
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
