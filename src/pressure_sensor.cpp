#include "pressure_sensor.h"

double SimulatedSensor::read() {
    return dist_(rng_);
}