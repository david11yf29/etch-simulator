#pragma once
#include "state_machine.h"

constexpr double kMaxPressureMTorr = 50.0;

class EtchMachine {
public:
    bool handle(Event e);
    bool checkPressure(double mTorr);
    State state() const;
private:
    State state_ = State::Idle;
};