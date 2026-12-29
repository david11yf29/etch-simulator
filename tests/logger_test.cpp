#include <gtest/gtest.h>
#include <cstdio>
#include <fstream>
#include <chrono>
#include <regex>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>
#include "logger.h"

static_assert(!std::is_copy_constructible_v<Logger>);
static_assert(!std::is_copy_assignable_v<Logger>);

// 每個測試用自己的檔案，並先刪除上次留下的內容
std::string freshLogPath(const std::string &name) {
    const std::string path = testing::TempDir() + name;
    std::remove(path.c_str());
    return path;
}

std::vector<std::string> readLines(const std::string &path) {
    std::ifstream in(path);
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

TEST(LoggerTest, WritesFixedFormat) {
    const std::string path = freshLogPath("logger_format.log");
    {
        Logger logger(path);
        logger.log("control", "Pumping -> Alarm", "Fault");
    }  // 離開 scope，自動關檔

    const auto lines = readLines(path);
    ASSERT_EQ(lines.size(), 1u);
    const std::regex format(R"(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3} \| control \| Pumping -> Alarm \| Fault)");
    EXPECT_TRUE(std::regex_match(lines[0], format)) << lines[0];
}

TEST(LoggerTest, KeepsPreviousLogs) {
    const std::string path = freshLogPath("logger_append.log");
    { Logger logger(path); logger.log("control", "Idle", "Start"); }
    { Logger logger(path); logger.log("control", "Idle", "Reset"); }
    EXPECT_EQ(readLines(path).size(), 2u);
}

TEST(LoggerTest, ConcurrentWritesKeepLinesIntact) {
    constexpr int kPerThread = 500;
    const std::string path = freshLogPath("logger_threads.log");
    {
        Logger logger(path);
        auto write = [&](const std::string &name) {
            for (int i = 0; i < kPerThread; ++i) logger.log(name, "Idle", "Start");
            };
        std::thread a(write, "a");
        std::thread b(write, "b");
        a.join();
        b.join();
    }

    const auto lines = readLines(path);
    ASSERT_EQ(lines.size(), 2u * kPerThread);
    const std::regex format(R"([\d-]+ [\d:.]+ \| [ab] \| Idle \| Start)");
    for (const auto &line : lines) EXPECT_TRUE(std::regex_match(line, format)) << line;
}

TEST(LoggerTest, ThrowsWhenFileCannotOpen) {
    EXPECT_THROW(Logger("/no/such/dir/etch.log"), std::runtime_error);
}

TEST(LoggerTest, TimestampsNeverGoBackwards) {
    const std::string path = freshLogPath("logger_time.log");
    {
        Logger logger(path);
        for (int i = 0; i < 20; ++i) {
            logger.log("control", "Idle", "Start");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    const auto lines = readLines(path);
    ASSERT_EQ(lines.size(), 20u);
    for (std::size_t i = 1; i < lines.size(); ++i) {
        // 前 23 個字元是時間，格式固定，可以直接比較字串
        EXPECT_LE(lines[i - 1].substr(0, 23), lines[i].substr(0, 23));
    }
}