#pragma once
#include <fstream>
#include <mutex>
#include <string>

class Logger {
public:
    explicit Logger(const std::string &path);
    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    void log(const std::string &thread, const std::string &state, const std::string &event);
private:
    std::mutex mutex_;
    std::ofstream file_;
};