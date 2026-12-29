# Etch Simulator

[![CI](https://github.com/david11yf29/etch-simulator/actions/workflows/ci.yml/badge.svg)](https://github.com/david11yf29/etch-simulator/actions/workflows/ci.yml)

A multithreaded C++17 simulator of the control software in a semiconductor etch tool.
It models the tool as a state machine, monitors chamber pressure in the background,
and enters `Alarm` when the pressure exceeds 50 mTorr.

This is a learning project. The pressure readings are random numbers, not a physical model.

## Features

- **State machine**: invalid events are rejected and leave the state unchanged
- **Safety interlock**: `reset` is refused while the pressure is above the limit
- **Event queue**: only the control thread changes the machine state
- **Clean shutdown**: `quit` stops and joins every thread
- **Replaceable sensor**: random values at runtime, fixed values in tests
- **Thread-safe log file**: records the time, thread, state and event
- **CI**: builds and tests on Linux, with and without ThreadSanitizer

## Requirements

- A C++17 compiler (Clang or GCC) on macOS or Linux
- CMake 3.20 or later
- Git
- Internet access for the first build, which downloads GoogleTest

```bash
# macOS (requires Homebrew)
xcode-select --install
brew install cmake
```

```bash
# Ubuntu / Debian
sudo apt update && sudo apt install -y build-essential cmake git
```

## Build and run

```bash
git clone https://github.com/david11yf29/etch-simulator.git
cd etch-simulator
cmake -S . -B build
cmake --build build
./build/etch_sim
```

| Command | Action |
|---|---|
| `start` | Start pumping down (only from `Idle`) |
| `sense` | Show the latest pressure reading |
| `reset` | Leave `Alarm` if the pressure is safe |
| `quit` | Stop all threads and exit |

### Example session

Lines starting with `>` are typed by the user; the program does not print the `>`.
Your results will differ because the readings are random.

```text
Commands: start, sense, reset, quit
> start
Idle -> Pumping
Pumping -> Processing
Processing -> Alarm
> sense
Pressure: 51.015978 mTorr
> reset
Interlock: pressure still 51.015978 mTorr, reset refused
> quit
```

### Log file

Events are appended to `etch.log` in the current directory:

```text
time | thread | state | event
```

To see what led to an alarm:

```bash
grep -B 5 -- "-> Alarm" etch.log
```

## Tests

```bash
ctest --test-dir build --output-on-failure
```

Check for data races with ThreadSanitizer:

```bash
cmake -S . -B build-tsan -DCMAKE_CXX_FLAGS="-fsanitize=thread -g"
cmake --build build-tsan
ctest --test-dir build-tsan --output-on-failure
```

## Design

### State diagram

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Pumping: Start
    Pumping --> Processing: PressureReady
    Processing --> Idle: ProcessDone
    Idle --> Alarm: Fault
    Pumping --> Alarm: Fault
    Processing --> Alarm: Fault
    Alarm --> Idle: Reset [pressure ≤ 50 mTorr]
```

- `Fault` is accepted in every state. In `Alarm`, it keeps the machine in `Alarm`.
- Any event not shown is rejected.
- `ProcessDone` is implemented and tested, but the simulator does not send it yet.
  At runtime, `Processing` therefore ends only with a `Fault`.

### Thread architecture

```mermaid
flowchart LR
    K["Main thread<br/>keyboard input"] -->|"Start, Reset"| Q[["EventQueue"]]
    S["Sensor thread<br/>polls every 500 ms"] -->|"PressureReady, Fault"| Q
    Q -->|"pop()"| C["Control thread"]
    C -->|"handle(), reset()"| M["EtchMachine"]
    S -->|"writes"| P(["Latest pressure<br/>std::atomic"])
    P -->|"interlock check"| C
    P -->|"sense"| K
    K --> L[/"etch.log"/]
    C --> L
```

`EtchMachine` needs no lock because only the control thread uses it.

Shutdown order:

1. Wake the sensor thread, tell it to stop, and join it.
2. Close the queue. No new events are accepted.
3. The control thread handles the remaining events, exits, and is joined.

### Class diagram

```mermaid
classDiagram
    class EtchMachine {
        -State state_
        +handle(Event e) bool
        +checkPressure(double mTorr) bool
        +reset(double mTorr) bool
        +state() State
    }
    class EventQueue {
        -queue~Event~ queue_
        -bool closed_
        +push(Event e) void
        +pop() optional~Event~
        +close() void
    }
    class PressureMonitor {
        -atomic~double~ latest_
        +poll() void
        +latest() double
    }
    class PressureSensor {
        <<abstract>>
        +read()* double
    }
    class SimulatedSensor {
        +read() double
    }
    class FixedSensor {
        <<test only>>
        +read() double
    }
    class Logger {
        -ofstream file_
        +log(thread, state, event) void
    }
    class State {
        <<enumeration>>
        Idle
        Pumping
        Processing
        Alarm
    }
    class Event {
        <<enumeration>>
        Start
        PressureReady
        ProcessDone
        Fault
        Reset
    }

    PressureSensor <|-- SimulatedSensor
    PressureSensor <|-- FixedSensor
    PressureMonitor *-- PressureSensor : owns (unique_ptr)
    PressureMonitor --> EventQueue : pushes events
    EventQueue o-- Event
    EtchMachine --> State
    EtchMachine ..> Event
```

`main()` creates these objects and connects them. `Logger` is used directly by `main()`.

## Project structure

```text
include/              Headers
src/                  Core logic and main program
tests/                GoogleTest unit tests
.github/workflows/    CI configuration
steps.md              Development notes (Chinese)
```