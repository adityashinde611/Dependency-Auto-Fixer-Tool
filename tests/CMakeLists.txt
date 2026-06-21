cmake_minimum_required(VERSION 3.16)

# Try to find GTest; if absent, fetch it
find_package(GTest QUIET)

if(NOT GTest_FOUND)
  message(STATUS "GTest not found — fetching via FetchContent")
  include(FetchContent)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
endif()

# Test sources
set(TEST_SOURCES
    test_error_parser.cpp
    test_dependency_resolver.cpp
    test_fix_applicator.cpp
    test_engine_integration.cpp
)

add_executable(dep_fixer_tests ${TEST_SOURCES})
target_link_libraries(dep_fixer_tests
    PRIVATE
        dep_fixer_lib
        GTest::gtest
        GTest::gtest_main
)
target_include_directories(dep_fixer_tests PRIVATE ${CMAKE_SOURCE_DIR}/include)

include(GoogleTest)
gtest_discover_tests(dep_fixer_tests)
