#include "etch_machine.h"

bool EtchMachine::handle(Event e) {
    auto next = nextState(state_, e);
    if (!next) return false;

    state_ = *next;
    return true;
}

bool EtchMachine::checkPressure(double mTorr) {
    if (mTorr <= kMaxPressureMTorr) return true;

    handle(Event::Fault);
    return false;
}

State EtchMachine::state() const {
    return state_;
}