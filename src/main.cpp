#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "etch_machine.h"

int main() {
    EtchMachine machine;
    std::string line;
    std::mt19937 rng{ std::random_device{}() };
    std::uniform_real_distribution<double> pressureDist{ 0.0, 60.0 };
    double pressure = 0.0;

    std::cout << "Commands: start, sense, reset, quit\n";

    while (true) {
        std::cout << "[" << toString(machine.state()) << "] > ";
        if (!std::getline(std::cin, line)) break;
        if (line == "quit") break;

        if (line == "sense") {
            pressure = pressureDist(rng);
            std::cout << "Pressure: " << pressure << " mTorr\n";

            State before = machine.state();
            if (!machine.checkPressure(pressure)) {
                std::cout << "Over limit! " << toString(before) << " -> " << toString(machine.state()) << "\n";
            }
            continue;
        }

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

        const State before = machine.state();
        const bool blockedByInterlock =
            event == Event::Reset && before == State::Alarm && !isPressureSafe(pressure);

        bool accepted = false;
        if (event == Event::Reset) {
            accepted = machine.reset(pressure);
        }
        else {
            accepted = machine.handle(event);
        }

        if (accepted) {
            std::cout << toString(before) << " -> " << toString(machine.state()) << "\n";
        }
        else if (blockedByInterlock) {
            std::cout << "Interlock: pressure still " << pressure << " mTorr, reset refused\n";
        }
        else {
            std::cout << "Rejected: " << line << " in " << toString(before) << "\n";
        }
    }
    return 0;
}