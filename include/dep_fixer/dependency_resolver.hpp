#pragma once

#include "error_parser.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <functional>

namespace dep_fixer {

// A concrete action the resolver wants to take
struct FixAction {
    enum class Type {
        INSTALL_PACKAGE,        // apt-get / dnf / brew install <pkg>
        ADD_CMAKE_FIND_PACKAGE, // add find_package() to CMakeLists.txt
        ADD_INCLUDE_DIR,        // add include_directories() or target_include_directories()
        ADD_LINK_LIBRARY,       // target_link_libraries()
        SET_CMAKE_VAR,          // set(VAR value)
        RUN_COMMAND,            // arbitrary shell command
    };

    Type        type;
    std::string target;         // CMake target or package name
    std::string value;          // path / library name / variable value
    std::string description;    // human-readable description
    int         priority{50};   // lower = applied first
};

using FixPlan = std::vector<FixAction>;

// ── Dependency database ──────────────────────────────────────────────────────

struct LibraryInfo {
    std::string name;
    std::vector<std::string> packageNames; // one per package manager
    std::vector<std::string> headers;      // known header files
    std::vector<std::string> cmakeModule;  // FindXxx.cmake / CONFIG names
    std::vector<std::string> pkgConfigNames;
    std::string linkFlag;                  // e.g. "-lssl"
};

class DependencyDatabase {
public:
    DependencyDatabase();

    std::optional<LibraryInfo> findByHeader(const std::string& header) const;
    std::optional<LibraryInfo> findByLinkFlag(const std::string& flag) const;
    std::optional<LibraryInfo> findBySymbol(const std::string& symbol) const;

    void loadFromFile(const std::string& jsonPath);

private:
    std::vector<LibraryInfo> libs_;
    std::unordered_map<std::string, size_t> headerIndex_;
    std::unordered_map<std::string, size_t> flagIndex_;

    void buildIndexes();
    void loadBuiltins();
};

// ── Resolver ────────────────────────────────────────────────────────────────

class DependencyResolver {
public:
    explicit DependencyResolver(const DependencyDatabase& db);

    /// Produce a fix plan for the given set of build errors.
    /// Recursive: each fix may unlock previously hidden errors.
    FixPlan resolve(const BuildErrors& errors, int maxDepth = 8) const;

    /// Resolve a single error.
    std::optional<FixAction> resolveOne(const BuildError& error) const;

    using ProgressCallback = std::function<void(const std::string&)>;
    void setProgressCallback(ProgressCallback cb) { progressCb_ = std::move(cb); }

private:
    const DependencyDatabase& db_;
    ProgressCallback progressCb_;

    void dedup(FixPlan& plan) const;
    void sortByPriority(FixPlan& plan) const;
    void progress(const std::string& msg) const;
};

} // namespace dep_fixer
