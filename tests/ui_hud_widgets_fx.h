#pragma once
// What the tests of the live HUD's widgets share (tests/ui_winproc_gradient_fill_bar.cpp, tests/ui_winproc_motive_bar.cpp,
// tests/ui_win_action_queue_icon.cpp), on top of the vacation dialogs' world (tests/ui_vacation_dialogs_fx.h): stopwatches
// that read a clock the scenarios move, pictures that log what is drawn on them, and buttons with their styles.
//
// The stopwatch (tests/rz_stopwatch.cpp), the property table's loader and the image helpers have tests of their own and
// stand in on both sides.
//
// fakes: cIGZBuffer, cIGZWinBtn
#include "ui_vacation_dialogs_fx.h"

#include "fuzz_helpers.h"
#include "ui/FamilyTreeParts.h"
#include "ui/LivePanelHelpers.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace hudfx {

using namespace vacdlg;

inline std::string RectText(const int32_t *rect)
{
    return rect ? "[" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + "]" : "null";
}

// ---- the stopwatch ---------------------------------------------------------------------------------------------------
// IsRunning is left alone: it reads no clock, and a stand-in for it would be folded with it.

inline uint32_t gNow = 1;

inline void __fastcall StandSetMode(cRZStopwatch *watch, void *, int32_t mode)
{
    // Setting the mode a new watch was made with changes nothing.
    if (watch->mMode != mode || watch->mStart != 0) Log("watch.SetMode(" + N(mode) + ")");
    watch->mMode = mode;
    watch->mStart = 0;
}
inline void __cdecl StandSetModeOurs(cRZStopwatch *watch, int32_t mode) { StandSetMode(watch, nullptr, mode); }
inline uint32_t __fastcall StandElapsed(const cRZStopwatch *watch, void *)
{
    return gNow - static_cast<uint32_t>(watch->mStart);
}
inline void __fastcall StandRestart(cRZStopwatch *watch, void *)
{
    Log("watch.Restart");
    watch->mStart = gNow;
}
inline void __fastcall StandStop(cRZStopwatch *watch, void *)
{
    Log("watch.Stop");
    watch->mStart = 0;
}
inline bool __fastcall StandLoadFromWindow(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    return StandLoadProperties(table, nullptr, window, 0);
}

// ---- pictures --------------------------------------------------------------------------------------------------------

struct PictureBuffer : Buffer {
    bool locks = true;
    PictureBuffer(const std::string &label, uint32_t w, uint32_t h) : Buffer(label, w, h)
    {
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".Lock(" + X(a[0]) + ")"), locks; });
        On<7, 1>([this](const uint32_t *a) { return Log(name + ".Unlock(" + X(a[0]) + ")"), true; });
        On<29, 4>([this](const uint32_t *a) {
            Log(name + ".Blt(" + NameOf(a[0]) + "," + RectText(reinterpret_cast<const int32_t *>(a[1])) + "," +
                RectText(reinterpret_cast<const int32_t *>(a[2])) + "," + RectText(reinterpret_cast<const int32_t *>(a[3])) + ")");
            return true;
        });
    }
};

// The copies: the picture's twins, that can be drawn on.
inline bool gCopyLocks = true;
inline int32_t gCopies = 0;
inline bool __cdecl StandCopyForDrawing(cIGZBuffer *source, uint32_t iid, void **out)
{
    const auto *const from = reinterpret_cast<const Buffer *>(source);
    auto &copy = gWorld->Make<PictureBuffer>("copy" + N(++gCopies) + "(" + from->name + ")", from->width, from->height);
    copy.locks = gCopyLocks;
    Log("CopyBuffer(" + from->name + ")");
    return copy.Query(iid, U(out));
}

struct WatchStands {
    shape::CodePatch imageMode{0x1c981d, shape::CodeOf(&StandSetMode)};
    shape::CodePatch ourMode{shape::CodeOf(&SetStopwatchMode), shape::CodeOf(&StandSetModeOurs)}; // ours is cdecl
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
    shape::StandIn restart{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &StandStop};
};

// Over vacdlg::Stands: copies that can be drawn on, and a property table that loads from a window.
struct HudStands {
    WatchStands watches;
    shape::StandIn drawable{0x7422fc, &ui_image::CopyBuffer, &StandCopyForDrawing};
    shape::StandIn window{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadFromWindow};
};

// ---- buttons ---------------------------------------------------------------------------------------------------------

struct StyledButton : Button {
    uint32_t styles = 0;
    StyledButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        On<4, 1>([this](const uint32_t *a) { return (styles & a[0]) != 0; });
        On<5, 2>([this](const uint32_t *a) {
            return Log(name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), true;
        });
    }
};

} // namespace hudfx
