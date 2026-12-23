#include "etch_machine.h"

bool EtchMachine::handle(Event e) {
    auto next = nextState(state_, e);
    if (!next) return false;

    state_ = *next;
    return true;
}

State EtchMachine::state() const {
    return state_;
}