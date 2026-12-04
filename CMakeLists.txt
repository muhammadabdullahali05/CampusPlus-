cmake_minimum_required(VERSION 3.16)
project(CampusPulse LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

if(MSVC)
  add_compile_options(/utf-8 /bigobj /W3)
else()
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall>)
endif()

# SQLite (amalgamation, compiled as C)
add_library(sqlite3 STATIC third_party/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party)
target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=1 SQLITE_OMIT_LOAD_EXTENSION)

# Core: data structures + engine (no web server), shared by app and tests
add_library(campuspulse_core STATIC
  src/campus.cpp src/campus_data.cpp src/engine.cpp
  src/seed.cpp src/seed_data.cpp src/lab.cpp)
target_include_directories(campuspulse_core PUBLIC src third_party)
target_link_libraries(campuspulse_core PUBLIC sqlite3 Threads::Threads)

# Web server
add_executable(CampusPulse src/main.cpp)
target_compile_definitions(CampusPulse PRIVATE ASIO_STANDALONE)
target_link_libraries(CampusPulse PRIVATE campuspulse_core)
if(WIN32)
  target_link_libraries(CampusPulse PRIVATE ws2_32 mswsock)
  target_compile_definitions(CampusPulse PRIVATE _WIN32_WINNT=0x0A00)
  if(MINGW)
    target_link_options(CampusPulse PRIVATE -static)
  endif()
endif()

# Tests (GoogleTest): cmake -DCP_TESTS=ON
option(CP_TESTS "Build the GoogleTest suite" ON)
if(CP_TESTS)
  find_package(GTest QUIET)
  if(NOT GTest_FOUND AND EXISTS ${CMAKE_SOURCE_DIR}/third_party/googletest/CMakeLists.txt)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    add_subdirectory(third_party/googletest EXCLUDE_FROM_ALL)
    set(GTest_FOUND TRUE)
  endif()
  if(GTest_FOUND)
    enable_testing()
    add_executable(campuspulse_tests tests/test_dsa.cpp tests/test_engine.cpp)
    target_link_libraries(campuspulse_tests PRIVATE campuspulse_core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(campuspulse_tests)
  endif()
endif()
