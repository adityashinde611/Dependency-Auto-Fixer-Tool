#include <gtest/gtest.h>
#include "dep_fixer/fix_applicator.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using namespace dep_fixer;

class FixApplicatorTest : public ::testing::Test {
protected:
    fs::path tmpDir;
    fs::path cmakePath;

    void SetUp() override {
        tmpDir    = fs::temp_directory_path() / "dep_fixer_test";
        cmakePath = tmpDir / "CMakeLists.txt";
        fs::create_directories(tmpDir);
        // Write a minimal CMakeLists.txt
        std::ofstream ofs(cmakePath);
        ofs << "cmake_minimum_required(VERSION 3.16)\n"
               "project(TestProject)\n"
               "add_executable(app main.cpp)\n";
    }

    void TearDown() override {
        fs::remove_all(tmpDir);
    }

    std::string readCMake() {
        std::ifstream ifs(cmakePath);
        std::ostringstream oss;
        oss << ifs.rdbuf();
        return oss.str();
    }
};

TEST_F(FixApplicatorTest, AddFindPackage_AppendsToCMake) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    FixAction action;
    action.type        = FixAction::Type::ADD_CMAKE_FIND_PACKAGE;
    action.target      = "OpenSSL";
    action.description = "Add find_package(OpenSSL)";

    auto result = app.applyAction(action);
    EXPECT_TRUE(result.success) << result.message;

    auto content = readCMake();
    EXPECT_NE(content.find("find_package(OpenSSL"), std::string::npos);
}

TEST_F(FixApplicatorTest, AddIncludeDir_AppendsToCMake) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    FixAction action;
    action.type        = FixAction::Type::ADD_INCLUDE_DIR;
    action.value       = "/usr/local/include";
    action.description = "Add include dir";

    auto result = app.applyAction(action);
    EXPECT_TRUE(result.success);
    EXPECT_NE(readCMake().find("include_directories"), std::string::npos);
}

TEST_F(FixApplicatorTest, AddLinkLibrary_AppendsToCMake) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    FixAction action;
    action.type        = FixAction::Type::ADD_LINK_LIBRARY;
    action.value       = "-lssl -lcrypto";
    action.description = "Link OpenSSL";

    auto result = app.applyAction(action);
    EXPECT_TRUE(result.success);
    EXPECT_NE(readCMake().find("link_libraries"), std::string::npos);
}

TEST_F(FixApplicatorTest, Rollback_RestoresOriginalContent) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    std::string original = readCMake();

    FixAction action;
    action.type        = FixAction::Type::ADD_CMAKE_FIND_PACKAGE;
    action.target      = "ZLIB";
    action.description = "Add find_package(ZLIB)";
    app.applyAction(action);

    // Confirm it was changed
    EXPECT_NE(readCMake(), original);

    // Rollback
    bool ok = app.rollback();
    EXPECT_TRUE(ok);
    EXPECT_EQ(readCMake(), original);
}

TEST_F(FixApplicatorTest, DryRun_DoesNotModifyFiles) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(true);

    std::string original = readCMake();

    FixAction action;
    action.type        = FixAction::Type::ADD_CMAKE_FIND_PACKAGE;
    action.target      = "Boost";
    action.description = "Add Boost";
    auto result = app.applyAction(action);

    // DryRun returns success but doesn't touch the file
    EXPECT_TRUE(result.success);
    EXPECT_EQ(readCMake(), original);
}

TEST_F(FixApplicatorTest, ApplyPlan_MultipleActions) {
    FixApplicator app(tmpDir.string());
    app.setDryRun(false);

    FixPlan plan = {
        {FixAction::Type::ADD_CMAKE_FIND_PACKAGE, "OpenSSL", "", "FindOpenSSL", 10},
        {FixAction::Type::ADD_LINK_LIBRARY, "OpenSSL", "-lssl -lcrypto", "Link OpenSSL", 30},
    };
    auto results = app.applyPlan(plan);
    ASSERT_EQ(results.size(), 2u);
    for (const auto& r : results) EXPECT_TRUE(r.success) << r.message;

    auto content = readCMake();
    EXPECT_NE(content.find("find_package(OpenSSL"), std::string::npos);
    EXPECT_NE(content.find("link_libraries("), std::string::npos);
}
