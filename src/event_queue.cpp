#include "event_queue.h"

void EventQueue::push(Event e) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) return;
        queue_.push(e);
    }
    cv_.notify_one();
}

std::optional<Event> EventQueue::pop() {
    std::unique_lock<std::mutex> lock(mutex_);

    cv_.wait(lock, [this] {return closed_ || !queue_.empty(); });

    if (queue_.empty()) return std::nullopt;

    const Event e = queue_.front();
    queue_.pop();
    return e;
}

void EventQueue::close() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    cv_.notify_all();
}