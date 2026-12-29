#include <chrono>
#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "etch_machine.h"
#include "event_queue.h"
#include "pressure_monitor.h"
#include "pressure_sensor.h"

int main() {

    EventQueue queue;
    PressureMonitor monitor(std::make_unique<SimulatedSensor>(), queue);

    std::mutex stopMutex;
    std::condition_variable stopCv;
    bool stopRequested = false;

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
                const double current = monitor.latest();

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
        while (true) {
            monitor.poll();

            std::unique_lock<std::mutex> lock(stopMutex);
            const bool stopping = stopCv.wait_for(lock, std::chrono::milliseconds(500),
                [&] { return stopRequested;});

            if (stopping) break;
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
            print("Pressure: " + std::to_string(monitor.latest()) + " mTorr");
        }
        else {
            print("Unknown command: " + line);
        }
    }

    {
        std::lock_guard<std::mutex> lock(stopMutex);
        stopRequested = true;
    }

    stopCv.notify_one();
    sensor.join();

    queue.close();

    control.join();
    return 0;
}