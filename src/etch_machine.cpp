#include "etch_machine.h"

bool isPressureSafe(double mTorr) {
    return mTorr <= kMaxPressureMTorr;
}

bool EtchMachine::handle(Event e) {
    auto next = nextState(state_, e);
    if (!next) return false;

    state_ = *next;
    return true;
}

bool EtchMachine::checkPressure(double mTorr) {
    if (isPressureSafe(mTorr)) return true;

    handle(Event::Fault);
    return false;
}

bool EtchMachine::reset(double mTorr) {
    if (!isPressureSafe(mTorr)) return false;
    return handle(Event::Reset);
}

State EtchMachine::state() const {
    return state_;
}