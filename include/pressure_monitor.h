#pragma once
#include <atomic>
#include <memory>
#include "event_queue.h"
#include "pressure_sensor.h"

class PressureMonitor {
public:
    PressureMonitor(std::unique_ptr<PressureSensor> sensor, EventQueue &queue);
    void poll();
    double latest() const;
private:
    std::unique_ptr<PressureSensor> sensor_;
    EventQueue &queue_;
    std::atomic<double> latest_{ 0.0 };
};