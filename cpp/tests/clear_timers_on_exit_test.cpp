// clear_timers_on_exit_test.cpp

#include <gtest/gtest.h>

#include <chrono>

#include "../Hsm.hpp"
#include "../utils/FakeClock.hpp"
#include "../utils/Timer.hpp"
#include "wise_enum/wise_enum.h"

// A machine that has to warm up for a minute each time it is switched on:  Off, On{Warming, Ready}
namespace eta_hsm {
namespace tests {

WISE_ENUM_CLASS((HeaterEvent, int32_t), eOn, eOff, eWarm, eNone)
WISE_ENUM_CLASS((HeaterState, int32_t), eTop, eOff, eOn, eWarming, eReady)

struct HeaterTraits {
    using Clock = utils::FakeClock;
    using Event = HeaterEvent;
    using StateEnum = HeaterState;
    static constexpr DefaultActions kDefaultActions = DefaultActions::eEntryExitOnly;
    static constexpr LogActions kLogActions = LogActions::eNothing;
    static constexpr bool kClearTimersOnExit = true;
};

class Heater : public StateMachine<Heater, HeaterTraits> {
public:
    using Input = EmptyType;
    using EventScheduler = utils::TimerBank<utils::TimerTraits<utils::FakeClock, HeaterEvent, HeaterState>>;

    Heater();

    EventScheduler& eventScheduler() { return mEventScheduler; }

    template <HeaterState state>
    void entry()
    {
        if constexpr (state == HeaterState::eWarming)
        {
            mEventScheduler.addTimer(HeaterEvent::eWarm, state, std::chrono::seconds(60));
        }
    }

    template <HeaterState state>
    void exit()
    {}

    void addEvent(HeaterEvent evt) { mEventBucket.addEvent(evt); }

    /// Check the timers, then dispatch one event
    void update(std::chrono::milliseconds sinceStart)
    {
        mEventScheduler.checkTimers(utils::FakeClock::time_point() + sinceStart, mEventBucket);
        if (!mEventBucket.empty())
        {
            dispatch(mEventBucket.getEvent());
        }
    }

private:
    utils::PrioritizedEventBucket<HeaterEvent> mEventBucket{};
    EventScheduler mEventScheduler{};
};

template <HeaterState kState>
using HeaterStateTraits = StateTraits<Heater, HeaterState, kState>;

using Top = TopState<HeaterStateTraits<HeaterState::eTop>>;
using Off = LeafState<HeaterStateTraits<HeaterState::eOff>, Top>;
using On = CompState<HeaterStateTraits<HeaterState::eOn>, Top>;
using Warming = LeafState<HeaterStateTraits<HeaterState::eWarming>, On>;
using Ready = LeafState<HeaterStateTraits<HeaterState::eReady>, On>;

}  // namespace tests

template <>
template <typename Current>
inline void tests::Top::handleEvent(tests::Heater&, const Current&, Event) const
{}

template <>
template <typename Current>
inline void tests::Off::handleEvent(tests::Heater& heater, const Current& current, Event event) const
{
    if (event == tests::HeaterEvent::eOn)
    {
        Transition<Current, ThisState, tests::On> t(heater);
        return;
    }
    return ParentState::handleEvent(heater, current, event);
}

template <>
template <typename Current>
inline void tests::On::handleEvent(tests::Heater& heater, const Current& current, Event event) const
{
    if (event == tests::HeaterEvent::eOff)
    {
        Transition<Current, ThisState, tests::Off> t(heater);
        return;
    }
    return ParentState::handleEvent(heater, current, event);
}

template <>
template <typename Current>
inline void tests::Warming::handleEvent(tests::Heater& heater, const Current& current, Event event) const
{
    if (event == tests::HeaterEvent::eWarm)
    {
        Transition<Current, ThisState, tests::Ready> t(heater);
        return;
    }
    return ParentState::handleEvent(heater, current, event);
}

template <>
inline void tests::On::init(tests::Heater& heater)
{
    Init<tests::Warming> i(heater);
}

template <>
inline void tests::Top::init(tests::Heater& heater)
{
    Init<tests::Off> i(heater);
}

namespace tests {

Heater::Heater() { Transition<Top, Top, Top> t(*this); }

using std::chrono::milliseconds;

TEST(ClearTimersOnExitTest, TimerEndsItsOwnVisit)
{
    Heater heater;
    heater.addEvent(HeaterEvent::eOn);
    heater.update(milliseconds(0));
    EXPECT_EQ(heater.identify(), HeaterState::eWarming);

    heater.update(milliseconds(60000));
    EXPECT_EQ(heater.identify(), HeaterState::eWarming);
    heater.update(milliseconds(60010));
    EXPECT_EQ(heater.identify(), HeaterState::eReady);
}

TEST(ClearTimersOnExitTest, ExpiredTimerDoesNotEndTheNextVisit)
{
    Heater heater;
    heater.addEvent(HeaterEvent::eOn);
    heater.update(milliseconds(0));

    // Switched off in the update in which the timer expires.  The event of the timer has to wait, since eOff has a
    // higher priority.
    heater.addEvent(HeaterEvent::eOff);
    heater.update(milliseconds(60010));
    EXPECT_EQ(heater.identify(), HeaterState::eOff);

    // Switched on again: it has to warm up for the whole minute
    heater.addEvent(HeaterEvent::eOn);
    heater.update(milliseconds(60020));
    EXPECT_EQ(heater.identify(), HeaterState::eWarming);
    heater.update(milliseconds(60030));
    EXPECT_EQ(heater.identify(), HeaterState::eWarming);
    heater.update(milliseconds(120020));
    EXPECT_EQ(heater.identify(), HeaterState::eWarming);
    heater.update(milliseconds(120030));
    EXPECT_EQ(heater.identify(), HeaterState::eReady);
}

}  // namespace tests
}  // namespace eta_hsm
