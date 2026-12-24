cmake_minimum_required(VERSION 3.16)
project(EtchSimulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

# 核心邏輯做成 library，主程式和測試共用
add_library(etch_core src/state_machine.cpp src/etch_machine.cpp)
target_include_directories(etch_core PUBLIC include)

add_executable(etch_sim src/main.cpp)
find_package(Threads REQUIRED)
target_link_libraries(etch_sim PRIVATE etch_core Threads::Threads)

# 下載 GoogleTest，類似 Maven dependency
include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0
)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(etch_tests tests/state_machine_test.cpp)
target_link_libraries(etch_tests PRIVATE etch_core GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(etch_tests)