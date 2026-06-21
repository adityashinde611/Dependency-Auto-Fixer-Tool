cmake_minimum_required(VERSION 3.16)
project(DepFixer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build type
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -DDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")

# Options
option(BUILD_TESTS "Build unit tests" ON)
option(ENABLE_SANITIZERS "Enable AddressSanitizer" OFF)

if(ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined)
  add_link_options(-fsanitize=address,undefined)
endif()

# Compiler warnings
add_compile_options(-Wall -Wextra -Wpedantic -Wshadow -Wno-unused-parameter)

# Include cmake modules
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

# Find required packages
find_package(Threads REQUIRED)

# Include dirs
include_directories(include)

# Collect sources
file(GLOB_RECURSE LIB_SOURCES src/*.cpp)
list(FILTER LIB_SOURCES EXCLUDE REGEX ".*main\\.cpp$")

# Core library (reusable by tests and CLI)
add_library(dep_fixer_lib STATIC ${LIB_SOURCES})
target_include_directories(dep_fixer_lib PUBLIC include)
target_link_libraries(dep_fixer_lib PUBLIC Threads::Threads)

# Main executable
add_executable(dep_fixer src/main.cpp)
target_link_libraries(dep_fixer PRIVATE dep_fixer_lib)

# Install rules
install(TARGETS dep_fixer DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)

# Tests
if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# Summary
message(STATUS "")
message(STATUS "DepFixer ${PROJECT_VERSION}")
message(STATUS "  Build type : ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard: C++${CMAKE_CXX_STANDARD}")
message(STATUS "  Tests      : ${BUILD_TESTS}")
message(STATUS "  Sanitizers : ${ENABLE_SANITIZERS}")
message(STATUS "")
