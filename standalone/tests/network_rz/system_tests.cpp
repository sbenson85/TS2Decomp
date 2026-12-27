// Dates and times (the C runtime's zone is UTC unless a test sets another), the callback timer on a service of the
// test's own, the timer service's clamp, the in-memory registry, the command line and the UI script parser.
#include "areas.h"

#include "app/ReportText.h"
#include "gz/cGZRegistry.h"
#include "gz/cGZScriptTerp.h"
#include "gz/cGZTimerService.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

namespace golden {
namespace {

using appbase::cRZDate;
using appbase::cRZTime;

std::string Calendar(const cRZDate &date)
{
    uint32_t month, day, year;
    date.Decompose(&month, &day, &year);
    return std::to_string(year) + "-" + std::to_string(month) + "-" + std::to_string(day);
}

std::string Formatted(const cRZDate &date, int32_t format)
{
    cRZString out;
    date.Format(out.AsInterface(), format);
    return out.mString;
}

void CalendarRules(Test &t)
{
    t.Equal("2000 leaps", cRZDate::IsLeapYear(2000), 1u);
    t.Equal("1900 does not", cRZDate::IsLeapYear(1900), 0u);
    t.Equal("1996 leaps", cRZDate::IsLeapYear(1996), 1u);
    t.Equal("2001 does not", cRZDate::IsLeapYear(2001), 0u);
    t.Equal("leap day", cRZDate::IsValid(2, 29, 2004), 1u);
    t.Equal("no leap day", cRZDate::IsValid(2, 29, 2003), 0u);
    t.Equal("April has 30", cRZDate::IsValid(4, 31, 2004), 0u);
    t.Equal("month 13", cRZDate::IsValid(13, 1, 2004), 0u);
    t.Equal("day 0", cRZDate::IsValid(1, 0, 2004), 0u);
    // Julian day numbers as published: 1 January 2000 is 2451545.
    t.Equal("Julian day", cRZDate::ToJulianDay(1, 1, 2000), 2451545u);
    t.Equal("the next year", cRZDate::ToJulianDay(1, 1, 2001), 2451911u);
    t.Equal("invalid is 0", cRZDate::ToJulianDay(2, 30, 2000), 0u);
}

void CalendarFields(Test &t)
{
    const cRZDate date(12, 31, 1999);
    t.Equal("fields", Calendar(date), "1999-12-31");
    t.Equal("month", date.GetMonth(), 12u);
    t.Equal("day", date.GetDay(), 31u);
    t.Equal("year", date.GetYear(), 1999u);
    t.Equal("a Friday", date.GetWeekday(), 5u);
    t.Equal("a Saturday", cRZDate(1, 1, 2000).GetWeekday(), 6u);
    t.Equal("a Sunday", cRZDate(1, 2, 2000).GetWeekday(), 7u);
    t.Equal("the Sunday before", Calendar(date.GetPreviousWeekday(7)), "1999-12-26");
    t.Equal("the same weekday", Calendar(date.GetPreviousWeekday(5)), "1999-12-31");
    t.Equal("day of a year", Calendar(cRZDate(60, 2001)), "2001-3-1");
    t.Equal("in a leap year", Calendar(cRZDate(60, 2004)), "2004-2-29");
    t.Equal("from the epoch", cRZDate(0, 0).julianDay, cRZDate::kEpochDay);
    t.Equal("an invalid date", cRZDate(0, 0, 2000).julianDay, 0u);
}

void DateFormats(Test &t)
{
    const cRZDate date(3, 9, 2007);
    t.Equal("US", Formatted(date, 1), "3/9/2007");
    t.Equal("dots", Formatted(date, 3), "9.3.2007");
    t.Equal("dashes", Formatted(date, 7), "9-3-2007");
    t.Equal("year first, dots", Formatted(date, 9), "2007.3.9");
    t.Equal("year first, slashes", Formatted(date, 15), "2007/3/9");
    t.Equal("any other", Formatted(date, 2), "9/3/2007");
}

void TimesOfDay(Test &t)
{
    // In UTC: seconds since 1 January 1901, the day the game counts from.
    const cRZTime noon(cRZDate(1, 1, 2000), 12, 34, 56);
    t.Equal("seconds", noon.seconds, 3124182896u);
    t.Equal("hour", noon.GetHour(), 12u);
    t.Equal("minute", noon.GetMinute(), 34u);
    t.Equal("local", noon.LocalSeconds(), noon.seconds);
    t.Equal("no summer time", noon.IsDaylightSaving(), 0u);
    t.Equal("no date gives 0", cRZTime(cRZDate(0, 0, 0), 5, 0, 0).seconds, 0u);
    t.Equal("from a date and hour", cRZTime::FromDate(cRZDate(1, 2, 1970), 1).seconds, 2177542800u);
}

void SummerTime(Test &t)
{
    _putenv_s("TZ", "EST5EDT");
    _tzset();
    const uint32_t zone = 5 * 3600;
    // 2:00 on the Sunday on or before 8 April, 1:00 on the Sunday on or before 31 October, standard time.
    const uint32_t start = cRZTime::DaylightStart(2001).seconds, end = cRZTime::DaylightEnd(2001).seconds;
    const auto utc = [](uint32_t month, uint32_t day, uint32_t hour) {
        return (cRZDate::ToJulianDay(month, day, 2001) - cRZDate::ToJulianDay(1, 1, 1901)) * 86400 + hour * 3600;
    };
    t.Equal("starts", start, utc(4, 8, 2) + zone);
    t.Equal("ends", end, utc(10, 28, 1) + zone);
    const cRZTime summer(cRZDate(7, 1, 2001), 12, 0, 0);
    t.Equal("in summer", summer.IsDaylightSaving(), 1u);
    t.Equal("an hour less in UTC", summer.seconds, utc(7, 1, 12) + zone - 3600);
    t.Equal("the local hour", summer.GetHour(), 12u);
    const cRZTime winter(cRZDate(1, 15, 2001), 12, 0, 0);
    t.Equal("in winter", winter.IsDaylightSaving(), 0u);
    t.Equal("winter seconds", winter.seconds, utc(1, 15, 12) + zone);
    t.Equal("the spring gap", cRZTime(cRZDate(4, 8, 2001), 2, 30, 0).seconds, 0u);
    t.Equal("old rules", cRZTime::DaylightStart(1974).seconds, cRZTime::FromDate(cRZDate(1, 6, 1974), 2).seconds);
    _putenv_s("TZ", "UTC0");
    _tzset();
}

// ---- timers ----

// A callback service that runs nothing by itself.
class Service : public cIGZCallbackThread {
public:
    struct Entry {
        uint32_t id;
        Callback callback;
        void *data;
        uint32_t delay;
        bool once;
    };
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t AddCallback(Callback callback, void *data, uint32_t delay, bool once, bool) override
    {
        if (mRefuse) return 0;
        mEntries.push_back({++mLast, callback, data, delay, once});
        return mLast;
    }
    bool RemoveCallback(uint32_t id) override
    {
        return std::erase_if(mEntries, [id](const Entry &entry) { return entry.id == id; }) != 0;
    }
    bool SetPriority(int32_t) override { return true; }
    int32_t GetPriority() override { return 0; }
    uint32_t GetThreadId() override { return 0; }

    std::string State() const
    {
        std::string out;
        for (const Entry &entry : mEntries)
            out += std::to_string(entry.id) + ":" + std::to_string(entry.delay) + (entry.once ? " once " : " repeats ");
        return out;
    }
    std::vector<Entry> mEntries;
    uint32_t mLast = 0;
    bool mRefuse = false;
};

class Holder : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return static_cast<uint32_t>(++mReferences); }
    uint32_t Release() override { return static_cast<uint32_t>(--mReferences); }
    int mReferences = 0;
};

void __cdecl Ticked(void *data) { ++*static_cast<int *>(data); }

void TimerSchedules(Test &t)
{
    Service service;
    Holder holder;
    int ticks = 0;
    {
        cRZCallbackTimer timer;
        t.True("no framework, no framework service", !timer.SetUseService(true));
        timer.mService = &service;
        t.True("no callback yet", !timer.StartRepeating(10, nullptr));
        timer.SetCallback(&Ticked, &ticks);
        t.True("repeating", timer.StartRepeating(250, &holder));
        t.True("active", timer.IsActive());
        t.True("not twice", !timer.StartOnce(5, nullptr));
        t.Equal("scheduled", service.State(), "1:250 repeats ");
        t.Equal("holds", holder.mReferences, 1);
        uint32_t period = 0;
        timer.GetPeriod(&period);
        t.Equal("period", period, 250u);
        timer.SetPeriod(400);
        t.Equal("restarted", service.State(), "2:400 repeats ");
        t.Equal("still holds", holder.mReferences, 1);
        cRZCallbackTimer::OnTimer(&timer);
        cRZCallbackTimer::OnTimer(&timer);
        t.Equal("ticks", ticks, 2);
        t.True("stays active", timer.IsActive());
        timer.Stop();
        t.Equal("removed", service.State(), "");
        t.Equal("released", holder.mReferences, 0);
        t.True("stopped twice", timer.Stop());
    }
}

void TimerOnce(Test &t)
{
    Service service;
    Holder holder;
    int ticks = 0;
    cRZCallbackTimer timer;
    timer.mService = &service;
    timer.SetCallback(&Ticked, &ticks);
    t.True("once, the period as delay", timer.StartOnce(0, &holder));
    t.Equal("scheduled", service.State(), "1:1000 once ");
    cRZCallbackTimer::OnTimer(&timer);
    t.Equal("ticked", ticks, 1);
    t.True("done", !timer.IsActive());
    t.Equal("released", holder.mReferences, 0);
    uint32_t value = 0;
    timer.GetUnidentified10(&value);
    t.Equal("the stored word", value, 100u);
    timer.SetUnidentified10(7);
    timer.GetUnidentified10(&value);
    t.Equal("stored", value, 7u);
    service.mRefuse = true;
    t.True("refused", !timer.StartOnce(3, &holder));
    t.True("not active", !timer.IsActive());
    t.Equal("holder given back", holder.mReferences, 0);
    t.True("repeating refused", !timer.StartRepeating(3, &holder));
    t.Equal("given back too", holder.mReferences, 0);
}

void DeadTimers(Test &t)
{
    Service service;
    int ticks = 0;
    alignas(cRZCallbackTimer) static unsigned char storage[sizeof(cRZCallbackTimer)];
    cRZCallbackTimer *const timer = ::new (storage) cRZCallbackTimer;
    timer->mService = &service;
    timer->SetCallback(&Ticked, &ticks);
    timer->StartRepeating(5, nullptr);
    cRZCallbackTimer::OnTimer(timer);
    timer->~cRZCallbackTimer();
    t.Equal("stopped by the destructor", service.State(), "");
    cRZCallbackTimer::OnTimer(storage);
    t.Equal("a late callback is dropped", ticks, 1);
}

void TimerServiceClamp(Test &t)
{
    // The stopwatch is never started, so the time comes from the offset alone.
    cGZTimerService service;
    service.SetTimeOffset(500);
    service.OnTick(0);
    t.Equal("time", service.GetTime(), 500u);
    t.Equal("step", service.GetDelta(), 500u);
    t.Equal("ticks", service.GetTickCount(), 1u);
    service.SetTimeOffset(100000);
    service.OnTick(0);
    t.Equal("a long stall is cut", service.GetDelta(), 2000u);
    t.Equal("to the limit", service.GetTime(), 2500u);
    service.OnTick(0);
    t.Equal("and is not caught up", service.GetTime(), 2500u);
    t.Equal("no step", service.GetDelta(), 0u);
    service.SetMaxDelta(10);
    service.SetTimeOffset(0xffffffff);
    service.OnTick(0);
    t.Equal("new limit", service.GetTime(), 2510u);
    void *face = nullptr;
    service.AddRef(); // a service on the stack is not deleted through Release
    t.True("clock face", service.QueryInterface(cIGZTimerService::kIid, &face));
    t.True("is the face", face == static_cast<cIGZTimerService *>(&service));
    service.Release();
}

// ---- the registry ----

void __cdecl Collect(const cIGZString *host, const cIGZString *path, void *all)
{
    *static_cast<std::string *>(all) += std::string("[") + host->ToChar() + " " + path->ToChar() + "]";
}

void Registry(Test &t)
{
    cGZRegistry registry;
    for (const char *url : {"app://acme/tools", "lot://home/one/deeper", "app://ea/games", "app://acme/other"}) {
        const cRZString text(url);
        t.True(url, registry.Add(text.AsInterface()));
    }
    const cRZString ea("ea"), acme("acme"), none("none");
    cRZString path("-");
    t.True("found", registry.Lookup("app", ea.AsInterface(), path.AsInterface()));
    t.Equal("path", path.mString, "games");
    registry.Lookup("app", acme.AsInterface(), path.AsInterface());
    t.Equal("the first of two", path.mString, "tools");
    t.True("no host", !registry.Lookup("app", none.AsInterface(), path.AsInterface()));
    t.True("no scheme", !registry.Lookup("web", ea.AsInterface(), path.AsInterface()));
    t.True("null scheme", !registry.Lookup(nullptr, ea.AsInterface(), path.AsInterface()));
    cRZString url;
    registry.Format("app", ea.AsInterface(), path.AsInterface(), url.AsInterface());
    t.Equal("formatted", url.mString, "app://ea/tools");
    std::string all;
    t.True("enumerate", registry.Enumerate("app", &Collect, &all));
    t.Equal("in the order added", all, "[acme tools][ea games][acme other]");
    t.True("needs a place to write", !registry.Enumerate("app", &Collect, nullptr));
}

// ---- the command line ----

std::string Arguments(const cRZCmdLine &line)
{
    std::string out;
    for (int32_t i = 0; i < line.ArgC(); ++i) out += std::string("[") + line.ArgV(i) + "]";
    return out;
}

void CommandLineSplits(Test &t)
{
    const cRZCmdLine line("  game.exe\t\"a file.txt\"   -w /size:\"800 600\"\n ");
    t.Equal("arguments", Arguments(line), "[game.exe][a file.txt][-w][/size:\"800 600\"]");
    t.Equal("past the end", std::string(line.ArgV(9)), "");
    const cRZCmdLine blank("   ");
    t.Equal("blank", blank.ArgC(), 0);
    cRZString text;
    cRZCmdLine plain("x y");
    plain.GetCommandLineText(*text.AsInterface());
    t.Equal("text", text.mString, "x y");
    const cRZCmdLine copy(&plain);
    t.Equal("copied", Arguments(copy), "[x][y]");
}

void CommandLineFinds(Test &t)
{
    const cRZCmdLine line("run -Verbose /out:File.TXT \\x\"a b\"");
    t.Equal("find", line.Find(cRZString("-verbose"), false), 1);
    t.Equal("case matters", line.Find(cRZString("-verbose"), true), -1);
    t.Equal("part", line.FindSubString(cRZString("file"), false), 2);
    t.Equal("part, case", line.FindSubString(cRZString("file"), true), -1);
    cRZString value;
    t.True("named switch", line.IsSwitchPresent(cRZString("OUT"), *value.AsInterface(), true));
    t.Equal("its value", value.mString, "File.TXT");
    t.True("letter switch", line.IsSwitchPresent('X', *value.AsInterface(), true));
    t.Equal("quotes trimmed", value.mString, "a b");
    t.True("not there", !line.IsSwitchPresent('q', *value.AsInterface(), true));
    t.True("bare switch", line.IsSwitchPresent(cRZString("verbose")));
    t.True("no such switch", !line.IsSwitchPresent(cRZString("quiet")));
}

// ---- the script parser ----

// Writes down what the parser reports.
class Script : public cIGZScriptTarget, public cIGZScriptInterpretingTarget {
public:
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != cIGZScriptInterpretingTarget::kIID) return false;
        *out = static_cast<cIGZScriptInterpretingTarget *>(this);
        ++mReferences;
        return true;
    }
    uint32_t AddRef() override { return static_cast<uint32_t>(++mReferences); }
    uint32_t Release() override { return static_cast<uint32_t>(--mReferences); }
    bool Attach(void *) override { return mLog += "begin ", true; }
    bool Detach(void *, bool ok) override { return mLog += ok ? "end" : "failed", true; }
    bool OnText(void *, cIGZString *text) override
    {
        mLog += std::string("'") + text->ToChar() + "' ";
        return true;
    }
    bool BeginCompile(void *, uint32_t id) override { return mLog += "<" + std::to_string(id) + " ", true; }
    bool EndCompile(void *, uint32_t id) override { return mLog += std::to_string(id) + "> ", true; }
    bool OnAttribute(void *, uint32_t id, cIGZUnknown *value) override
    {
        mLog += std::to_string(id) + "=";
        auto *const variant = static_cast<cIGZVariant *>(value);
        uint32_t number = 0;
        if (!value) {
            mLog += "none ";
        } else if (variant->GetType() == 6) {
            number = *variant->AsUint32Ref();
            mLog += std::to_string(number) + " ";
        } else {
            cRZString text;
            variant->GetValString(*text.AsInterface(), 0, ',');
            mLog += "\"" + text.mString + "\" ";
        }
        return true;
    }
    std::string mLog;
    int mReferences = 0;
};

std::string Run(cGZScriptTerp &terp, Script &script, const char *text)
{
    script.mLog.clear();
    const cRZString source(text);
    terp.RunText(*source.AsInterface());
    return script.mLog;
}

void ScriptEntities(Test &t)
{
    t.Equal("all five", DecodeScriptEntities("&lt;a&gt; &amp; &quot;b&apos;"), "<a> & \"b'");
    t.Equal("once only", DecodeScriptEntities("&amp;lt;"), "&lt;");
    t.Equal("unknown", DecodeScriptEntities("&nbsp; & x; &lt"), "&nbsp; & x; &lt");
}

void ScriptTags(Test &t)
{
    cGZScriptTerp terp;
    Script script;
    terp.AddId(cRZString("window"), 10);
    terp.AddId(cRZString("Width"), 20);
    terp.AddId(cRZString("caption"), 30);
    terp.AddId(cRZString("wide"), 640);
    terp.SetTarget(&script);
    t.Equal("a tag", Run(terp, script, "<window width=wide caption=\"A &amp; B\" >"),
            "begin <10 20=640 30=\"A & B\" 10> end");
    t.Equal("names ignore case", Run(terp, script, "<WINDOW WIDTH=7>"), "begin <10 20=7 10> end");
    t.Equal("numbers as ids", Run(terp, script, "<0x10 5=0x20>"), "begin <16 5=32 16> end");
    t.Equal("text between tags", Run(terp, script, "one<window>two"), "begin 'one' <10 10> 'two' end");
    t.Equal("a flag without a value", Run(terp, script, "<window caption>"), "begin <10 30=none 10> end");
    t.Equal("unknown tag", Run(terp, script, "<nothing width=1><window>"), "begin <10 10> end");
    t.Equal("unknown attribute", Run(terp, script, "<window nope=5 width=1>"), "begin <10 20=1 10> end");
    terp.SetTarget(nullptr);
    t.Equal("target released", script.mReferences, 0);
}

void ScriptVocabularies(Test &t)
{
    cGZScriptTerp terp;
    Script script;
    terp.SetTarget(&script);
    terp.AddId(cRZString("tag"), 1);
    t.True("a name is added once", !terp.AddId(cRZString("TAG"), 2));
    auto *const inner = new cGZScriptVocab;
    inner->AddId(cRZString("tag"), 3);
    t.True("pushed", terp.PushVocab(inner));
    t.True("null is not", !terp.PushVocab(nullptr));
    t.Equal("the top one wins", Run(terp, script, "<tag>"), "begin <3 3> end");
    t.True("popped", terp.PopVocab());
    t.True("the last stays", !terp.PopVocab());
    t.Equal("back to the first", Run(terp, script, "<tag>"), "begin <1 1> end");
    t.True("removed", terp.Remove(cRZString("tag")));
    t.True("once", !terp.Remove(cRZString("tag")));
    t.Equal("unknown now", Run(terp, script, "<tag>"), "begin end");
    terp.SetTarget(nullptr);
}

void ScriptErrors(Test &t)
{
    cGZScriptTerp terp;
    Script script;
    terp.SetTarget(&script);
    terp.AddId(cRZString("tag"), 1);
    const auto parses = [&terp](const char *text) {
        const cRZString source(text);
        return terp.RunText(*source.AsInterface());
    };
    t.True("good", parses("<tag>"));
    t.True("a tag opened twice", !parses("<tag <tag>"));
    t.True("a stray equals", !parses("<tag = 3>"));
    t.True("it runs again after an error", parses("<tag>"));
    terp.SetTarget(nullptr);
}

} // namespace

Area SystemTests()
{
    return {"dates, timers, registry, command line and scripts",
            {{"calendar rules", CalendarRules},
             {"calendar fields", CalendarFields},
             {"date formats", DateFormats},
             {"times of day", TimesOfDay},
             {"summer time", SummerTime},
             {"timer schedules", TimerSchedules},
             {"one-shot timers", TimerOnce},
             {"dead timers", DeadTimers},
             {"timer service clamp", TimerServiceClamp},
             {"registry", Registry},
             {"command line arguments", CommandLineSplits},
             {"command line switches", CommandLineFinds},
             {"script entities", ScriptEntities},
             {"script tags", ScriptTags},
             {"script vocabularies", ScriptVocabularies},
             {"script errors", ScriptErrors}}};
}

} // namespace golden
