// The animation clocks (rate, carry, caps, wrap) on a clock of the test's, and event channels stepped over intervals.
#include "tests/anim_effects/support.h"

#include "sg/cCustomAnimTimer2.h"
#include "sg/cEventChannel.h"
#include "sg/cEventKey.h"

#include <string>

namespace golden {
namespace {

using namespace nGZSceneDBAnim;

// The timer reading the test's milliseconds in place of the stopwatch's.
class TestClock final : public nTSSG::cCustomAnimTimer2 {
public:
    uint32_t GetTime() override { return now; }
    int32_t Step(uint32_t milliseconds)
    {
        now += milliseconds;
        return Update();
    }
    uint32_t now = 0;
};

void TimerRate(Test &test)
{
    TestClock clock;
    clock.Start();
    test.Equal("one step", clock.Step(20), 20);
    clock.SetRate(0.5f);
    test.Equal("half rate", clock.Step(20), 30);
    clock.SetRate(2);
    test.Equal("double rate", clock.Step(20), 70);
    test.Equal("unscaled total", clock.mTotal, 60);
    clock.SetRate(0);
    test.Equal("paused", clock.Step(20), 70);
}

void TimerFraction(Test &test)
{
    TestClock clock;
    clock.Start();
    clock.SetRate(0.25f);
    test.Equal("a quarter of 1", clock.Step(1), 0);
    test.Equal("2", clock.Step(1), 0);
    test.Equal("3", clock.Step(1), 0);
    test.Equal("4 makes a tick", clock.Step(1), 1);
}

void TimerCarry(Test &test)
{
    TestClock clock;
    clock.Start();
    test.Equal("capped at the max step", clock.Step(100), 42);
    test.Equal("the rest carried", clock.mCarry, 58);
    test.Equal("the carry counts later", clock.Step(0), 84);
    test.Equal("and runs out", clock.Step(0), 100);
    test.Equal("nothing left", clock.Step(0), 100);
}

void TimerMaxDelta(Test &test)
{
    TestClock clock;
    clock.Start();
    clock.SetMaxStep(1000);
    test.Equal("a long stall is capped", clock.Step(5000), 200);
    clock.SetClamp(0);
    test.Equal("unclamped", clock.Step(5000), 5200);
}

void TimerStopReset(Test &test)
{
    TestClock clock;
    clock.Start();
    clock.Step(30);
    clock.Stop();
    test.True("stopped", !clock.IsRunning());
    test.Equal("no progress while stopped", clock.Step(30), 30);
    clock.Reset(500);
    test.Equal("reset ticks", clock.GetTicks(), 500);
    test.Equal("reset total", clock.GetTotal(), 500);
}

int32_t gWrapDelta, gWraps;
void __cdecl OnWrap(int32_t delta) { gWrapDelta = delta, ++gWraps; }

void TimerWrap(Test &test)
{
    TestClock clock;
    gWrapDelta = gWraps = 0;
    clock.AddCallback(reinterpret_cast<void *>(&OnWrap));
    test.Equal("callbacks", clock.CallbackCount(), 1u);
    clock.Reset(TestClock::kWrapTicks - 10);
    clock.Start();
    test.Equal("restarts at zero", clock.Step(20), 0);
    test.Equal("told once", gWraps, 1);
    test.Equal("with minus the ticks", gWrapDelta, -(TestClock::kWrapTicks + 10));
    test.True("still running", clock.IsRunning());
}

struct Track {
    cIEventChannel *channel = cEventChannel::Create();
    Track() { channel->AsPersist()->AddRef(); }
    ~Track() { channel->AsPersist()->Release(); }
    void Add(float time, int32_t value, const char *text)
    {
        cIEventKey *const event = new cEventKey;
        event->AddRef();
        event->SetTime(time);
        event->SetValue(value);
        event->SetName(text);
        channel->PushBack(event);
        event->Release();
    }
    cIEventKey *At(uint32_t i) const { return static_cast<cIEventKey *>(channel->GetAt(i)); }
    // The values of the events in [from, to), in order, as a frame that moves over that time finds them.
    std::string Between(float from, float to) const
    {
        std::string found;
        for (uint32_t i = channel->FirstAtOrAfter(from, 0); i < channel->Count() && At(i)->GetTime() < to; ++i)
            found += std::to_string(At(i)->GetValue()) + " ";
        return found;
    }
    void Fill()
    {
        Add(30, 3, "kind=c\nn=30");
        Add(10, 1, "kind=a\nn=10");
        Add(20, 2, "kind=b\nn=20");
        Add(20, 4, "kind=b\nn=21");
        Add(0, 5, "kind=a\nn=0");
    }
};

void EventsKeptInTimeOrder(Test &test)
{
    Track track;
    track.Fill();
    test.Equal("count", track.channel->Count(), 5u);
    test.Equal("order, ties as added", track.Between(0, 1000), "5 1 2 4 3 ");
}

void EventSearches(Test &test)
{
    Track track;
    track.Fill();
    test.Equal("at or after 20", track.channel->FirstAtOrAfter(20, 0), 2u);
    test.Equal("after 20", track.channel->FirstAfter(20, 0), 4u);
    test.Equal("after the last", track.channel->FirstAfter(30, 0), 5u);
    test.Equal("before the first", track.channel->FirstAtOrAfter(-5, 0), 0u);
    test.Equal("value forwards", track.channel->FindValue(4, 0, false), 3);
    test.Equal("value absent", track.channel->FindValue(8, 0, false), -1);
}

void EventsSteppedOnce(Test &test)
{
    Track track;
    track.Fill();
    for (const int step : {1, 7, 10, 13, 40}) {
        std::string fired;
        for (int time = 0; time < 40; time += step) fired += track.Between(float(time), float(time + step));
        test.Equal("each event once with steps of " + std::to_string(step), fired, "5 1 2 4 3 ");
    }
    test.Equal("an empty interval", track.Between(11, 20), "");
}

void EventProperties(Test &test)
{
    Track track;
    track.Fill();
    test.Equal("by text", track.channel->FindValueText(2, "kind", "B", 0, false), 2);
    test.Equal("by number", track.channel->FindValueNumber(4, "n", 21, 0, false), 3);
    test.Equal("text absent", track.channel->FindValueText(2, "kind", "z", 0, false), -1);
    cRZString out;
    track.At(1)->GetProperty("n", out.AsInterface());
    test.Equal("property", std::string(out.mString.c_str()), "10");
}

void EventRemoval(Test &test)
{
    Track track;
    track.Fill();
    track.channel->RemoveAt(2);
    test.Equal("one removed", track.Between(0, 1000), "5 1 4 3 ");
    track.channel->EraseFrom(2);
    test.Equal("the tail erased", track.Between(0, 1000), "5 1 ");
    track.channel->Clear();
    test.Equal("cleared", track.channel->Count(), 0u);
}

} // namespace

Area TimerAndEventTests()
{
    return {"timers and events",
            {{"timer rate and pause", TimerRate},
             {"timer keeps the fraction", TimerFraction},
             {"timer carries time over the max step", TimerCarry},
             {"timer caps a stall", TimerMaxDelta},
             {"timer stop and reset", TimerStopReset},
             {"timer wrap", TimerWrap},
             {"events kept in time order", EventsKeptInTimeOrder},
             {"event searches", EventSearches},
             {"stepped intervals find each event once", EventsSteppedOnce},
             {"event properties", EventProperties},
             {"event removal", EventRemoval}}};
}

} // namespace golden
