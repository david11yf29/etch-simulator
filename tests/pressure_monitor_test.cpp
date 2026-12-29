#include <gtest/gtest.h>
#include <memory>
#include "etch_machine.h"
#include "event_queue.h"
#include "pressure_monitor.h"

// 測試用：每次都回傳同一個數值
class FixedSensor : public PressureSensor {
public:
    explicit FixedSensor(double value) : value_(value) {}
    double read() override { return value_; }
private:
    double value_;
};

TEST(PressureMonitorTest, SafePressureSendsPressureReady) {
    EventQueue queue;
    PressureMonitor monitor(std::make_unique<FixedSensor>(50.0), queue);
    monitor.poll();
    queue.close();
    EXPECT_EQ(queue.pop(), Event::PressureReady);
    EXPECT_DOUBLE_EQ(monitor.latest(), 50.0);
}

TEST(PressureMonitorTest, HighPressureSendsFault) {
    EventQueue queue;
    PressureMonitor monitor(std::make_unique<FixedSensor>(50.1), queue);
    monitor.poll();
    queue.close();
    EXPECT_EQ(queue.pop(), Event::Fault);
    EXPECT_DOUBLE_EQ(monitor.latest(), 50.1);
}

TEST(PressureMonitorTest, HighPressureDrivesMachineToAlarm) {
    EventQueue queue;
    PressureMonitor monitor(std::make_unique<FixedSensor>(55.0), queue);
    EtchMachine machine;
    machine.handle(Event::Start);

    monitor.poll();
    queue.close();
    while (const auto event = queue.pop()) machine.handle(*event);

    EXPECT_EQ(machine.state(), State::Alarm);
    EXPECT_FALSE(machine.reset(monitor.latest()));  // 壓力仍超標，interlock 拒絕
}