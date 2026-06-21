#include "dep_fixer/error_parser.hpp"
#include "dep_fixer/logger.hpp"
#include <sstream>

namespace dep_fixer {

ErrorParser::ErrorParser() {
    buildPatterns();
}

void ErrorParser::buildPatterns() {
    // GCC/Clang: fatal error: 'some/header.h' file not found
    patterns_.push_back({
        std::regex(R"(fatal error:\s+'([^']+)'\s+(?:file not found|No such file))"),
        ErrorKind::MISSING_HEADER, 1, 0, 0
    });

    // GCC/Clang: error: 'some/header.h': No such file (alt form)
    patterns_.push_back({
        std::regex(R"(error:\s+'([^']+\.h(?:pp|xx)?)'\s*:)"),
        ErrorKind::MISSING_HEADER, 1, 0, 0
    });

    // ld: cannot find -lfoo or -l:libfoo.so
    patterns_.push_back({
        std::regex(R"(cannot find\s+(-l\S+))"),
        ErrorKind::MISSING_LIBRARY, 1, 0, 0
    });

    // ld: library not found for -lfoo (macOS)
    patterns_.push_back({
        std::regex(R"(library not found for\s+(-l\S+))"),
        ErrorKind::MISSING_LIBRARY, 1, 0, 0
    });

    // undefined reference to `foo::bar()'
    patterns_.push_back({
        std::regex(R"(undefined reference to\s+`([^']+)')"),
        ErrorKind::UNDEFINED_REFERENCE, 1, 0, 0
    });

    // MSVC: LNK2019: unresolved external symbol "foo"
    patterns_.push_back({
        std::regex(R"---(LNK2019.*unresolved external symbol\s+"([^"]+)")---"),
        ErrorKind::UNDEFINED_REFERENCE, 1, 0, 0
    });

    // pkg-config: Package 'foo' not found
    patterns_.push_back({
        std::regex(R"(Package\s+['"]?([^'"\s]+)['"]?\s+(?:not found|was not found))"),
        ErrorKind::MISSING_PKG, 1, 0, 0
    });

    // CMake: Could not find a package configuration file provided by "Foo"
    patterns_.push_back({
        std::regex(R"---(Could not find a package configuration file provided by "([^"]+)")---"),
        ErrorKind::MISSING_PKG, 1, 0, 0
    });

    // CMake: find_package could not find module FindFoo.cmake
    patterns_.push_back({
        std::regex(R"(find_package.*Could not find module\s+(\S+))"),
        ErrorKind::MISSING_PKG, 1, 0, 0
    });

    // ld: cannot open linker script file foo.ld
    patterns_.push_back({
        std::regex(R"(cannot open linker script file\s+(\S+))"),
        ErrorKind::LINKER_SCRIPT_MISSING, 1, 0, 0
    });

    LOG_DEBUG("ErrorParser: " + std::to_string(patterns_.size()) + " patterns loaded");
}

std::optional<BuildError> ErrorParser::parseLine(const std::string& line) const {
    for (const auto& p : patterns_) {
        std::smatch m;
        if (std::regex_search(line, m, p.re)) {
            BuildError err;
            err.raw  = line;
            err.kind = p.kind;
            if (p.symbolGroup > 0 && p.symbolGroup < (int)m.size()) {
                err.symbol = m[p.symbolGroup].str();
            }
            if (p.fileGroup > 0 && p.fileGroup < (int)m.size()) {
                err.file = m[p.fileGroup].str();
            }
            if (p.lineGroup > 0 && p.lineGroup < (int)m.size()) {
                try { err.lineNumber = std::stoi(m[p.lineGroup].str()); }
                catch (...) {}
            }
            return err;
        }
    }
    return std::nullopt;
}

BuildErrors ErrorParser::parse(const std::string& buildOutput) const {
    BuildErrors results;
    std::unordered_map<std::string, bool> seen; // deduplicate

    std::istringstream iss(buildOutput);
    std::string line;
    int lineNum = 0;

    while (std::getline(iss, line)) {
        ++lineNum;
        auto err = parseLine(line);
        if (err && err->isActionable()) {
            std::string key = std::to_string(static_cast<int>(err->kind)) + "|" + err->symbol;
            if (seen.count(key) == 0) {
                seen[key] = true;
                results.push_back(std::move(*err));
            }
        }
    }

    LOG_INFO("ErrorParser: parsed " + std::to_string(results.size())
             + " unique actionable errors from " + std::to_string(lineNum) + " lines");
    return results;
}

} // namespace dep_fixer
