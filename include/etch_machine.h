#pragma once
#include "state_machine.h"

class EtchMachine {
public:
    bool handle(Event e);
    State state() const;
private:
    State state_ = State::Idle;
};