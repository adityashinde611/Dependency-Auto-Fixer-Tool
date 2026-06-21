#include "dep_fixer/engine.hpp"
#include "dep_fixer/logger.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;
using namespace dep_fixer;

static void printUsage(const char* argv0) {
    std::cout <<
R"(Usage: dep_fixer [OPTIONS] <project_root>

Options:
  -b, --build-dir <dir>     Build directory (default: <project_root>/build)
  -l, --log-file  <file>    Log output file (default: dep_fixer.log)
  -n, --iterations <N>      Maximum fix iterations (default: 5)
  -d, --dry-run             Plan fixes but do not apply them
  -v, --verbose             Enable debug logging
  --no-install              Skip package install actions
  -h, --help                Show this help

Example:
  dep_fixer /path/to/my/project
  dep_fixer --dry-run --verbose /path/to/my/project
)";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    EngineConfig cfg;
    cfg.logFile      = "dep_fixer.log";
    cfg.maxIterations = 5;

    std::vector<std::string> args(argv + 1, argv + argc);
    std::string projectRoot;

    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-h" || a == "--help") { printUsage(argv[0]); return 0; }
        else if ((a == "-b" || a == "--build-dir") && i + 1 < args.size())
            cfg.buildDir = args[++i];
        else if ((a == "-l" || a == "--log-file") && i + 1 < args.size())
            cfg.logFile = args[++i];
        else if ((a == "-n" || a == "--iterations") && i + 1 < args.size())
            cfg.maxIterations = std::stoi(args[++i]);
        else if (a == "-d" || a == "--dry-run")
            cfg.dryRun = true;
        else if (a == "-v" || a == "--verbose")
            cfg.verbose = true;
        else if (a == "--no-install")
            cfg.autoInstall = false;
        else if (a[0] != '-')
            projectRoot = a;
        else {
            std::cerr << "Unknown option: " << a << "\n";
            printUsage(argv[0]);
            return 1;
        }
    }

    if (projectRoot.empty()) {
        std::cerr << "Error: project root not specified\n";
        printUsage(argv[0]);
        return 1;
    }

    cfg.projectRoot = fs::absolute(projectRoot).string();
    if (cfg.buildDir.empty())
        cfg.buildDir = cfg.projectRoot + "/build";

    // Ensure build dir exists
    fs::create_directories(cfg.buildDir);

    std::cout << "DepFixer v1.0.0\n";
    std::cout << "Project : " << cfg.projectRoot << "\n";
    std::cout << "Build   : " << cfg.buildDir    << "\n";
    std::cout << "Log     : " << cfg.logFile      << "\n";
    std::cout << "DryRun  : " << (cfg.dryRun ? "yes" : "no") << "\n\n";

    Engine engine(cfg);
    engine.setProgressCallback([](const std::string& msg) {
        std::cout << msg << "\n";
    });

    auto report = engine.run();
    std::cout << "\n=== Final Report ===\n" << report.summary << "\n";
    return report.finalSuccess ? 0 : 1;
}
