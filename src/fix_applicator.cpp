#include "dep_fixer/fix_applicator.hpp"
#include "dep_fixer/logger.hpp"
#include <fstream>
#include <sstream>
#include <array>
#include <cstdio>
#include <algorithm>

namespace dep_fixer {

namespace fs = std::filesystem;

FixApplicator::FixApplicator(const std::string& projectRoot)
    : projectRoot_(projectRoot) {}

// ── Public API ───────────────────────────────────────────────────────────────

std::vector<ApplyResult> FixApplicator::applyPlan(const FixPlan& plan) {
    rollbackLog_.clear();
    std::vector<ApplyResult> results;
    results.reserve(plan.size());
    for (const auto& action : plan) {
        auto r = applyAction(action);
        results.push_back(r);
        if (!r.success) {
            LOG_WARN("[Applicator] Action failed: " + r.message);
        }
    }
    return results;
}

ApplyResult FixApplicator::applyAction(const FixAction& action) {
    switch (action.type) {
        case FixAction::Type::INSTALL_PACKAGE:        return handleInstallPackage(action);
        case FixAction::Type::ADD_CMAKE_FIND_PACKAGE: return handleAddCMakeFindPackage(action);
        case FixAction::Type::ADD_INCLUDE_DIR:        return handleAddIncludeDir(action);
        case FixAction::Type::ADD_LINK_LIBRARY:       return handleAddLinkLibrary(action);
        case FixAction::Type::SET_CMAKE_VAR:          return handleSetCMakeVar(action);
        case FixAction::Type::RUN_COMMAND:            return handleRunCommand(action);
        default: return {false, "Unknown action type", action.description};
    }
}

bool FixApplicator::rollback() {
    bool allOk = true;
    LOG_INFO("[Applicator] Rolling back " + std::to_string(rollbackLog_.size()) + " change(s)");

    // Reverse order so later changes are undone first
    for (auto it = rollbackLog_.rbegin(); it != rollbackLog_.rend(); ++it) {
        const auto& snap = *it;
        try {
            if (!snap.fileExistedBefore) {
                fs::remove(snap.filePath);
                LOG_DEBUG("[Rollback] Removed new file: " + snap.filePath);
            } else {
                std::ofstream ofs(snap.filePath, std::ios::trunc);
                if (!ofs) { allOk = false; continue; }
                ofs << snap.originalContent;
                LOG_DEBUG("[Rollback] Restored: " + snap.filePath);
            }
        } catch (const std::exception& ex) {
            LOG_ERROR("[Rollback] Failed for " + snap.filePath + ": " + ex.what());
            allOk = false;
        }
    }
    rollbackLog_.clear();
    return allOk;
}

void FixApplicator::commit() {
    rollbackLog_.clear();
}

// ── Private handlers ─────────────────────────────────────────────────────────

ApplyResult FixApplicator::handleInstallPackage(const FixAction& action) {
    std::string pm  = detectPackageManager();
    std::string cmd;

    if      (pm == "apt")  cmd = "sudo apt-get install -y " + action.target;
    else if (pm == "dnf")  cmd = "sudo dnf install -y "     + action.target;
    else if (pm == "yum")  cmd = "sudo yum install -y "     + action.target;
    else if (pm == "brew") cmd = "brew install "            + action.target;
    else                   cmd = "echo 'Install: "          + action.target + "'";

    if (dryRun_) {
        LOG_INFO("[DryRun] Would run: " + cmd);
        return {true, "DryRun: " + cmd, action.description};
    }

    std::string output;
    int rc = runShell(cmd, output);
    if (rc != 0) {
        LOG_ERROR("[Applicator] Package install failed (rc=" + std::to_string(rc) + "): " + output);
        return {false, "Install failed: " + output, action.description};
    }
    LOG_INFO("[Applicator] Installed: " + action.target);
    return {true, "Installed " + action.target, action.description};
}

ApplyResult FixApplicator::handleAddCMakeFindPackage(const FixAction& action) {
    if (dryRun_) {
        LOG_INFO("[DryRun] Would patch CMakeLists.txt: " + action.description);
        return {true, "DryRun: " + action.description, action.description};
    }
    const std::string snippet =
        "\n# Auto-added by dep_fixer\n"
        "find_package(" + action.target + " REQUIRED)\n";

    snapshotFile(cmakeListsPath());
    bool ok = appendToCMakeLists(snippet);
    if (!ok) return {false, "Failed to patch CMakeLists.txt", action.description};
    LOG_INFO("[Applicator] Added find_package(" + action.target + ") to CMakeLists.txt");
    return {true, "Added find_package(" + action.target + ")", action.description};
}

ApplyResult FixApplicator::handleAddIncludeDir(const FixAction& action) {
    if (dryRun_) {
        LOG_INFO("[DryRun] Would patch CMakeLists.txt: " + action.description);
        return {true, "DryRun: " + action.description, action.description};
    }
    const std::string snippet =
        "\n# Auto-added by dep_fixer\n"
        "include_directories(\"" + action.value + "\")\n";

    snapshotFile(cmakeListsPath());
    bool ok = appendToCMakeLists(snippet);
    if (!ok) return {false, "Failed to patch CMakeLists.txt", action.description};
    LOG_INFO("[Applicator] Added include_directories(\"" + action.value + "\")");
    return {true, "Added include dir: " + action.value, action.description};
}

ApplyResult FixApplicator::handleAddLinkLibrary(const FixAction& action) {
    if (dryRun_) {
        LOG_INFO("[DryRun] Would patch CMakeLists.txt: " + action.description);
        return {true, "DryRun: " + action.description, action.description};
    }
    // We append a global link_libraries() call as a safe default
    const std::string snippet =
        "\n# Auto-added by dep_fixer\n"
        "link_libraries(" + action.value + ")\n";

    snapshotFile(cmakeListsPath());
    bool ok = appendToCMakeLists(snippet);
    if (!ok) return {false, "Failed to patch CMakeLists.txt", action.description};
    LOG_INFO("[Applicator] Added link_libraries(" + action.value + ")");
    return {true, "Linked: " + action.value, action.description};
}

ApplyResult FixApplicator::handleSetCMakeVar(const FixAction& action) {
    if (dryRun_) {
        LOG_INFO("[DryRun] Would patch CMakeLists.txt: " + action.description);
        return {true, "DryRun: " + action.description, action.description};
    }
    const std::string snippet =
        "\n# Auto-added by dep_fixer\n"
        "set(" + action.target + " " + action.value + ")\n";

    snapshotFile(cmakeListsPath());
    bool ok = appendToCMakeLists(snippet);
    if (!ok) return {false, "Failed to patch CMakeLists.txt", action.description};
    return {true, "Set CMake var " + action.target, action.description};
}

ApplyResult FixApplicator::handleRunCommand(const FixAction& action) {
    if (dryRun_) {
        LOG_INFO("[DryRun] Would run: " + action.value);
        return {true, "DryRun: " + action.value, action.description};
    }
    std::string output;
    int rc = runShell(action.value, output);
    return {rc == 0, output, action.description};
}

// ── Helpers ──────────────────────────────────────────────────────────────────

std::string FixApplicator::cmakeListsPath() const {
    return (projectRoot_ / "CMakeLists.txt").string();
}

void FixApplicator::snapshotFile(const std::string& path) {
    Snapshot snap;
    snap.filePath = path;
    snap.fileExistedBefore = fs::exists(path);
    if (snap.fileExistedBefore) {
        std::ifstream ifs(path);
        std::ostringstream oss;
        oss << ifs.rdbuf();
        snap.originalContent = oss.str();
    }
    rollbackLog_.push_back(std::move(snap));
}

bool FixApplicator::appendToCMakeLists(const std::string& text) {
    std::ofstream ofs(cmakeListsPath(), std::ios::app);
    if (!ofs) {
        LOG_ERROR("[Applicator] Cannot open CMakeLists.txt for writing");
        return false;
    }
    ofs << text;
    return true;
}

bool FixApplicator::patchCMakeLists(const std::string& searchAnchor,
                                     const std::string& insertion) {
    std::ifstream ifs(cmakeListsPath());
    if (!ifs) return false;
    std::string content((std::istreambuf_iterator<char>(ifs)),
                         std::istreambuf_iterator<char>());
    ifs.close();

    auto pos = content.find(searchAnchor);
    if (pos == std::string::npos) return appendToCMakeLists(insertion);

    content.insert(pos, insertion + "\n");
    std::ofstream ofs(cmakeListsPath(), std::ios::trunc);
    if (!ofs) return false;
    ofs << content;
    return true;
}

int FixApplicator::runShell(const std::string& cmd, std::string& output) const {
    output.clear();
    std::string fullCmd = cmd + " 2>&1";
    std::array<char, 256> buf;
    FILE* pipe = popen(fullCmd.c_str(), "r");
    if (!pipe) return -1;
    while (fgets(buf.data(), buf.size(), pipe)) {
        output += buf.data();
    }
    return pclose(pipe);
}

std::string FixApplicator::detectPackageManager() const {
    auto has = [](const std::string& tool) {
        return system(("which " + tool + " > /dev/null 2>&1").c_str()) == 0;
    };
    if (has("apt-get")) return "apt";
    if (has("dnf"))     return "dnf";
    if (has("yum"))     return "yum";
    if (has("brew"))    return "brew";
    return "unknown";
}

} // namespace dep_fixer
