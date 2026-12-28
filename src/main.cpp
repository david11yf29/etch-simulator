#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "etch_machine.h"

int main() {
    std::mutex mutex;
    EtchMachine machine;
    double pressure = 0.0;
    std::atomic<bool> running{ true };

    std::cout << "Commands: start, sense, reset, quit\n";

    std::thread sensor([&] {
        std::mt19937 rng{ std::random_device{}() };
        std::uniform_real_distribution<double> pressureDist{ 0.0, 60.0 };

        while (running) {
            const double reading = pressureDist(rng);
            {
                std::lock_guard<std::mutex> lock(mutex);
                pressure = reading;

                const State before = machine.state();
                if (!machine.checkPressure(pressure) && before != State::Alarm) {
                    std::cout << "\nOver limit! " << pressure << " mTorr, " << toString(before) << " -> " << toString(machine.state()) << "\n[" << toString(machine.state()) << "] > " << std::flush;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }}
    );

    std::string line;
    while (true) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            std::cout << "[" << toString(machine.state()) << "] > " << std::flush;
        }

        if (!std::getline(std::cin, line)) break;
        if (line == "quit") break;

        std::lock_guard<std::mutex> lock(mutex);

        if (line == "sense") {
            std::cout << "Pressure: " << pressure << " mTorr\n";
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
    running = false;
    sensor.join();
    return 0;
}