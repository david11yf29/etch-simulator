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
#include "logger.h"

int main() {
    Logger logger("etch.log");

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
            const double current = monitor.latest();

            if (*event == Event::Reset) machine.reset(current);
            else machine.handle(*event);

            const State after = machine.state();
            const bool changed = after != before;
            const std::string states = changed ? toString(before) + " -> " + toString(after) : toString(before);
            logger.log("control", states, toString(*event));

            if (changed) {
                print(states);
            }
            else if (*event == Event::Start) {
                print("Rejected: start in " + toString(before));
            }
            else if (*event == Event::Reset) {
                if (before == State::Alarm && !isPressureSafe(current)) {
                    print("Interlock: pressure still " + std::to_string(current) + " mTorr, reset refused");
                }
                else {
                    print("Rejected: reset in " + toString(before));
                }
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
        logger.log("keyboard", "-", line);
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