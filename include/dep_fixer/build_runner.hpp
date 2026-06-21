#pragma once

#include <string>
#include <vector>
#include <functional>

namespace dep_fixer {

struct BuildResult {
    bool        success{false};
    int         exitCode{0};
    std::string stdout_output;
    std::string stderr_output;
    std::string combined;       // stderr + stdout merged

    std::string allOutput() const { return combined; }
};

class BuildRunner {
public:
    explicit BuildRunner(const std::string& buildDir);

    /// Configure: "cmake .." + "make -jN" (or "ninja")
    void setConfigureCommand(const std::string& cmd);
    void setBuildCommand(const std::string& cmd);

    /// Run cmake configure step.
    BuildResult configure();

    /// Run the build step.
    BuildResult build();

    /// Run configure + build.
    BuildResult configureAndBuild();

    int parallelJobs() const { return parallelJobs_; }
    void setParallelJobs(int j) { parallelJobs_ = j; }

    using OutputCallback = std::function<void(const std::string&)>;
    void setOutputCallback(OutputCallback cb) { outputCb_ = std::move(cb); }

private:
    std::string     buildDir_;
    std::string     configureCmd_;
    std::string     buildCmd_;
    int             parallelJobs_{4};
    OutputCallback  outputCb_;

    BuildResult runCommand(const std::string& cmd) const;
    std::string autoDetectBuildTool() const;
};

} // namespace dep_fixer
