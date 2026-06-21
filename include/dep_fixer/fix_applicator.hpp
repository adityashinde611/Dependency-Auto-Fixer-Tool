#pragma once

#include "dependency_resolver.hpp"
#include <string>
#include <vector>
#include <filesystem>

namespace dep_fixer {

// One snapshot entry used for rollback
struct Snapshot {
    std::string filePath;
    std::string originalContent;
    bool        fileExistedBefore{true};
};

using RollbackLog = std::vector<Snapshot>;

// ── Fix applicator ───────────────────────────────────────────────────────────

struct ApplyResult {
    bool        success{false};
    std::string message;
    std::string actionDescription;
};

class FixApplicator {
public:
    explicit FixApplicator(const std::string& projectRoot);

    /// Apply a full fix plan; returns per-action results.
    std::vector<ApplyResult> applyPlan(const FixPlan& plan);

    /// Apply a single action.
    ApplyResult applyAction(const FixAction& action);

    /// Roll back all changes made in the last applyPlan() call.
    bool rollback();

    /// Clear the rollback log (commit changes permanently).
    void commit();

    const RollbackLog& rollbackLog() const { return rollbackLog_; }

    // Whether to actually run shell commands (false = dry-run)
    void setDryRun(bool dryRun) { dryRun_ = dryRun; }

private:
    std::filesystem::path projectRoot_;
    RollbackLog           rollbackLog_;
    bool                  dryRun_{false};

    // Per-action handlers
    ApplyResult handleInstallPackage(const FixAction& action);
    ApplyResult handleAddCMakeFindPackage(const FixAction& action);
    ApplyResult handleAddIncludeDir(const FixAction& action);
    ApplyResult handleAddLinkLibrary(const FixAction& action);
    ApplyResult handleSetCMakeVar(const FixAction& action);
    ApplyResult handleRunCommand(const FixAction& action);

    // CMakeLists.txt helpers
    std::string cmakeListsPath() const;
    bool patchCMakeLists(const std::string& searchAnchor,
                         const std::string& insertion);
    bool appendToCMakeLists(const std::string& text);

    // Snapshot helpers
    void snapshotFile(const std::string& path);
    int  runShell(const std::string& cmd, std::string& output) const;
    std::string detectPackageManager() const;
};

} // namespace dep_fixer
