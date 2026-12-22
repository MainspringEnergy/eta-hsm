// eta/hsm/EventBucket.hpp

#pragma once

#include <algorithm>
#include <deque>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace eta_hsm {
namespace utils {

/// Travels with the event of an expired timer, so that the event can still be cancelled while it waits in a bucket.
/// The timer bank shares a counter with its tickets.  Changing the counter cancels all tickets issued before.
class TimerTicket {
public:
    /// The ticket of an event that does not come from a timer, which is never cancelled
    TimerTicket() = default;

    explicit TimerTicket(std::shared_ptr<const unsigned> counter) : mCounter{std::move(counter)}, mIssuedAt{*mCounter}
    {}

    bool cancelled() const { return mCounter && *mCounter != mIssuedAt; }

private:
    std::shared_ptr<const unsigned> mCounter{};
    unsigned mIssuedAt{0};
};

/// A bucket for carrying events around with a very simple interface
template <typename Event>
class EventBucket {
public:
    /// All that is exposed publicly is the ability to add events
    virtual void addEvent(Event evt) = 0;

    /// Add the event of an expired timer.  A bucket that overrides this must not hand out the event once its ticket is
    /// cancelled.  A bucket that does not override it treats the event like any other.
    virtual void addTimerEvent(Event evt, const TimerTicket& /*ticket*/) { addEvent(evt); }

protected:
private:
};

/// We are free to implement lots of different types of EventBuckets that implement the interface declared above.
/// This particular example stores events (privately) in a container capable of preserving order, but it is up to
/// the user whether or not to assign any particular meaning to this order.
template <typename Event>
class OrderedEventBucket : public EventBucket<Event> {
public:
    /// Implement the addEvent interface declared in EventBucket
    void addEvent(Event evt) override { mStorage.push_back({evt, {}}); }

    /// Implement the addTimerEvent interface declared in EventBucket
    void addTimerEvent(Event evt, const TimerTicket& ticket) override { mStorage.push_back({evt, ticket}); }

    /// Empty the bucket
    void clear() { mStorage.clear(); }

    /// Is the bucket empty?
    bool empty()
    {
        dropCancelled();
        return mStorage.empty();
    }

    /// How many events are in the bucket?
    size_t size()
    {
        dropCancelled();
        return mStorage.size();
    }

    /// Simplified accessor that removes an utils from the bucket and returns it
    Event getEvent()
    {
        if (!empty())
        {
            Event evt = mStorage.front().event;  // make a local copy
            mStorage.pop_front();
            return evt;
        }
        else
        {
            return Event::eNone;  // assuming there is an eNone element
        }
    }

    /// Direct access to underlying dequeu
    Event front()
    {
        dropCancelled();
        return mStorage.front().event;
    }
    Event back()
    {
        dropCancelled();
        return mStorage.back().event;
    }

    /// Direct access to underlying dequeu
    void pop_front()
    {
        dropCancelled();
        mStorage.pop_front();
    }
    void pop_back()
    {
        dropCancelled();
        mStorage.pop_back();
    }

    // TODO: add iterator accessors to facility easy looping over the contents

protected:
private:
    struct Entry {
        Event event;
        TimerTicket ticket;
    };

    /// Remove the events of timers that were cleared after they expired
    void dropCancelled()
    {
        mStorage.erase(std::remove_if(mStorage.begin(), mStorage.end(),
                                      [](const Entry& entry) { return entry.ticket.cancelled(); }),
                       mStorage.end());
    }

    /// Private storage for events.  I am using a queue for now just because I can do this quickly.
    /// The whole point of this class is just to provide an interface behind which we can fiddle with implementations.
    std::deque<Entry> mStorage{};
};

/// We can also build a version of EventBucket that uses a prioritized queue under the hood
/// Note:  By default, a heap considers LARGER values to be higher priority, so the further
///        down the list of enums an utils shows up, the HIGHER priority it is.
///        We change this by giving std::greater<T> as the comparator so that events closer to
///        the top of the list have higher priority.
///        Event::eNone should be at the bottom of the list so that it has the lowest possible priority.
template <typename Event>
class PrioritizedEventBucket : public EventBucket<Event> {
public:
    /// Implement the addEvent interface declared in EventBucket
    void addEvent(Event evt) override { push({evt, {}}); }

    /// Implement the addTimerEvent interface declared in EventBucket
    void addTimerEvent(Event evt, const TimerTicket& ticket) override { push({evt, ticket}); }

    /// Empty the bucket
    void clear() { mStorage.clear(); }

    /// Is the bucket empty?
    bool empty()
    {
        dropCancelled();
        return mStorage.empty();
    }

    /// How many events are in the bucket?
    size_t size()
    {
        dropCancelled();
        return mStorage.size();
    }

    /// Simplified accessor that removes an utils from the bucket and returns it
    Event getEvent()
    {
        if (!empty())
        {
            Event evt = mStorage.front().event;  // make a local copy
            popTop();
            return evt;
        }
        else
        {
            return Event::eNone;  // assuming there is an eNone element
        }
    }

    /// Direct access to the event with the highest priority
    Event top()
    {
        if (empty())
        {
            return Event::eNone;  // pretend like there is always an eNone
        }
        return mStorage.front().event;
    }
    void pop()
    {
        dropCancelled();
        popTop();
    }

protected:
private:
    struct Entry {
        Event event;
        TimerTicket ticket;
        bool operator>(const Entry& rhs) const { return event > rhs.event; }
    };

    void push(const Entry& entry)
    {
        mStorage.push_back(entry);
        std::push_heap(mStorage.begin(), mStorage.end(), std::greater<Entry>());
    }

    void popTop()
    {
        std::pop_heap(mStorage.begin(), mStorage.end(), std::greater<Entry>());
        mStorage.pop_back();
    }

    /// Remove the events of timers that were cleared after they expired
    void dropCancelled()
    {
        auto end = std::remove_if(mStorage.begin(), mStorage.end(),
                                  [](const Entry& entry) { return entry.ticket.cancelled(); });
        if (end != mStorage.end())
        {
            mStorage.erase(end, mStorage.end());
            std::make_heap(mStorage.begin(), mStorage.end(), std::greater<Entry>());
        }
    }

    /// Private storage for events, sorted by priority as a heap.  This is what std::priority_queue does as well, but
    /// that one cannot remove an event from the middle. The whole point of this class is just to provide an interface
    /// behind which we can fiddle with implementations.
    std::vector<Entry> mStorage{};
};

}  // namespace utils
}  // namespace eta_hsm
