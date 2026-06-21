#pragma once

#include "build_runner.hpp"
#include "error_parser.hpp"
#include "dependency_resolver.hpp"
#include "fix_applicator.hpp"
#include "logger.hpp"
#include <string>
#include <functional>

namespace dep_fixer {

struct EngineConfig {
    std::string projectRoot;
    std::string buildDir;           // default: projectRoot/build
    std::string logFile;            // empty = console only
    int         maxIterations{5};   // retry limit
    int         maxResolveDepth{8};
    bool        dryRun{false};
    bool        autoInstall{true};  // actually run apt-get / dnf etc.
    bool        verbose{false};
};

struct IterationReport {
    int         iteration{0};
    bool        buildSucceeded{false};
    int         errorsFound{0};
    int         fixesApplied{0};
    int         fixesFailed{0};
    bool        rolledBack{false};
};

struct EngineReport {
    bool                        finalSuccess{false};
    int                         totalIterations{0};
    std::vector<IterationReport> iterations;
    std::string                 summary;
};

// ── Engine ───────────────────────────────────────────────────────────────────

class Engine {
public:
    explicit Engine(const EngineConfig& cfg);

    /// Run the full detect-fix-rebuild loop.
    EngineReport run();

    using ProgressCallback = std::function<void(const std::string&)>;
    void setProgressCallback(ProgressCallback cb) { progressCb_ = std::move(cb); }

private:
    EngineConfig        cfg_;
    ErrorParser         parser_;
    DependencyDatabase  db_;
    DependencyResolver  resolver_;
    FixApplicator       applicator_;
    BuildRunner         buildRunner_;
    ProgressCallback    progressCb_;

    void progress(const std::string& msg) const;
    IterationReport runOneIteration(int iteration);
};

} // namespace dep_fixer
