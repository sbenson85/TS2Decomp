// The "wintree" control command (docs/ui-testing.md): a diagnostic that reads the game's window tree, changing nothing,
// and appends it to ts2wintree.txt next to the host log, so the trees of a reference and a replacement run at the same
// frame compare with a plain diff. The walk itself is host/shared/wintree.cpp (unit-tested on fakes).
//
// Where the tree starts: the window manager is the object cached at 0x10f51ac by its getter 0x9c5bd6 (the getter
// TS2-Extender calls RZ::WM; db/community-hooks.jsonl, "WinManager"); it is read here without calling the getter, so a
// dump before the manager exists creates nothing. Its class is cGZWinMgrW32 (ours since lane KQ, src/gz/cGZWinMgrW32.h:
// the object carries our vtables, not the game's), whose slot 37 (GetFocus; the game's 0x1694c0) returns the
// focused window (+0x38, TS2-Extender's GZGetFocus). The tree dumped is the one above the focused window: Root climbs
// GetParent to the top. (Slot 3 is the manager's own top window, GetMainWindow.)
#include "control.h"

#include "shared/wintree.h"

#include "game/game.h"
#include "hook/log.h"

#include <windows.h>

#include <share.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

constexpr uint32_t kManagerGlobal = 0x10f51ac;
constexpr int kManagerGetFocus = 37;

const wintree::Modules &HostModules()
{
    static const wintree::Modules modules{
        wintree::ModuleAt(GameAddress<void>(0)),
        wintree::ModuleAt(GetModuleHandleW(nullptr)),
    };
    return modules;
}

bool IsWindow(const void *object) { return wintree::IsWindow(object, HostModules()); }

std::string ClassName(const void *object) { return wintree::ClassName(object, HostModules()); }

// The caption: cGZWin's cRZString at +0x60 (src/ui/cGZWinText.h), whose std::string (MSVC x86: 16-byte buffer or
// pointer at +0x64, size +0x74, capacity +0x78) holds the text. The cIGZWin face is the cGZWin object (cGZWinBtn's
// face at +4 is its cGZWin base), so the offsets hold for every window the probe accepts. Only reads, guarded, and
// only a plausible string (size <= capacity, both small) is returned.
uint32_t ReadCaption(const void *object, char *out, uint32_t room)
{
    __try {
        const auto *p = static_cast<const uint8_t *>(object);
        const uint32_t size = *reinterpret_cast<const uint32_t *>(p + 0x74);
        const uint32_t capacity = *reinterpret_cast<const uint32_t *>(p + 0x78);
        if (size == 0 || size > capacity || capacity < 15 || capacity > 0x10000) return 0;
        const char *text = capacity >= 16 ? *reinterpret_cast<const char *const *>(p + 0x64)
                                          : reinterpret_cast<const char *>(p + 0x64);
        const uint32_t n = size < room ? size : room;
        std::memcpy(out, text, n);
        return n;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

std::string Caption(const void *object)
{
    char text[128];
    return std::string(text, ReadCaption(object, text, sizeof(text)));
}

void *ReadFocus(void *manager)
{
    __try {
        using Fn = void *(__thiscall *)(void *);
        return reinterpret_cast<Fn>((*static_cast<void ***>(manager))[kManagerGetFocus])(manager);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

} // namespace

bool GameIsWindow(const void *object) { return IsWindow(object); }

std::string GameWindowClass(const void *object) { return ClassName(object); }

std::string GameWindowCaption(const void *object) { return Caption(object); }

// The complete object is `object` less its vtable's locator offset (word 1; no vtordisp faces here, word 2 is 0); the
// face is the base class descriptor's mdisp from there, for a non-virtual base (pdisp -1), in either module.
void *GameFaceOf(void *object, const char *decorated) { return wintree::FaceOf(object, decorated, HostModules()); }

namespace {
// The top window found last time. The tree is found from the focused window, and a click in the lot's 3D view
// leaves no window focused (buy mode, after placing an object: every window command read "no shown window" until
// the next UI click); the top window outlives that, so the last one found stands in while nothing has focus.
void *gLastTop = nullptr;

void *TopFromFocus()
{
    __try {
        void *manager = *GameAddress<void *>(kManagerGlobal);
        if (!manager) return nullptr;
        const wintree::Probe probe{&IsWindow, &ClassName, nullptr};
        return wintree::Root(ReadFocus(manager), probe);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}
} // namespace

void *GameTopWindow()
{
    if (void *top = TopFromFocus()) return gLastTop = top;
    return gLastTop && IsWindow(gLastTop) ? gLastTop : nullptr;
}

bool GameWindowPathVisible(void *top, const uint32_t *ids, size_t count)
{
    const wintree::Probe probe{&IsWindow, &ClassName, nullptr};
    return wintree::VisiblePath(top, probe, ids, count);
}

void WinTree(const std::wstring &directory, const char *label)
{
    void *manager = *GameAddress<void *>(kManagerGlobal);
    if (!manager) {
        Log("control: wintree: no window manager yet (frame %u)", ControlFrame());
        return;
    }
    const wintree::Probe probe{&IsWindow, &ClassName, &Caption};
    void *root = GameTopWindow();
    if (!root) {
        Log("control: wintree: no focused window (frame %u)", ControlFrame());
        return;
    }
    std::string text;
    const uint32_t count = wintree::Dump(root, probe, text);
    char head[128];
    std::snprintf(head, sizeof(head), "wintree %u %s windows=%u\n", ControlFrame(), *label ? label : "-", count);
    const std::wstring path = directory + L"ts2wintree.txt";
    FILE *f = _wfsopen(path.c_str(), L"ab", _SH_DENYNO);
    if (!f) {
        Log("control: wintree: cannot open ts2wintree.txt");
        return;
    }
    std::fputs(head, f);
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    Log("control: wintree \"%s\": %u windows under %s (frame %u, ts2wintree.txt)", label, count, ClassName(root).c_str(),
        ControlFrame());
}
