#include "runtime.h"

#include "../core/package.h"
#include "gz/cGZCanvas.h"
#include "rz/cRZLanguageManager.h"
#include "ui/cTSWinListBox.h"
#include "ui_tree_env.h"

#include <cstdio>
#include <filesystem>
#include <memory>
#include <system_error>

namespace golden {

std::string Hex(uint32_t value)
{
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", static_cast<unsigned>(value));
    return text;
}

} // namespace golden

namespace golden::ui {

namespace {

constexpr uint32_t kScriptType = 0;
constexpr uint32_t kScriptGroup = 0xa99d8a11u;

// The package of our scripts, in the system's temporary folder until Stop.
class ScriptPackage {
public:
    ScriptPackage()
        : mPath(std::filesystem::temp_directory_path() /
                ("golden_ui_" + std::to_string(GetCurrentProcessId()) + ".package"))
    {
    }
    ~ScriptPackage()
    {
        std::error_code ignored;
        std::filesystem::remove(mPath, ignored);
    }
    ScriptPackage(const ScriptPackage &) = delete;
    ScriptPackage &operator=(const ScriptPackage &) = delete;

    std::string Path() const { return mPath.string(); }

    bool Write(const std::vector<Script> &scripts) const
    {
        const Package package(Path(), Package::Access::kWrite);
        if (!package.IsOpen()) return false;
        for (const Script &script : scripts) {
            const std::string text = script.text;
            if (!package.Write({kScriptType, kScriptGroup, script.instance}, {text.begin(), text.end()})) return false;
        }
        return true;
    }

private:
    std::filesystem::path mPath;
};

std::unique_ptr<ScriptPackage> gPackage;
// The canvas of the root window's size, which the window manager asks for the scale of the user interface. The input it is
// handed (a mouse move after a capture is released) goes nowhere: the tests send the events themselves.
class CanvasStandIn : public nGZGraphic4::cIGZCanvas {
public:
    bool QueryInterface(uint32_t, void **out) override
    {
        *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool UnidentifiedSlot3(uint32_t, uint32_t, uint32_t) override { return true; }
    bool UnidentifiedSlot4(uint32_t) override { return true; }
    bool IsConnected() override { return true; }
    bool Shutdown() override { return true; }
    bool UnidentifiedSlot7() override { return true; }
    bool UnidentifiedSlot8() override { return true; }
    bool IsMaximized() override { return false; }
    bool IsCaptionless() override { return false; }
    int32_t SetRect(int32_t, int32_t, int32_t, int32_t) override { return 0; }
    nGZGraphic4::cGZCanvasRect *GetClientRect(nGZGraphic4::cGZCanvasRect *out) override
    {
        *out = {0, 0, Root().GetWidth(), Root().GetHeight()};
        return out;
    }
    void Show() override {}
    void UnidentifiedSlot14() override {}
    void SetTitle(cIGZString *) override {}
    void UnidentifiedSlot16() override {}
    void UnidentifiedSlot17() override {}
    int32_t GetMouseX() override { return 0; }
    int32_t GetMouseY() override { return 0; }
    uint32_t UnidentifiedSlot20() override { return 0; }
    bool PostWindowMessage(cIGZUnknown *) override { return true; }
    void *GetHwndCell() override { return nullptr; }
};

CanvasStandIn gCanvas;
std::unique_ptr<uitree::UiRuntime> gRuntime;
size_t gWindowsAtStart = 0;

// The messages a Recorder notes, by the id they are known by: a kCommand's first word, or the message's own id (the tree
// view and the scrollbar do not use kCommand).
struct NoteName {
    uint32_t id;
    const char *name;
};
constexpr NoteName kNoteNames[] = {
    {0x287259f6, "toggled"},          // cGZWinBtn
    {0x287259f0, "clicked"},
    {0x08710e0f, "list-selected"},    // cGZWinListBox
    {0x88710f1c, "option-selected"},  // cGZWinOptGrp
    {0x887113a3, "slid"},             // cGZWinSlider
    {0x887113a4, "slide-released"},
    {0x682876c9, "spun"},             // cGZWinSpinner
    {0x4b42dcc7, "scrolled"},         // cGZWinScrollbar2
    {0x4b42dcc8, "scroll-released"},
    {0x1af5a13a, "node-selected"},    // cGZWinTreeView
    {0x1af5a13c, "node-expanded"},
    {0x1af5a13d, "node-collapsed"},
};

const char *NameOf(uint32_t id)
{
    for (const NoteName &note : kNoteNames)
        if (note.id == id) return note.name;
    return nullptr;
}

void Append(std::string &list, const std::string &item) { list += (list.empty() ? "" : " ") + item; }

std::string Taken(std::string &text)
{
    std::string taken;
    taken.swap(text);
    return taken;
}

bool AppendId(cIGZWin *, uint32_t id, void *, void *list)
{
    Append(*static_cast<std::string *>(list), std::to_string(id));
    return true;
}

} // namespace

bool Start(std::string *error)
{
    gPackage = std::make_unique<ScriptPackage>();
    if (!gPackage->Write(Scripts())) {
        *error = "cannot write the package of scripts";
        return false;
    }
    gRuntime = std::make_unique<uitree::UiRuntime>();
    if (!gRuntime->Start(gPackage->Path())) {
        *error = gRuntime->Error();
        return false;
    }
    // Sorting asks the language service to compare texts.
    cIGZSystemService *const language = cRZLanguageManager::Create();
    if (!gRuntime->Framework().AddSystemService(language) || !language->Init()) {
        *error = "cannot start the language service";
        return false;
    }
    // The string the elided texts end with (the game reads it from its string tables).
    Controls().SetUnidentified8C(cTSWinListBox::kEllipsisStringId, (new cRZString("..."))->AsInterface());
    Windows().mCanvas = &gCanvas;
    gWindowsAtStart = Windows().mWindows.size();
    return true;
}

void Stop()
{
    if (gRuntime && gRuntime->WinMgr()) Windows().mCanvas = nullptr;
    if (gRuntime) gRuntime->Shutdown();
    gRuntime.reset();
    gPackage.reset();
}

cGZWinMgrW32 &Windows() { return *gRuntime->WinMgr(); }
cIGZWinCtrlMgr &Controls() { return *static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }
cIGZWin &Root() { return *Win(Windows().GetMainWindow()); }

size_t CleanUp()
{
    cGZWinMgrW32 &windows = Windows();
    while (windows.EndDeferDestroy() > 0) {}
    windows.SetCapture(nullptr);
    windows.mModal.Assign(nullptr);
    windows.mModalDepth = 0;
    Root().DestroyChildren();
    windows.FlushDeferredDestroys();
    windows.SetFocus(windows.GetMainWindow());
    windows.SetMouseOverWindow(nullptr);
    windows.DispatchPostedMessages();
    return windows.mWindows.size() - gWindowsAtStart;
}

cGZWin *AddWindow(cIGZWin &parent, uint32_t id, const cGZRect &area) { return Add(parent, new cGZWin, id, area); }

std::string Text(const cGZRect &rect)
{
    return std::to_string(rect.left) + "," + std::to_string(rect.top) + " " + std::to_string(rect.right - rect.left) +
           "x" + std::to_string(rect.bottom - rect.top);
}

std::string Text(const cIGZString &text) { return {text.ToChar(), text.Strlen()}; }

std::string AreaOf(cIGZWin *window)
{
    cGZRect area;
    window->GetArea(&area.left);
    return Text(area);
}

std::string ScreenAreaOf(cIGZWin *window)
{
    cGZRect area;
    window->GetScreenArea(&area.left);
    return Text(area);
}

std::string ChildIds(cIGZWin &window)
{
    std::string ids;
    window.VisitChildren(cIGZWin::kIid, &AppendId, &ids);
    return ids;
}

std::string IdOf(void *window) { return window ? std::to_string(Win(window)->GetID()) : "none"; }

bool Recorder::DoMessage(cGZMessage *message)
{
    const WindowMessage &sent = *AsWindowMessage(message);
    char hex[16];
    std::snprintf(hex, sizeof hex, "%x", static_cast<unsigned>(sent.id));
    Append(mIds, hex);
    // A kCommand names itself by its first word. In the others that word is the sender: its id (tree view, spinner), or the
    // control itself (scrollbar).
    const bool command = sent.id == WindowMessage::kCommand;
    if (const char *const name = NameOf(command ? static_cast<uint32_t>(sent.param1) : sent.id))
        Append(mNotes, std::string(name) + "(" + std::to_string(sent.param2) + "," +
                           std::to_string(static_cast<int32_t>(sent.param3)) + ")");
    return cGZWin::DoMessage(message);
}

std::string Recorder::TakeNotes() { return Taken(mNotes); }
std::string Recorder::TakeIds() { return Taken(mIds); }

bool Mouse(uint32_t type, int32_t x, int32_t y, uint16_t modifiers)
{
    cIGZWinMgr::MouseEvent event{type, x, y, 0, modifiers};
    return Windows().DispatchMouseEvent(&event);
}

bool Key(uint32_t type, uint32_t key)
{
    const cIGZWinMgr::KeyEvent event{type, key, 0, 0};
    return Windows().DispatchKeyEvent(&event);
}

void Click(int32_t x, int32_t y)
{
    Mouse(WindowMessage::kMouseDown, x, y);
    Mouse(WindowMessage::kMouseUp, x, y);
    Windows().DispatchPostedMessages();
}

} // namespace golden::ui
