cmake_minimum_required(VERSION 3.20)
project(sift VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SIFT_ENABLE_ASAN "Build with AddressSanitizer" OFF)
option(SIFT_ENABLE_TSAN "Build with ThreadSanitizer" OFF)
option(SIFT_BUILD_TESTS "Build unit tests" ON)
option(SIFT_BUILD_BENCH "Build benchmarks" ON)

find_package(SQLite3 REQUIRED)
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json 3.2.0 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(POPPLER_CPP REQUIRED IMPORTED_TARGET poppler-cpp)

add_library(sift_lib
  src/hash.cpp
  src/ignore.cpp
  src/scanner.cpp
  src/change_detection.cpp
  src/extract.cpp
  src/chunk.cpp
  src/database.cpp
  src/embedder.cpp
  src/pipeline.cpp
  src/search.cpp
  src/ranking.cpp
  src/watcher.cpp
  src/server.cpp
  src/config.cpp
  src/service.cpp
)

target_include_directories(sift_lib
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_link_libraries(sift_lib
  PUBLIC
    SQLite::SQLite3
    CURL::libcurl
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
    PkgConfig::POPPLER_CPP
    pthread
)

target_compile_options(sift_lib PRIVATE
  -Wall -Wextra -Wpedantic
  $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address -fno-omit-frame-pointer>
  $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread -fno-omit-frame-pointer>
)

target_link_options(sift_lib PRIVATE
  $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address>
  $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread>
)

add_executable(sift src/main.cpp)
target_link_libraries(sift PRIVATE sift_lib)
target_compile_options(sift PRIVATE
  $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address -fno-omit-frame-pointer>
  $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread -fno-omit-frame-pointer>
)
target_link_options(sift PRIVATE
  $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address>
  $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread>
)

if(SIFT_BUILD_BENCH)
  add_executable(sift_bench bench/bench_main.cpp)
  target_link_libraries(sift_bench PRIVATE sift_lib)
endif()

if(SIFT_BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  enable_testing()
  add_executable(sift_tests
    tests/test_bounded_queue.cpp
    tests/test_thread_pool.cpp
    tests/test_change_detection.cpp
    tests/test_ranking.cpp
    tests/test_chunk.cpp
    tests/test_ignore.cpp
    tests/test_hash.cpp
    tests/test_search_rrf.cpp
  )
  target_link_libraries(sift_tests PRIVATE sift_lib GTest::gtest_main)
  target_compile_options(sift_tests PRIVATE
    $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address -fno-omit-frame-pointer>
    $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread -fno-omit-frame-pointer>
  )
  target_link_options(sift_tests PRIVATE
    $<$<BOOL:${SIFT_ENABLE_ASAN}>:-fsanitize=address>
    $<$<BOOL:${SIFT_ENABLE_TSAN}>:-fsanitize=thread>
  )
  include(GoogleTest)
  gtest_discover_tests(sift_tests)
endif()

install(TARGETS sift RUNTIME DESTINATION bin)
