#include "pressure_monitor.h"
#include <utility>
#include "etch_machine.h"

PressureMonitor::PressureMonitor(std::unique_ptr<PressureSensor> sensor, EventQueue &queue) : sensor_(std::move(sensor)), queue_(queue) {}

void PressureMonitor::poll() {
    const double reading = sensor_->read();
    latest_ = reading;
    queue_.push(isPressureSafe(reading) ? Event::PressureReady : Event::Fault);
}

double PressureMonitor::latest() const {
    return latest_.load();
}

