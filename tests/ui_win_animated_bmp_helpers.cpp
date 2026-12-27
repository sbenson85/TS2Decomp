// Differential tests for the free helpers of cTSWinAnimatedBMP: the UI's sounds (0x743ed4, 0x744860, src/ui/UISounds.h) and
// the readers of a control's parameters (0x743590, 0x744ae3, 0x744b39, src/ui/UIPropertyReaders.h).
//
// fakes: cIGZSndSys, cIGZWin, cIGZVariant
#include "ui_vacation_dialogs_fx.h"

#include "ui/UIPropertyReaders.h"
#include "ui/UISounds.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace vacdlg;

namespace {

constexpr uint32_t kSoundSystemCell = 0x10f51b4, kFrameworkCell = 0x10c9378;

// Runs `scenario(play)` with either side's function, in a world with a sound system or without one.
template <class Fn, class Scenario>
void CompareSounds(difftest::Context &ctx, const std::string &what, Fn original, Fn ours, Scenario scenario)
{
    for (int system = 0; system < 3; ++system) { // none, one that says no, one that says yes
        std::vector<std::string> expected;
        for (const Fn function : {original, ours}) {
            uiworld::Cells cells(ctx);
            Obj sounds("sounds"), framework("framework");
            framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), false; });
            sounds.On<11, 5>([system](const uint32_t *a) {
                Log("PostEvent(" + N(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")");
                return system == 2;
            });
            cells.Set(kFrameworkCell, &framework);
            cells.Set(kSoundSystemCell, system ? &sounds : nullptr);
            gLog.clear();
            scenario(function);
            if (expected.empty()) expected = gLog;
            else SameLogs(ctx, what + ", system " + N(system), expected, gLog);
        }
        ++ctx.cases;
        if ((expected[0].find("PostEvent") == 0) != (system != 0)) ctx.Fail("%s: the original's %s", what.c_str(), expected[0].c_str());
    }
}

} // namespace

DIFF_TEST(UISounds_Play, 0x743ed4)
{
    using Fn = bool(__cdecl *)(const char *, uint32_t);
    CompareSounds<Fn>(ctx, "play", ctx.Original<Fn>(0x743ed4), &PlayUISound, [](Fn play) {
        for (const char *name : {"ui_button_ffw", "UI_Button_Ffw", "x", "", static_cast<const char *>(nullptr)})
            for (uint32_t player : {0u, 0x12345678u}) Log("played " + N(play(name, player)));
    });
}

DIFF_TEST(UISounds_Stop, 0x744860)
{
    using Fn = bool(__cdecl *)(uint32_t);
    CompareSounds<Fn>(ctx, "stop", ctx.Original<Fn>(0x744860), &StopUISounds, [](Fn stop) {
        for (uint32_t player : {0u, 1u, 0x12345678u}) Log("stopped " + N(stop(player)));
    });
}

DIFF_TEST(UIPropertyReaders_WindowText, 0x743590)
{
    using Fn = bool(__cdecl *)(ifaces::cIGZWin *, uint32_t, cIGZString &);
    enum { kNoWindow, kNoProperty, kNoText, kText, kStates };
    for (int state = 0; state < kStates; ++state) {
        std::vector<std::string> original;
        for (const Fn read : {ctx.Original<Fn>(0x743590), &GetWindowTextProperty}) {
            Obj window("window"), property("property");
            window.On<126, 2>([&](const uint32_t *a) {
                Log("GetProperty(" + X(a[0]) + ")");
                if (state > kNoProperty) ++property.refs;
                Put(a[1], state > kNoProperty ? &property : nullptr);
                return state > kNoProperty;
            });
            property.On<56, 3>([&](const uint32_t *a) {
                Log("GetValString(" + X(a[1]) + "," + X(a[2] & 0xff) + ")");
                if (state == kText) reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("some text"));
                return state == kText;
            });
            gLog.clear();
            cRZString value("before");
            const bool isRead = read(state == kNoWindow ? nullptr : window.As<ifaces::cIGZWin>(), 0x3004594, value);
            Log("read " + N(isRead) + " '" + value.mString + "', property has " + N(property.refs));
            if (original.empty()) original = gLog;
            else SameLogs(ctx, "window text " + N(state), original, gLog);
        }
        ++ctx.cases;
        if (original.back() != std::string(state == kText ? "read 1 'some text'" : "read 0 'before'") + ", property has 0")
            ctx.Fail("the original's %s", original.back().c_str());
    }
}

DIFF_TEST(UIPropertyReaders_Table, 0x744ae3) // and 0x744b39
{
    using TextFn = bool(__fastcall *)(const cTSUIPropertyTable *, void *, const char *, cIGZString *);
    using FlagFn = bool(__fastcall *)(const cTSUIPropertyTable *, void *, const char *, bool *);
    cTSUIPropertyTable table;
    table.SetProperty("kText", "a sound");
    table.SetProperty("kEmpty", "");
    table.SetProperty("kYes", "true");
    table.SetProperty("kLoudYes", "TrUe");
    table.SetProperty("kNo", "false");
    table.SetProperty("kOne", "1");
    table.SetProperty("kLonger", "trueish");
    int found = 0;
    for (const char *key : {"kText", "kEmpty", "kYes", "kLoudYes", "kNo", "kOne", "kLonger", "kyes", "kMissing", "",
                            static_cast<const char *>(nullptr)}) {
        std::vector<std::string> original;
        for (bool isOriginal : {true, false}) {
            const auto readText = [&](cIGZString &value) {
                return isOriginal ? ctx.Original<TextFn>(0x744ae3)(&table, nullptr, key, &value) : GetTextProperty(table, key, value);
            };
            const auto readFlag = [&](bool &value) {
                return isOriginal ? ctx.Original<FlagFn>(0x744b39)(&table, nullptr, key, &value) : GetFlagProperty(table, key, value);
            };
            gLog.clear();
            cRZString text("before");
            const bool hasText = readText(text);
            Log("text " + N(hasText) + " '" + text.mString + "'");
            for (bool before : {false, true}) {
                bool flag = before;
                const bool hasFlag = readFlag(flag);
                Log("flag " + N(hasFlag) + " " + N(flag));
            }
            if (isOriginal) original = gLog;
            else SameLogs(ctx, std::string("key ") + (key ? key : "null"), original, gLog);
        }
        found += original[0].find("text 1") == 0;
    }
    ++ctx.cases;
    if (found != 7) ctx.Fail("the original found %d keys", found);
}
