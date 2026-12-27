// Differential tests for the helpers for windows that may be generic ones (src/ui/WinGenHelpers.h): 0xb6e560, which asks a
// window for its cIGZWinGen face, 0xb6e440, 0xb6e4c0, 0xb6e330 and 0xb6e3b0, which set its flags, gutters and attachments and
// have it laid out; and for 0xb6dac0 and 0xb6db40, which make a window procedure's window.
//
// fakes: cIGZWin, cIGZWinGen, cIGZWinProcMgr, cIGZFrameWork
#include "ui_vacation_dialogs_fx.h"

#include "ui/WinGenHelpers.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace vacdlg;

namespace {

// A window with a generic one's face or without, and what the holder had before.
struct Windows {
    Win generic{"generic", 1}, plain{"plain", 2};
    Obj before{"before"};
    bool setWorks = true;

    Windows()
    {
        plain.faces.erase(kIidWinGen);
        generic.gen.On<6, 2>([this](const uint32_t *a) {
            // The flag's byte goes on as it is.
            Log("SetGenFlag(" + X(a[0]) + "," + X(a[1] & 0xff) + ")");
            return setWorks;
        });
        generic.gen.On<26, 2>([this](const uint32_t *a) {
            Log("SetGutters(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")");
            return setWorks;
        });
        generic.gen.On<18, 2>([](const uint32_t *a) { return Log("SetAttachment(" + X(a[0]) + "," + NameOf(a[1]) + ")"), 0u; });
        generic.gen.On<3, 0>([this](const uint32_t *) { return U(&generic); });
        generic.On<3, 1>([](const uint32_t *a) {
            const auto &message = *reinterpret_cast<const WindowMessage *>(a[0]);
            Log("DoMessage(" + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + ")");
            return false;
        });
        gLog.clear();
    }
    void LogReferences() const
    {
        for (const Obj *object : {static_cast<const Obj *>(&generic), static_cast<const Obj *>(&generic.gen),
                                  static_cast<const Obj *>(&plain), &before})
            Log(object->name + " has " + N(object->refs));
    }
};

using QueryFn = bool(__cdecl *)(cIGZUnknown *, cRZAutoRefCount<cIGZWinGen> &);
using SetFlagFn = bool(__cdecl *)(cIGZUnknown *, uint32_t, bool);

// Runs `call(function, window)` on both sides for no window, a plain and a generic one, whose answer is either. How often
// the original's log held `effect` comes back.
template <class Fn, class Call>
int CompareOnWindows(difftest::Context &ctx, const std::string &what, uint32_t rva, Fn ours, const std::string &effect, Call call)
{
    int seen = 0;
    for (int which = 0; which < 3; ++which) {
        for (bool works : {false, true}) {
            std::vector<std::string> original;
            for (const Fn function : {ctx.Original<Fn>(rva), ours}) {
                Windows windows;
                windows.setWorks = works;
                auto *const window = which == 0 ? nullptr : (which == 1 ? windows.plain : windows.generic).As<cIGZUnknown>();
                Log("answers " + N(call(function, window, windows)));
                windows.LogReferences();
                if (original.empty()) original = gLog;
                else SameLogs(ctx, what + " " + N(which), original, gLog);
            }
            seen += original[0].find(effect) == 0;
        }
    }
    return seen;
}

// The window procedure manager: what it is asked for, and what it hands out.
struct Manager {
    uiworld::Cells cells;
    Obj framework{"framework"}, manager{"manager"}, window{"window"}, proc{"proc"};

    Manager(difftest::Context &ctx, bool isThere, bool works) : cells(ctx)
    {
        framework.On<5, 3>([this, isThere](const uint32_t *a) {
            const bool isFound = isThere && a[0] == 0x17aa3541 && a[1] == 0x47aa34da;
            if (isFound) ++manager.refs;
            Put(a[2], isFound ? &manager : nullptr);
            return isFound;
        });
        manager.On<6, 3>([this, works](const uint32_t *a) {
            Log("CreateProcForDefaultWindow(" + X(a[0]) + "," + X(a[1]) + ")");
            Put(a[2], &window);
            return works;
        });
        manager.On<8, 3>([this, works](const uint32_t *a) {
            Log("AttachProcToDefaultWindow(" + NameOf(a[0]) + "," + X(a[1]) + ")");
            Put(a[2], &window);
            return works;
        });
        cells.Set(0x10c9378, &framework);
        gLog.clear();
    }
};
template <class Fn, class Call>
void CompareManagers(difftest::Context &ctx, const std::string &what, uint32_t rva, Fn ours, Call call)
{
    for (bool isThere : {false, true}) {
        for (bool works : {false, true}) {
            std::vector<std::string> original;
            for (const Fn function : {ctx.Original<Fn>(rva), ours}) {
                Manager world(ctx, isThere, works);
                void *out = nullptr;
                const bool answer = call(function, world, &out);
                Log("answers " + N(answer) + " with " + NameOf(U(out)) + ", manager has " + N(world.manager.refs));
                if (original.empty()) original = gLog;
                else SameLogs(ctx, what, original, gLog);
            }
            ++ctx.cases;
            if (original.back() != "answers " + N(isThere && works) + " with " + (isThere ? "window" : "null") + ", manager has 0")
                ctx.Fail("%s: the original's %s", what.c_str(), original.back().c_str());
        }
    }
}

} // namespace

DIFF_TEST(WinGenHelpers_Query, 0xb6e560)
{
    for (int which = 0; which < 3; ++which) {
        for (bool isFilled : {false, true}) {
            std::vector<std::string> original;
            for (const QueryFn query : {ctx.Original<QueryFn>(0xb6e560), &QueryWinGen}) {
                Windows windows;
                gLogReleases = true;
                {
                    cRZAutoRefCount<cIGZWinGen> gen;
                    if (isFilled) gen = windows.before.As<cIGZWinGen>();
                    auto *const window = which == 0 ? nullptr : (which == 1 ? windows.plain : windows.generic).As<cIGZUnknown>();
                    const bool isFound = query(window, gen);
                    Log("found " + N(isFound) + " " + NameOf(U(gen.Get())));
                    windows.LogReferences();
                }
                gLogReleases = false;
                windows.LogReferences();
                if (original.empty()) original = gLog;
                else SameLogs(ctx, "query " + N(which), original, gLog);
            }
            ++ctx.cases;
            if (original[isFilled && which ? 1 : 0] != "found " + N(which == 2) + " " +
                                                           (which == 2 ? "generic.gen" : isFilled && !which ? "before" : "null"))
                ctx.Fail("the original's %d: %s", which, original[0].c_str());
        }
    }
}

DIFF_TEST(WinGenHelpers_SetFlag, 0xb6e440)
{
    int set = 0;
    for (int which = 0; which < 3; ++which) {
        for (uint32_t mask : {1u, 2u, 0x80u, 0xdeadbeefu}) {
            for (bool on : {false, true}) {
                for (bool works : {false, true}) {
                    std::vector<std::string> original;
                    for (const SetFlagFn setFlag : {ctx.Original<SetFlagFn>(0xb6e440), &SetWinGenFlag}) {
                        Windows windows;
                        windows.setWorks = works;
                        auto *const window =
                            which == 0 ? nullptr : (which == 1 ? windows.plain : windows.generic).As<cIGZUnknown>();
                        Log("set " + N(setFlag(window, mask, on)));
                        windows.LogReferences();
                        if (original.empty()) original = gLog;
                        else SameLogs(ctx, "set flag " + N(which), original, gLog);
                    }
                    set += original[0].find("SetGenFlag") == 0;
                }
            }
        }
    }
    ++ctx.cases;
    if (set != 16) ctx.Fail("the original set flags %d times", set);
}

DIFF_TEST(WinGenHelpers_SetGutters, 0xb6e4c0)
{
    using Fn = bool(__cdecl *)(cIGZUnknown *, int32_t, int32_t);
    constexpr int32_t kSizes[] = {INT32_MIN, -1, 0, 1, 7, 254, 255, 256, INT32_MAX};
    int set = 0;
    for (int32_t x : kSizes) {
        for (int32_t y : kSizes) {
            set += CompareOnWindows<Fn>(ctx, "gutters " + N(x) + "," + N(y), 0xb6e4c0, &SetWinGenGutters, "SetGutters",
                                        [=](Fn setGutters, cIGZUnknown *window, Windows &) { return setGutters(window, x, y); });
        }
    }
    ++ctx.cases;
    if (set != 2 * 81) ctx.Fail("the original set gutters %d times", set);
}

DIFF_TEST(WinGenHelpers_SetAttachment, 0xb6e330)
{
    using Fn = bool(__cdecl *)(cIGZUnknown *, uint32_t, cIGZUnknown *);
    int set = 0;
    for (bool isNull : {false, true}) {
        set += CompareOnWindows<Fn>(ctx, "attachment", 0xb6e330, &SetWinGenAttachment, "SetAttachment(0x27c9c67d",
                                    [=](Fn attach, cIGZUnknown *window, Windows &windows) {
                                        return attach(window, 0x27c9c67d, isNull ? nullptr : windows.before.As<cIGZUnknown>());
                                    });
    }
    ++ctx.cases;
    if (set != 4) ctx.Fail("the original attached %d times", set);
}

DIFF_TEST(WinGenHelpers_UpdateLayout, 0xb6e3b0)
{
    using Fn = bool(__cdecl *)(cIGZUnknown *);
    const int sent = CompareOnWindows<Fn>(ctx, "layout", 0xb6e3b0, &UpdateWinGenLayout, "DoMessage(0xa2bf8ad8,0x1)",
                                          [](Fn update, cIGZUnknown *window, Windows &) { return update(window); });
    ++ctx.cases;
    if (sent != 2) ctx.Fail("the original sent the message %d times", sent);
}

DIFF_TEST(WinGenHelpers_CreateProcWithWindow, 0xb6dac0)
{
    using Fn = bool(__cdecl *)(uint32_t, uint32_t, void **);
    CompareManagers<Fn>(ctx, "create", 0xb6dac0, &CreateProcWithWindow,
                        [](Fn create, Manager &, void **out) { return create(0x380bff24, kIidWin, out); });
}

DIFF_TEST(WinGenHelpers_AttachProcToNewWindow, 0xb6db40)
{
    using Fn = bool(__cdecl *)(cIGZUnknown *, uint32_t, void **);
    CompareManagers<Fn>(ctx, "attach", 0xb6db40, &AttachProcToNewWindow, [](Fn attach, Manager &world, void **out) {
        return attach(world.proc.As<cIGZUnknown>(), kIidWin, out);
    });
}
