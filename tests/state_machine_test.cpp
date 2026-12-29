#include <gtest/gtest.h>
#include "state_machine.h"
#include "etch_machine.h"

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

TEST(EtchMachineTest, StartsInIdle) {
    EtchMachine machine;
    EXPECT_EQ(machine.state(), State::Idle);
}

TEST(EtchMachineTest, ValidEventChangesState) {
    EtchMachine machine;
    EXPECT_TRUE(machine.handle(Event::Start));
    EXPECT_EQ(machine.state(), State::Pumping);
}

TEST(EtchMachineTest, InvalidEventKeepsState) {
    EtchMachine machine;
    EXPECT_FALSE(machine.handle(Event::ProcessDone));
    EXPECT_EQ(machine.state(), State::Idle);
}

TEST(EtchMachineTest, FullCycleReturnsToIdle) {
    EtchMachine machine;
    EXPECT_TRUE(machine.handle(Event::Start));
    EXPECT_TRUE(machine.handle(Event::PressureReady));
    EXPECT_TRUE(machine.handle(Event::ProcessDone));
    EXPECT_EQ(machine.state(), State::Idle);
}

TEST(PressureTest, NormalPressureKeepsState) {
    EtchMachine machine;
    machine.handle(Event::Start);
    EXPECT_TRUE(machine.checkPressure(30.0));
    EXPECT_EQ(machine.state(), State::Pumping);
}

TEST(PressureTest, ExactLimitIsStillOk) {
    EtchMachine machine;
    machine.handle(Event::Start);
    EXPECT_TRUE(machine.checkPressure(50.0));
    EXPECT_EQ(machine.state(), State::Pumping);
}

TEST(PressureTest, OverLimitGoesToAlarm) {
    EtchMachine machine;
    machine.handle(Event::Start);
    EXPECT_FALSE(machine.checkPressure(50.1));
    EXPECT_EQ(machine.state(), State::Alarm);
}

TEST(InterlockTest, PressureSafetyLimit) {
    EXPECT_TRUE(isPressureSafe(50.0));
    EXPECT_FALSE(isPressureSafe(50.1));
}

TEST(InterlockTest, ResetAllowedWhenPressureNormal) {
    EtchMachine machine;
    machine.handle(Event::Fault);
    EXPECT_TRUE(machine.reset(30.0));
    EXPECT_EQ(machine.state(), State::Idle);
}

TEST(InterlockTest, ResetRefusedWhenPressureTooHigh) {
    EtchMachine machine;
    machine.handle(Event::Fault);
    EXPECT_FALSE(machine.reset(50.1));
    EXPECT_EQ(machine.state(), State::Alarm);
}

TEST(ToStringTest, ReturnsEventName) {
    EXPECT_EQ(toString(Event::Start), "Start");
    EXPECT_EQ(toString(Event::PressureReady), "PressureReady");
    EXPECT_EQ(toString(Event::ProcessDone), "ProcessDone");
    EXPECT_EQ(toString(Event::Fault), "Fault");
    EXPECT_EQ(toString(Event::Reset), "Reset");
}