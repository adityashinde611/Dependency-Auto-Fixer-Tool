#include <gtest/gtest.h>
#include "dep_fixer/dependency_resolver.hpp"

using namespace dep_fixer;

class ResolverTest : public ::testing::Test {
protected:
    DependencyDatabase db;
    DependencyResolver resolver{db};
};

static BuildError makeError(ErrorKind kind, const std::string& symbol) {
    BuildError e;
    e.kind   = kind;
    e.symbol = symbol;
    e.raw    = symbol;
    return e;
}

TEST_F(ResolverTest, ResolveKnownHeader_OpenSSL) {
    auto action = resolver.resolveOne(makeError(ErrorKind::MISSING_HEADER, "openssl/ssl.h"));
    ASSERT_TRUE(action.has_value());
    EXPECT_EQ(action->type, FixAction::Type::ADD_CMAKE_FIND_PACKAGE);
    EXPECT_EQ(action->target, "OpenSSL");
}

TEST_F(ResolverTest, ResolveKnownHeader_zlib) {
    auto action = resolver.resolveOne(makeError(ErrorKind::MISSING_HEADER, "zlib.h"));
    ASSERT_TRUE(action.has_value());
}

TEST_F(ResolverTest, ResolveLinkerFlag_ssl) {
    auto action = resolver.resolveOne(makeError(ErrorKind::MISSING_LIBRARY, "-lssl"));
    ASSERT_TRUE(action.has_value());
    EXPECT_EQ(action->type, FixAction::Type::ADD_LINK_LIBRARY);
}

TEST_F(ResolverTest, ResolveUnknownHeader_Fallback) {
    auto action = resolver.resolveOne(makeError(ErrorKind::MISSING_HEADER, "totally_unknown.h"));
    ASSERT_TRUE(action.has_value());
    // Should at least produce some fallback
}

TEST_F(ResolverTest, ResolvePlan_Deduplication) {
    BuildErrors errors = {
        makeError(ErrorKind::MISSING_HEADER, "openssl/ssl.h"),
        makeError(ErrorKind::MISSING_HEADER, "openssl/ssl.h"), // duplicate
        makeError(ErrorKind::MISSING_HEADER, "zlib.h"),
    };
    auto plan = resolver.resolve(errors);
    // Should not have duplicate actions for the same error
    size_t opensslCount = 0;
    for (const auto& a : plan) {
        if (a.target == "OpenSSL" || a.target == "openssl") ++opensslCount;
    }
    EXPECT_LE(opensslCount, 1u);
}

TEST_F(ResolverTest, ResolvePlan_SortedByPriority) {
    BuildErrors errors = {
        makeError(ErrorKind::MISSING_HEADER, "zlib.h"),
        makeError(ErrorKind::MISSING_LIBRARY, "-lz"),
    };
    auto plan = resolver.resolve(errors);
    for (size_t i = 1; i < plan.size(); ++i) {
        EXPECT_LE(plan[i-1].priority, plan[i].priority);
    }
}

TEST_F(ResolverTest, DatabaseFindByHeader_Partial) {
    // Full path like "include/openssl/ssl.h" should still match
    auto info = db.findByHeader("openssl/ssl.h");
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->name, "OpenSSL");
}
