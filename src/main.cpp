#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include "etch_machine.h"
#include "event_queue.h"

int main() {

    EventQueue queue;
    std::atomic<double> pressure{ 0.0 };
    std::atomic<bool> running{ true };

    std::mutex coutMutex;
    auto print = [&coutMutex](const std::string &text) {
        std::lock_guard<std::mutex> lock(coutMutex);
        std::cout << text << std::endl;
        };

    std::cout << "Commands: start, sense, reset, quit\n";

    std::thread control([&] {
        EtchMachine machine;

        while (const auto event = queue.pop()) {
            const State before = machine.state();

            if (*event == Event::Reset) {
                const double current = pressure.load();

                if (machine.reset(current)) {
                    print(toString(before) + " -> " + toString(machine.state()));
                }
                else if (before == State::Alarm && !isPressureSafe(current)) {
                    print("Interlock: pressure still " + std::to_string(current) + " mTorr, reset refused");
                }
                else {
                    print("Rejected: reset in " + toString(before));
                }
                continue;
            }

            const bool accepted = machine.handle(*event);
            if (accepted && machine.state() != before) {
                print(toString(before) + " -> " + toString(machine.state()));
            }
            else if (!accepted && *event == Event::Start) {
                print("Rejected: start in " + toString(before));
            }
        }
        });

    std::thread sensor([&] {
        std::mt19937 rng{ std::random_device{}() };
        std::uniform_real_distribution<double> pressureDist{ 0.0, 60.0 };

        while (running) {
            const double reading = pressureDist(rng);
            pressure = reading;
            queue.push(isPressureSafe(reading) ? Event::PressureReady : Event::Fault);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
        });

    std::string line;
    while (true) {
        if (!std::getline(std::cin, line)) break;
        if (line == "quit") break;

        if (line == "start") {
            queue.push(Event::Start);
        }
        else if (line == "reset") {
            queue.push(Event::Reset);
        }
        else if (line == "sense") {
            print("Pressure: " + std::to_string(pressure.load()) + " mTorr");
        }
        else {
            print("Unknown command: " + line);
        }
    }

    running = false;
    sensor.join();
    queue.close();
    control.join();
    return 0;
}