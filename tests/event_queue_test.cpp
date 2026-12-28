#include <gtest/gtest.h>
#include <chrono>
#include <optional>
#include <thread>
#include "event_queue.h"

TEST(EventQueueTest, PopsInFifoOrder) {
    EventQueue queue;
    queue.push(Event::Start);
    queue.push(Event::Fault);
    EXPECT_EQ(queue.pop(), Event::Start);
    EXPECT_EQ(queue.pop(), Event::Fault);
}

TEST(EventQueueTest, DrainsRemainingEventsAfterClose) {
    EventQueue queue;
    queue.push(Event::Start);
    queue.push(Event::Reset);
    queue.close();
    EXPECT_EQ(queue.pop(), Event::Start);
    EXPECT_EQ(queue.pop(), Event::Reset);
    EXPECT_EQ(queue.pop(), std::nullopt);
}

TEST(EventQueueTest, IgnoresPushAfterClose) {
    EventQueue queue;
    queue.close();
    queue.push(Event::Start);
    EXPECT_EQ(queue.pop(), std::nullopt);
}

TEST(EventQueueTest, PushWakesWaitingPop) {
    EventQueue queue;
    std::optional<Event> result;
    std::thread consumer([&] { result = queue.pop(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));  // 讓 consumer 先進入等待
    queue.push(Event::Start);
    consumer.join();
    EXPECT_EQ(result, Event::Start);
}

TEST(EventQueueTest, CloseWakesWaitingPop) {
    EventQueue queue;
    std::optional<Event> result = Event::Start;
    std::thread consumer([&] { result = queue.pop(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    queue.close();
    consumer.join();
    EXPECT_EQ(result, std::nullopt);
}

TEST(EventQueueTest, TwoProducersLoseNoEvents) {
    constexpr int kPerProducer = 1000;
    EventQueue queue;
    auto produce = [&] {
        for (int i = 0; i < kPerProducer; ++i) queue.push(Event::Start);
        };
    std::thread a(produce);
    std::thread b(produce);
    std::thread closer([&] {
        a.join();
        b.join();
        queue.close();
        });

    int count = 0;
    while (queue.pop()) ++count;
    closer.join();
    EXPECT_EQ(count, 2 * kPerProducer);
}