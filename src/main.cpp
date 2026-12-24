#include <iostream>
#include <string>
#include "etch_machine.h"

int main() {
    EtchMachine machine;
    std::string line;

    std::cout << "Commands: start, reset, quit\n";

    while (true) {
        std::cout << "[" << toString(machine.state()) << "] > ";
        if (!std::getline(std::cin, line)) break;
        if (line == "quit") break;

        Event event;
        if (line == "start") {
            event = Event::Start;
        }
        else if (line == "reset") {
            event = Event::Reset;
        }
        else {
            std::cout << "Unknown command: " << line << "\n";
            continue;
        }

        State before = machine.state();
        if (machine.handle(event)) {
            std::cout << toString(before) << " -> " << toString(machine.state()) << "\n";
        }
        else {
            std::cout << "Rejected: " << line << " in " << toString(before) << "\n";
        }
    }
    return 0;
}