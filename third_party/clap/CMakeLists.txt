cmake_minimum_required(VERSION 3.16)
project(clap LANGUAGES C CXX)

# Header-only CLAP SDK.  This minimal project exists so clap-wrapper can
# resolve the SDK with add_subdirectory() and link the `clap` target.
add_library(clap INTERFACE)
target_include_directories(clap INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
