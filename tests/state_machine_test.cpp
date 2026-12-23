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

TEST(StateMachineTest, PumpingPressureReadyGoesToProcessing) {
    EXPECT_EQ(nextState(State::Pumping, Event::PressureReady), State::Processing);
}

TEST(StateMachineTest, ProcessingProcessDoneGoesToIdle) {
    EXPECT_EQ(nextState(State::Processing, Event::ProcessDone), State::Idle);
}

TEST(StateMachineTest, AlarmResetGoesToIdle) {
    EXPECT_EQ(nextState(State::Alarm, Event::Reset), State::Idle);
}

TEST(ToStringTest, ReturnsStateName) {
    EXPECT_EQ(toString(State::Idle), "Idle");
    EXPECT_EQ(toString(State::Pumping), "Pumping");
    EXPECT_EQ(toString(State::Processing), "Processing");
    EXPECT_EQ(toString(State::Alarm), "Alarm");
}