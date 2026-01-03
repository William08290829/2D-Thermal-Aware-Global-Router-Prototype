#pragma once    // 避免重複 include 相當於 #ifndef/#define/#endif。
#include <iostream>
#include <string>
#include <cstdlib>   // atoi


// 用來解析 <net file> <cell file> <output file>
class ArgumentParser {
public:
    std::string inputFile, outputFile;
    std::string lcf_path;
    std::string materials_path;
    std::string silicon_ptrace_path;
    std::string out_path;
    std::string grid_out_path;
    std::string grid_out_all_dir;

    bool argparse(int argc, char* argv[]) {
        if (argc < 3) {
            printUsage(argv[0]);
            return false;
        }
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "-h" || arg == "--help") {
                printUsage(argv[0]);
                return false;
            }
        }

        inputFile = argv[1];
        outputFile = argv[2];


        for (int i = 3; i < argc; ++i) {
            std::string arg = argv[i];
            auto next = [&]() -> const char * {
                if (i + 1 >= argc) {
                    return nullptr;
                }
                return argv[++i];
            };
            if (arg == "--lcf") {
                const char *v = next();
                if (!v) { std::cerr << "--lcf requires a path\n"; return 1; }
                lcf_path = v;
            } else if (arg == "--m") {
                const char *v = next();
                if (!v) { std::cerr << "--m requires a path\n"; return 1; }
                materials_path = v;
            } else if (arg == "--sp") {
                const char *v = next();
                if (!v) { std::cerr << "--sp requires a path\n"; return 1; }
                silicon_ptrace_path = v;
            } else if (arg == "--o") {
                const char *v = next();
                if (!v) { std::cerr << "--o requires a path\n"; return 1; }
                out_path = v;
            } else if (arg == "--grid_out") {
                const char *v = next();
                if (!v) { std::cerr << "--grid_out requires a path\n"; return 1; }
                grid_out_path = v;
            } else if (arg == "--grid_out_all") {
                const char *v = next();
                if (!v) { std::cerr << "--grid_out_all requires a dir\n"; return 1; }
                grid_out_all_dir = v;
            } else {
                std::cerr << "unknown arg: " << arg << "\n";
                return false;
            }
        }
        if (lcf_path.empty() || materials_path.empty() ||
            silicon_ptrace_path.empty() || out_path.empty()) {
            printUsage(argv[0]);
            return false;
        }
        return true;
    }

    // 印出用法
    static void printUsage(const char* prog_name) {
        std::cerr << "Usage: " << prog_name << " <input txt file> <output out file> --lcf <path> --m <path> --sp <path> --o <path> [--grid_out <path>] [--grid_out_all <dir>]\n";
                //   << "Example:\n"
                //   << "    " << prog_name << " ../testcase/public1.txt ../output/public1.out\n";
    }
};
