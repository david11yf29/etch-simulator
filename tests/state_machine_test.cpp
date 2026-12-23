#include <gtest/gtest.h>
#include "state_machine.h"

TEST(StateMachineTest, IdleStartGoesToPumping) {
    EXPECT_EQ(nextState(State::Idle, Event::Start), State::Pumping);
}

TEST(StateMachineTest, IdleRejectsProcessDone) {
    EXPECT_EQ(nextState(State::Idle, Event::ProcessDone), std::nullopt);
}

TEST(StateMachineTest, FaultGoesToAlarm) {
    EXPECT_EQ(nextState(State::Idle, Event::Fault), State::Alarm);
}