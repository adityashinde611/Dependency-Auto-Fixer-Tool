#include <gtest/gtest.h>
#include "dep_fixer/error_parser.hpp"

using namespace dep_fixer;

class ErrorParserTest : public ::testing::Test {
protected:
    ErrorParser parser;
};

TEST_F(ErrorParserTest, ParsesMissingHeader_GCC) {
    auto err = parser.parseLine("foo.cpp:3:10: fatal error: 'openssl/ssl.h' file not found");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::MISSING_HEADER);
    EXPECT_EQ(err->symbol, "openssl/ssl.h");
}

TEST_F(ErrorParserTest, ParsesMissingHeader_Clang) {
    auto err = parser.parseLine("fatal error: 'boost/filesystem.hpp' file not found");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::MISSING_HEADER);
    EXPECT_EQ(err->symbol, "boost/filesystem.hpp");
}

TEST_F(ErrorParserTest, ParsesMissingLibrary_LinkerFlag) {
    auto err = parser.parseLine("/usr/bin/ld: cannot find -lssl");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::MISSING_LIBRARY);
    EXPECT_EQ(err->symbol, "-lssl");
}

TEST_F(ErrorParserTest, ParsesMissingLibrary_macOS) {
    auto err = parser.parseLine("ld: library not found for -lcurl");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::MISSING_LIBRARY);
    EXPECT_EQ(err->symbol, "-lcurl");
}

TEST_F(ErrorParserTest, ParsesUndefinedReference) {
    auto err = parser.parseLine(
        "foo.cpp:(.text+0x12): undefined reference to `SSL_connect'");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::UNDEFINED_REFERENCE);
    EXPECT_EQ(err->symbol, "SSL_connect");
}

TEST_F(ErrorParserTest, ParsesMissingCMakePackage) {
    auto err = parser.parseLine(
        "CMake Error: Could not find a package configuration file provided by \"OpenCV\"");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind,   ErrorKind::MISSING_PKG);
    EXPECT_EQ(err->symbol, "OpenCV");
}

TEST_F(ErrorParserTest, ParsesPkgConfigNotFound) {
    auto err = parser.parseLine("Package 'libssl' not found");
    ASSERT_TRUE(err.has_value());
    EXPECT_EQ(err->kind, ErrorKind::MISSING_PKG);
}

TEST_F(ErrorParserTest, IgnoresNonErrorLines) {
    EXPECT_FALSE(parser.parseLine("-- Configuring done").has_value());
    EXPECT_FALSE(parser.parseLine("[100%] Built target myapp").has_value());
    EXPECT_FALSE(parser.parseLine("").has_value());
}

TEST_F(ErrorParserTest, ParseBlockDeduplicates) {
    const std::string output =
        "/usr/bin/ld: cannot find -lssl\n"
        "/usr/bin/ld: cannot find -lssl\n"   // duplicate
        "/usr/bin/ld: cannot find -lcurl\n";
    auto errors = parser.parse(output);
    EXPECT_EQ(errors.size(), 2u);
}

TEST_F(ErrorParserTest, ParseBlockMultipleKinds) {
    const std::string output =
        "fatal error: 'zlib.h' file not found\n"
        "/usr/bin/ld: cannot find -lssl\n"
        "undefined reference to `sqlite3_open'\n";
    auto errors = parser.parse(output);
    EXPECT_EQ(errors.size(), 3u);
}
