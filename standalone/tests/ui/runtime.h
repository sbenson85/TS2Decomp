#pragma once
// The one user interface golden_ui runs everything in: the engine's window manager, control manager, script and resource
// services, started once (standalone/ui_tree_env.h: no window of the system's, no graphics device, a font whose
// characters are all 8 by 12 pixels), with a 1024 by 768 root window.
#include "tests/core/harness.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <string>
#include <vector>

namespace golden {

// The areas, one per file of this folder.
Area WindowTests();
Area ManagerTests();
Area ScriptTests();
Area ButtonTests();
Area RangeTests();
Area ListTests();
Area TextEditTests();
Area GridTests();
Area TextAndPixelTests();

namespace ui {

// A UI script of ours, stored in the package the resource manager reads (type 0, the scripts' group).
struct Script {
    uint32_t instance;
    const char *text;
};
const std::vector<Script> &Scripts(); // script_tests.cpp

bool Start(std::string *error);
void Stop();

cGZWinMgrW32 &Windows();
cIGZWinCtrlMgr &Controls();
cIGZWin &Root();

// What a test leaves behind is destroyed: every window under the root one, the capture, a modal window, the focus and the
// messages still posted. Returns how many windows more than after Start are registered then (0 unless one leaked).
size_t CleanUp();

// The two declarations of the window interface (gz/cIGZWin.h, and the generated one it takes as arguments).
inline ifaces::cIGZWin *Arg(cIGZWin *window) { return As<ifaces::cIGZWin>(static_cast<void *>(window)); }
inline cIGZWin *Win(void *window) { return static_cast<cIGZWin *>(window); }

// `window` with this id and area, made a child of `parent`.
template <class Window> Window *Add(cIGZWin &parent, Window *window, uint32_t id, const cGZRect &area)
{
    cGZWin *const base = window;
    base->SetID(id);
    base->SetArea(area.left, area.top, area.right, area.bottom);
    parent.InsertChild(Arg(base));
    return window;
}
cGZWin *AddWindow(cIGZWin &parent, uint32_t id, const cGZRect &area);

// Values as the tests write them.
std::string Text(const cGZRect &rect); // "10,20 30x40": the left, the top and the size
std::string Text(const cIGZString &text);
std::string AreaOf(cIGZWin *window);
std::string ScreenAreaOf(cIGZWin *window);
std::string ChildIds(cIGZWin &window); // "3 1 2", the frontmost first
std::string IdOf(void *window);        // "none" for no window

// A window that writes down the messages it gets (all of them, or one kind) and handles them as every window does.
class Recorder : public cGZWin {
public:
    bool DoMessage(cGZMessage *message) override;

    // The kCommand messages since the last call, as "id second third" with the names below for the ids; the messages of the
    // other ids in the table the same way.
    std::string TakeNotes();
    // Every message id since the last call, "7 a d".
    std::string TakeIds();

private:
    std::string mNotes, mIds;
};

// An event of the mouse or the keyboard as the system's window would hand it to the window manager.
bool Mouse(uint32_t type, int32_t x, int32_t y, uint16_t modifiers = 0);
bool Key(uint32_t type, uint32_t key);
void Click(int32_t x, int32_t y); // the left button down and up, and the posted messages delivered

} // namespace ui
} // namespace golden
