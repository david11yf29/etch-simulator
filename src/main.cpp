#include <iostream>
#include "state_machine.h"

int main() {
    State current = State::Idle;
    auto next = nextState(current, Event::Start);
    if (next) {
        std::cout << toString(current) << " -> " << toString(*next) << "\n";
    }
    return 0;
}