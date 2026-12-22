#include "state_machine.h"

std::optional<State> nextState(State s, Event e) {
    if (e == Event::Fault) return State::Alarm;

    switch (s) {
        case State::Idle:
            if (e == Event::Start) return State::Pumping;
            break;
        default:
            break;
    }
    return std::nullopt;
}