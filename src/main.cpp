#include <iostream>
#include "etch_machine.h"

int main() {
    EtchMachine machine;
    State before = machine.state();
    if (machine.handle(Event::Start)) {
        std::cout << toString(before) << " -> " << toString(machine.state()) << "\n";
    }
    return 0;
}