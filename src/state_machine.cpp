#include "state_machine.h"

// 根據目前狀態 s 和發生的事件 e，算出下一個狀態。
// 合法的轉換：回傳新狀態；不合法的轉換：回傳 std::nullopt（空值）。
std::optional<State> nextState(State s, Event e) {
    // 安全規則：不管目前是什麼狀態，一故障就進入 Alarm
    if (e == Event::Fault) return State::Alarm;

    // 其他事件：依目前狀態決定能否轉換
    switch (s) {
        case State::Idle:
            // 待機時只接受 Start，開始抽真空
            if (e == Event::Start) return State::Pumping;
            break;  // 其他事件不合法，離開 switch
        case State::Pumping:
            if (e == Event::PressureReady) return State::Processing;
            break;
        case State::Processing:
            if (e == Event::ProcessDone) return State::Idle;
            break;
        case State::Alarm:
            if (e == Event::Reset) return State::Idle;
            break;
    }

    // 走到這裡代表沒有符合任何規則，拒絕這次轉換
    return std::nullopt;
}

std::string toString(State s) {
    switch (s) {
        case State::Idle: return "Idle";
        case State::Pumping: return "Pumping";
        case State::Processing: return "Processing";
        case State::Alarm: return "Alarm";
    }
    return "Unknown";
}

std::string toString(Event e) {
    switch (e) {
        case Event::Start: return "Start";
        case Event::PressureReady: return "PressureReady";
        case Event::ProcessDone: return "ProcessDone";
        case Event::Fault: return "Fault";
        case Event::Reset: return "Reset";
    }
    return "Unknown";
}
