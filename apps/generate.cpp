#ifndef GIT_COMMIT
#define GIT_COMMIT "unknown"
#endif

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>

#include "../algorithms/common/writer.hpp"
#include "../algorithms/common/utils.hpp"

#include "../generators/chordal_gen.hpp"
#include "../generators/interval_gen.hpp"

struct gen_options {
    std::string generator;
    std::string out_path;
    int n;
    std::optional<int> k;
    std::optional<double> r;
    std::uint64_t seed = 1;
    bool print_graph = false;
};

static gen_options parse_args(const int argc, char** argv) {
    error_if(argc < 4, "usage: generate generator_name [options]");
    gen_options opt;
    const std::string generator = argv[1];

    if (generator == "chordal") {
        opt.generator = "chordal";
    } else if (generator == "interval") {
        opt.generator = "interval";
    } else error_if(true, "unknown generator");

    opt.n = std::stoi(argv[2]);
    error_if(opt.n < 1,"n must be at least 1");

    if (generator == "chordal") {
        opt.k = std::stoi(argv[3]);
        error_if(opt.k < 1,"k must be at least 1");
    } else if (generator == "interval") {
        opt.r = std::stod(argv[3]);
        error_if(opt.r < 0 || opt.r > 1,"r must be between 0 and 1");
    }

    for (int i = 4; i < argc; ++i) {
        const std::string arg = argv[i];

        // flags that take a value: read the next word
        auto value = [&]() -> std::string {
            error_if(i + 1 >= argc, "missing value after " + arg);
            return argv[++i];
        };

        // set the options values
        if (arg == "--seed")             opt.seed        = std::stoull(value());
        else if (arg == "--path")        opt.out_path    = value();
        else if (arg == "--print-graph") opt.print_graph = true;
        else error_if(true, "unknown option: " + arg);
    }
    error_if(!opt.out_path.empty() && opt.print_graph == true,"--print-graph and --path are incompatible option");
    error_if(opt.out_path.empty() && opt.print_graph == false, "you must choose one option between --print-graph and --path");
    return opt;
}

static void print_row(std::ostream & out, const gen_options & opt, const graph & gr) {
    if (!opt.out_path.empty()) {
        out << std::filesystem::path(opt.out_path).filename().string() << ",";
        out << gr.file_class.value() << ",";
        out << opt.generator << ",";
        out << gr.n << ",";
        out << gr.m << ",";
        if (opt.generator == "chordal") {
            out << opt.k.value() << ",";
        } else out << opt.r.value() << ",";
        out << opt.seed << ",";
        out << gr.file_omega.value() << ",";
        out << GIT_COMMIT;
    }
}

// static void print_error_row(std::ostream& out, const gen_options& opt) {
//     if (!opt.out_path.empty()) { // path
//         out << std::filesystem::path(opt.out_path).filename().string() << ",";
//     }
//     out << opt.generator << ","; // generator
//     out << opt.n << ",";         // n
//     if (opt.k.has_value()) {     // k
//         out << opt.k.value() << ",";
//     }
//     if (opt.r.has_value()) {     // r
//         out << opt.r.value() << ",";
//     }
//     out << opt.seed << ",";      // seed
//     out << GIT_COMMIT << "\n";   // git_commit
// }

int main(const int argc, char** argv) {
    gen_options opt;
    try {
        opt = parse_args(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "generate: " << e.what() << "\n";
        std::cerr << "format: generate chordal/interval <n> <k> [--seed S] (--path FILE | --print-graph)\n";
        return 1;
    }

    try {
        graph gr;
        std::string peo_string;
        std::vector<Interval> intervals;
        std::map<std::string, std::string> meta;

        if (opt.generator == "chordal") {
            auto [first, second] = chordal_gen(opt.n, opt.k.value(), opt.seed);
            gr = std::move(first);
            for (const int v : second) peo_string += std::to_string(v + 1) + " ";
            meta["peo"] = peo_string;
        }
        else if (opt.generator == "interval") {
            auto [first, second] = interval_gen(opt.n, opt.r.value(), opt.seed);
            gr = std::move(first);
            intervals = std::move(second);
        }
        // add meta
        meta["git_commit"] = GIT_COMMIT;
        if (opt.generator == "chordal") {
            meta["source"] = "chordal_gen";
        } else meta["source"] = "interval_gen";
        meta["class"] = gr.file_class.value();
        meta["omega"] = std::to_string(gr.file_omega.value());
        meta["seed"] = std::to_string(opt.seed);
        error_if(gr.n != opt.n, "generated graph is of the wrong size");
        meta["n"] = std::to_string(gr.n);
        if (opt.k.has_value()) {
            error_if(gr.k != opt.k, "generated graph has the wrong k value");
            meta["k"] = std::to_string(gr.k.value());
        }
        if (opt.r.has_value()) {
            error_if(gr.r != opt.r, "generated graph has the wrong r value");
            meta["r"] = std::format("{}", gr.r.value());
        }

        // get edges and print the graph
        const std::vector<std::pair<int, int>> edges = gr.edges();

        // write the solution
        if (!opt.out_path.empty()) { // path given
            // open file
            std::ofstream file(opt.out_path);
            error_if(!file, "cannot open solution file: " + opt.out_path);
            // write to it
            if (opt.generator == "chordal") {
                write_gr(file, gr.n, edges, meta);
            } else write_gr(file, gr.n, edges, meta, &intervals);
            error_if(!file, "error while writing solution file: " + opt.out_path);
        } else if (opt.print_graph) {
            // write to cout
            if (opt.generator == "chordal") {
                write_gr(std::cout, gr.n, edges, meta);
            } else write_gr(std::cout, gr.n, edges, meta, &intervals);
        }

        if (!opt.print_graph) {
            // print row for the csv
            print_row(std::cout, opt, gr); std::cout << "\n";
        }

    } catch (const std::exception& e) {
        std::cerr << "generate: " << e.what() << "\n";
        std::cerr << "format: generate chordal/interval <n> <k> [--seed S] (--path FILE | --print-graph)\n";
        return 1;
    }
}
