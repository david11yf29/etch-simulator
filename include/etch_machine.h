#pragma once
#include "state_machine.h"

constexpr double kMaxPressureMTorr = 50.0;

bool isPressureSafe(double mTorr);

class EtchMachine {
public:
    bool handle(Event e);
    bool checkPressure(double mTorr);
    bool reset(double mTorr);
    State state() const;
private:
    State state_ = State::Idle;
};