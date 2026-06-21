#include "dep_fixer/dependency_resolver.hpp"
#include "dep_fixer/logger.hpp"
#include <algorithm>
#include <fstream>

namespace dep_fixer {

// ── DependencyDatabase ───────────────────────────────────────────────────────

DependencyDatabase::DependencyDatabase() {
    loadBuiltins();
    buildIndexes();
}

void DependencyDatabase::loadBuiltins() {
    libs_ = {
        { "OpenSSL", {"libssl-dev", "openssl-devel", "openssl"},
          {"openssl/ssl.h", "openssl/crypto.h"},
          {"OpenSSL", "openssl"},
          {"openssl", "libssl"},
          "-lssl -lcrypto" },

        { "zlib", {"zlib1g-dev", "zlib-devel", "zlib"},
          {"zlib.h"},
          {"ZLIB", "zlib"},
          {"zlib"},
          "-lz" },

        { "Boost", {"libboost-all-dev", "boost-devel", "boost"},
          {"boost/version.hpp", "boost/filesystem.hpp", "boost/thread.hpp"},
          {"Boost", "boost"},
          {},
          "-lboost_system" },

        { "curl", {"libcurl4-openssl-dev", "libcurl-devel", "curl"},
          {"curl/curl.h"},
          {"CURL", "curl"},
          {"libcurl"},
          "-lcurl" },

        { "pthread", {"libc6-dev", "glibc-devel", ""},
          {"pthread.h"},
          {},
          {""},
          "-lpthread" },

        { "SQLite3", {"libsqlite3-dev", "sqlite-devel", "sqlite"},
          {"sqlite3.h"},
          {"SQLite3", "sqlite3"},
          {"sqlite3"},
          "-lsqlite3" },

        { "ZSTD", {"libzstd-dev", "libzstd-devel", "zstd"},
          {"zstd.h"},
          {"zstd"},
          {"libzstd"},
          "-lzstd" },

        { "fmt", {"libfmt-dev", "fmt-devel", "fmt"},
          {"fmt/core.h", "fmt/format.h"},
          {"fmt"},
          {"fmt"},
          "-lfmt" },

        { "spdlog", {"libspdlog-dev", "spdlog-devel", "spdlog"},
          {"spdlog/spdlog.h"},
          {"spdlog"},
          {"spdlog"},
          "-lspdlog" },

        { "OpenCV", {"libopencv-dev", "opencv-devel", "opencv"},
          {"opencv2/core.hpp", "opencv2/highgui.hpp"},
          {"OpenCV"},
          {"opencv4", "opencv"},
          "-lopencv_core -lopencv_highgui" },

        { "Eigen3", {"libeigen3-dev", "eigen3-devel", "eigen"},
          {"Eigen/Core", "Eigen/Dense"},
          {"Eigen3"},
          {"eigen3"},
          "" },

        { "nlohmann_json", {"nlohmann-json3-dev", "json-devel", "nlohmann-json"},
          {"nlohmann/json.hpp"},
          {"nlohmann_json"},
          {},
          "" },

        { "GTest", {"libgtest-dev", "gtest-devel", "googletest"},
          {"gtest/gtest.h"},
          {"GTest"},
          {},
          "-lgtest -lgtest_main" },

        { "TBB", {"libtbb-dev", "tbb-devel", "tbb"},
          {"tbb/tbb.h", "oneapi/tbb.h"},
          {"TBB"},
          {"tbb"},
          "-ltbb" },

        { "protobuf", {"libprotobuf-dev", "protobuf-devel", "protobuf"},
          {"google/protobuf/message.h"},
          {"Protobuf"},
          {"protobuf"},
          "-lprotobuf" },
    };
}

void DependencyDatabase::buildIndexes() {
    headerIndex_.clear();
    flagIndex_.clear();
    for (size_t i = 0; i < libs_.size(); ++i) {
        for (const auto& h : libs_[i].headers) {
            headerIndex_[h] = i;
        }
        if (!libs_[i].linkFlag.empty()) {
            // index just the first flag token
            std::string firstFlag = libs_[i].linkFlag.substr(0, libs_[i].linkFlag.find(' '));
            flagIndex_[firstFlag] = i;
        }
    }
}

std::optional<LibraryInfo> DependencyDatabase::findByHeader(const std::string& header) const {
    auto it = headerIndex_.find(header);
    if (it != headerIndex_.end()) return libs_[it->second];

    // Partial match: check if any known header is a suffix of the query
    for (const auto& [h, idx] : headerIndex_) {
        if (header.size() >= h.size() &&
            header.compare(header.size() - h.size(), h.size(), h) == 0) {
            return libs_[idx];
        }
    }
    return std::nullopt;
}

std::optional<LibraryInfo> DependencyDatabase::findByLinkFlag(const std::string& flag) const {
    auto it = flagIndex_.find(flag);
    if (it != flagIndex_.end()) return libs_[it->second];
    return std::nullopt;
}

std::optional<LibraryInfo> DependencyDatabase::findBySymbol(const std::string& symbol) const {
    // Heuristic: check symbol prefix against known lib names
    for (const auto& lib : libs_) {
        std::string lower = lib.name;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if (symbol.find(lower) != std::string::npos ||
            symbol.find(lib.name) != std::string::npos) {
            return lib;
        }
    }
    return std::nullopt;
}

// ── DependencyResolver ───────────────────────────────────────────────────────

DependencyResolver::DependencyResolver(const DependencyDatabase& db) : db_(db) {}

void DependencyResolver::progress(const std::string& msg) const {
    LOG_INFO("[Resolver] " + msg);
    if (progressCb_) progressCb_(msg);
}

std::optional<FixAction> DependencyResolver::resolveOne(const BuildError& error) const {
    switch (error.kind) {
        case ErrorKind::MISSING_HEADER: {
            auto info = db_.findByHeader(error.symbol);
            if (info) {
                progress("Matched header '" + error.symbol + "' → " + info->name);
                if (!info->cmakeModule.empty()) {
                    return FixAction{
                        FixAction::Type::ADD_CMAKE_FIND_PACKAGE,
                        info->cmakeModule[0],
                        "",
                        "Add find_package(" + info->cmakeModule[0] + " REQUIRED)",
                        10
                    };
                }
                if (!info->packageNames.empty() && !info->packageNames[0].empty()) {
                    return FixAction{
                        FixAction::Type::INSTALL_PACKAGE,
                        info->packageNames[0],
                        "",
                        "Install " + info->packageNames[0],
                        20
                    };
                }
            }
            // Fallback: try to add include dir
            return FixAction{
                FixAction::Type::ADD_INCLUDE_DIR,
                "",
                "/usr/include",
                "Add /usr/include to include path for '" + error.symbol + "'",
                80
            };
        }

        case ErrorKind::MISSING_LIBRARY: {
            auto info = db_.findByLinkFlag(error.symbol);
            if (info) {
                progress("Matched link flag '" + error.symbol + "' → " + info->name);
                FixAction fa;
                fa.type        = FixAction::Type::ADD_LINK_LIBRARY;
                fa.target      = info->name;
                fa.value       = info->linkFlag;
                fa.description = "Link against " + info->name + " (" + info->linkFlag + ")";
                fa.priority    = 30;
                return fa;
            }
            // Unknown lib: just try to install by flag name (strip -l)
            std::string pkg = error.symbol;
            if (pkg.substr(0, 2) == "-l") pkg = "lib" + pkg.substr(2) + "-dev";
            return FixAction{
                FixAction::Type::INSTALL_PACKAGE,
                pkg,
                "",
                "Install " + pkg,
                40
            };
        }

        case ErrorKind::UNDEFINED_REFERENCE: {
            auto info = db_.findBySymbol(error.symbol);
            if (info && !info->linkFlag.empty()) {
                progress("Matched symbol '" + error.symbol + "' → " + info->name);
                return FixAction{
                    FixAction::Type::ADD_LINK_LIBRARY,
                    info->name,
                    info->linkFlag,
                    "Link against " + info->name + " for symbol '" + error.symbol + "'",
                    30
                };
            }
            break;
        }

        case ErrorKind::MISSING_PKG: {
            auto info = db_.findByHeader(error.symbol);
            if (!info) {
                // Try a direct package name lookup
                for (const auto& [h, idx] : std::unordered_map<std::string,int>{}) {
                    (void)h; (void)idx; // placeholder
                }
                return FixAction{
                    FixAction::Type::INSTALL_PACKAGE,
                    error.symbol,
                    "",
                    "Install package: " + error.symbol,
                    25
                };
            }
            if (info && !info->packageNames.empty()) {
                return FixAction{
                    FixAction::Type::INSTALL_PACKAGE,
                    info->packageNames[0],
                    "",
                    "Install " + info->packageNames[0] + " for CMake package " + error.symbol,
                    25
                };
            }
            break;
        }

        default: break;
    }
    return std::nullopt;
}

FixPlan DependencyResolver::resolve(const BuildErrors& errors, int maxDepth) const {
    FixPlan plan;
    std::unordered_set<std::string> resolved;

    auto processErrors = [&](const BuildErrors& errs, int depth) {
        if (depth > maxDepth) {
            LOG_WARN("[Resolver] Max recursion depth reached (" + std::to_string(maxDepth) + ")");
            return;
        }
        for (const auto& err : errs) {
            std::string key = std::to_string(static_cast<int>(err.kind)) + "|" + err.symbol;
            if (resolved.count(key)) continue;
            resolved.insert(key);

            auto action = resolveOne(err);
            if (action) {
                plan.push_back(std::move(*action));
            } else {
                LOG_WARN("[Resolver] No fix found for: " + err.symbol
                         + " (kind=" + std::to_string(static_cast<int>(err.kind)) + ")");
            }
        }
    };

    processErrors(errors, 0);
    dedup(plan);
    sortByPriority(plan);

    progress("Resolved " + std::to_string(plan.size())
             + " fix action(s) from " + std::to_string(errors.size()) + " error(s)");
    return plan;
}

void DependencyResolver::dedup(FixPlan& plan) const {
    std::unordered_set<std::string> seen;
    FixPlan result;
    for (auto& a : plan) {
        std::string key = std::to_string(static_cast<int>(a.type)) + "|" + a.target + "|" + a.value;
        if (!seen.count(key)) {
            seen.insert(key);
            result.push_back(std::move(a));
        }
    }
    plan = std::move(result);
}

void DependencyResolver::sortByPriority(FixPlan& plan) const {
    std::stable_sort(plan.begin(), plan.end(),
        [](const FixAction& a, const FixAction& b) {
            return a.priority < b.priority;
        });
}

} // namespace dep_fixer
