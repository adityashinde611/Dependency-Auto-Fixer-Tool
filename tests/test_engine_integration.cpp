#include <gtest/gtest.h>
#include "dep_fixer/error_parser.hpp"
#include "dep_fixer/dependency_resolver.hpp"
#include "dep_fixer/fix_applicator.hpp"
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace dep_fixer;

// ── Simulate a full parse → resolve → apply pipeline ────────────────────────

class IntegrationTest : public ::testing::Test {
protected:
    fs::path tmpDir;

    void SetUp() override {
        tmpDir = fs::temp_directory_path() / "dep_fixer_integration";
        fs::create_directories(tmpDir);
        std::ofstream ofs(tmpDir / "CMakeLists.txt");
        ofs << "cmake_minimum_required(VERSION 3.16)\nproject(Foo)\nadd_executable(foo main.cpp)\n";
    }

    void TearDown() override { fs::remove_all(tmpDir); }
};

TEST_F(IntegrationTest, OpenSSLMissingHeader_FullPipeline) {
    const std::string buildOutput =
        "src/net.cpp:5:10: fatal error: 'openssl/ssl.h' file not found\n"
        "/usr/bin/ld: cannot find -lssl\n";

    ErrorParser         parser;
    DependencyDatabase  db;
    DependencyResolver  resolver(db);
    FixApplicator       app(tmpDir.string());
    app.setDryRun(false);

    auto errors = parser.parse(buildOutput);
    ASSERT_FALSE(errors.empty());

    auto plan = resolver.resolve(errors);
    ASSERT_FALSE(plan.empty());

    auto results = app.applyPlan(plan);
    bool anySuccess = false;
    for (const auto& r : results) anySuccess |= r.success;
    EXPECT_TRUE(anySuccess);

    // CMakeLists should now mention OpenSSL
    std::ifstream ifs(tmpDir / "CMakeLists.txt");
    std::string content((std::istreambuf_iterator<char>(ifs)),
                         std::istreambuf_iterator<char>());
    EXPECT_NE(content.find("OpenSSL"), std::string::npos);
}

TEST_F(IntegrationTest, ZlibMissingHeader_FullPipeline) {
    const std::string buildOutput = "fatal error: 'zlib.h' file not found\n";

    ErrorParser         parser;
    DependencyDatabase  db;
    DependencyResolver  resolver(db);
    FixApplicator       app(tmpDir.string());
    app.setDryRun(false);

    auto errors = parser.parse(buildOutput);
    auto plan   = resolver.resolve(errors);
    auto results = app.applyPlan(plan);

    ASSERT_FALSE(results.empty());
    EXPECT_TRUE(results[0].success);
}

TEST_F(IntegrationTest, RollbackAfterAllFail) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    std::ifstream ifs(tmpDir / "CMakeLists.txt");
    std::string original((std::istreambuf_iterator<char>(ifs)),
                          std::istreambuf_iterator<char>());
    ifs.close();

    // Apply something real
    FixAction action;
    action.type   = FixAction::Type::ADD_CMAKE_FIND_PACKAGE;
    action.target = "ZLIB";
    action.description = "Test";
    app.applyAction(action);

    bool ok = app.rollback();
    EXPECT_TRUE(ok);

    std::ifstream ifs2(tmpDir / "CMakeLists.txt");
    std::string restored((std::istreambuf_iterator<char>(ifs2)),
                          std::istreambuf_iterator<char>());
    EXPECT_EQ(original, restored);
}

TEST_F(IntegrationTest, MultipleErrors_PlanCoversAll) {
    const std::string buildOutput =
        "fatal error: 'curl/curl.h' file not found\n"
        "fatal error: 'sqlite3.h' file not found\n"
        "/usr/bin/ld: cannot find -lz\n";

    ErrorParser         parser;
    DependencyDatabase  db;
    DependencyResolver  resolver(db);

    auto errors = parser.parse(buildOutput);
    EXPECT_EQ(errors.size(), 3u);

    auto plan = resolver.resolve(errors);
    EXPECT_GE(plan.size(), 2u); // at least curl + sqlite resolved
}
