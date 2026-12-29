#pragma once
#include <random>

class PressureSensor {
public:
    virtual ~PressureSensor() = default;
    virtual double read() = 0;
};

class SimulatedSensor : public PressureSensor {
public:
    double read() override;
private:
    std::mt19937 rng_{ std::random_device{}() };
    std::uniform_real_distribution<double> dist_{ 0.0, 60.0 };
};
