#include "logger.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <stdexcept>

Logger::Logger(const std::string &path) : file_(path, std::ios::app) {
    if (!file_) throw std::runtime_error("Cannot open log file: " + path);
}

void Logger::log(const std::string &thread, const std::string &state, const std::string &event) {
    std::lock_guard<std::mutex> lock(mutex_);

    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count() % 1000;
    std::tm local{};
    localtime_r(&seconds, &local);

    file_ << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '.' << std::setfill('0') << std::setw(3) << ms << " | " << thread << " | " << state << " | " << event << std::endl;
}