#include "dep_fixer/build_runner.hpp"
#include "dep_fixer/logger.hpp"
#include <array>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace dep_fixer {

namespace fs = std::filesystem;

BuildRunner::BuildRunner(const std::string& buildDir) : buildDir_(buildDir) {
    configureCmd_ = "cmake -S .. -B . -DCMAKE_BUILD_TYPE=Debug";
    buildCmd_     = autoDetectBuildTool();
}

void BuildRunner::setConfigureCommand(const std::string& cmd) { configureCmd_ = cmd; }
void BuildRunner::setBuildCommand(const std::string& cmd)     { buildCmd_     = cmd; }

BuildResult BuildRunner::configure() {
    LOG_INFO("[BuildRunner] Configure: " + configureCmd_);
    return runCommand(configureCmd_);
}

BuildResult BuildRunner::build() {
    std::string cmd = buildCmd_;
    if (parallelJobs_ > 1) {
        // cmake --build . handles both make and ninja
        cmd = "cmake --build . -- -j" + std::to_string(parallelJobs_);
    }
    LOG_INFO("[BuildRunner] Build: " + cmd);
    return runCommand(cmd);
}

BuildResult BuildRunner::configureAndBuild() {
    auto cr = configure();
    if (!cr.success) return cr;
    return build();
}

BuildResult BuildRunner::runCommand(const std::string& cmd) const {
    BuildResult result;
    std::string fullCmd = "cd " + buildDir_ + " && " + cmd + " 2>&1";

    std::array<char, 512> buf;
    FILE* pipe = popen(fullCmd.c_str(), "r");
    if (!pipe) {
        result.exitCode = -1;
        result.combined = "popen failed";
        return result;
    }

    while (fgets(buf.data(), buf.size(), pipe)) {
        std::string chunk(buf.data());
        result.combined += chunk;
        if (outputCb_) outputCb_(chunk);
    }
    result.exitCode = pclose(pipe);
    result.success  = (result.exitCode == 0);

    LOG_DEBUG("[BuildRunner] Exit code: " + std::to_string(result.exitCode));
    return result;
}

std::string BuildRunner::autoDetectBuildTool() const {
    if (fs::exists(buildDir_ + "/build.ninja")) {
        return "ninja";
    }
    return "make -j" + std::to_string(parallelJobs_);
}

} // namespace dep_fixer
