#include "dep_fixer/engine.hpp"
#include <sstream>
#include <algorithm>

namespace dep_fixer {

Engine::Engine(const EngineConfig& cfg)
    : cfg_(cfg),
      resolver_(db_),
      applicator_(cfg.projectRoot),
      buildRunner_(cfg.buildDir.empty() ? cfg.projectRoot + "/build" : cfg.buildDir)
{
    if (!cfg.logFile.empty()) {
        Logger::instance().setLogFile(cfg.logFile);
    }
    if (cfg.verbose) {
        Logger::instance().setLevel(LogLevel::DEBUG);
    }

    applicator_.setDryRun(cfg.dryRun);

    // Wire build output to logger
    buildRunner_.setOutputCallback([](const std::string& line) {
        LOG_DEBUG("[Build] " + line);
    });

    resolver_.setProgressCallback([this](const std::string& msg) {
        progress(msg);
    });
}

void Engine::progress(const std::string& msg) const {
    LOG_INFO(msg);
    if (progressCb_) progressCb_(msg);
}

EngineReport Engine::run() {
    EngineReport report;
    progress("=== DepFixer Engine starting ===");
    progress("Project root : " + cfg_.projectRoot);
    progress("Max iterations: " + std::to_string(cfg_.maxIterations));

    for (int i = 1; i <= cfg_.maxIterations; ++i) {
        auto iter = runOneIteration(i);
        report.iterations.push_back(iter);
        report.totalIterations = i;

        if (iter.buildSucceeded) {
            report.finalSuccess = true;
            progress("✓ Build succeeded on iteration " + std::to_string(i));
            break;
        }
        if (iter.errorsFound == 0 && !iter.buildSucceeded) {
            progress("Build failed but no parseable errors — stopping");
            break;
        }
        if (iter.fixesApplied == 0) {
            progress("No fixes could be applied — stopping");
            break;
        }
    }

    // Summarise
    std::ostringstream ss;
    ss << (report.finalSuccess ? "SUCCESS" : "FAILURE")
       << " after " << report.totalIterations << " iteration(s). ";
    for (const auto& it : report.iterations) {
        ss << "\n  [iter " << it.iteration << "] "
           << it.errorsFound  << " errors, "
           << it.fixesApplied << " fixes applied, "
           << it.fixesFailed  << " failed"
           << (it.rolledBack ? " [ROLLED BACK]" : "");
    }
    report.summary = ss.str();
    progress("=== " + report.summary + " ===");
    return report;
}

IterationReport Engine::runOneIteration(int iteration) {
    IterationReport report;
    report.iteration = iteration;
    progress("--- Iteration " + std::to_string(iteration) + " ---");

    // 1. Build
    auto buildResult = buildRunner_.configureAndBuild();
    if (buildResult.success) {
        report.buildSucceeded = true;
        return report;
    }

    // 2. Parse errors
    auto errors = parser_.parse(buildResult.allOutput());
    report.errorsFound = static_cast<int>(errors.size());
    progress("Found " + std::to_string(errors.size()) + " parseable error(s)");

    if (errors.empty()) return report;

    // 3. Resolve
    auto plan = resolver_.resolve(errors, cfg_.maxResolveDepth);
    if (plan.empty()) {
        progress("No resolvable fixes");
        return report;
    }

    // 4. Apply
    auto results = applicator_.applyPlan(plan);
    bool anyFail = false;
    for (const auto& r : results) {
        if (r.success) {
            ++report.fixesApplied;
            progress("  ✓ " + r.actionDescription);
        } else {
            ++report.fixesFailed;
            progress("  ✗ " + r.actionDescription + " → " + r.message);
            anyFail = true;
        }
    }

    // 5. If all fixes failed, roll back
    if (report.fixesApplied == 0 && anyFail) {
        progress("All fixes failed — rolling back");
        applicator_.rollback();
        report.rolledBack = true;
    }

    return report;
}

} // namespace dep_fixer
