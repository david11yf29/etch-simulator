#pragma once
#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>
#include "state_machine.h"

class EventQueue {
public:
    void push(Event e);
    std::optional<Event> pop();
    void close();
private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<Event> queue_;
    bool closed_ = false;
};