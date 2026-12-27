#pragma once
// Scripted control of boot_window (TS2_BOOT_CONTROL=1): the host's control commands (host/control.cpp), so the scenarios of
// tools/scenarios/ also run on our own exe. The host reaches the game through the image's addresses and a subclassed window;
// here every class is ours, so each command is a call on our own interfaces and nothing of the image is read, called or
// patched. Included by boot_window.cpp only. docs/subsystems/startup/boot-gate.md, "Scenarios without the image".
//
// The files, all in the program's own folder (which the sandbox check has already placed inside local\game-N):
//   ts2control.txt  read: one command per appended line, picked up at most every 100 ms once the game's window exists, and
//                   run on the main thread at the start of a framework tick. Emptied by tools/game.ps1 before the start; a
//                   file older than this process is a previous run's and is deleted. A newer one is kept: a slow start must
//                   not lose the commands a scenario has already written (host/control.cpp had that fault)
//   ts2host.log     written: "HH:MM:SS.mmm control: ..." lines worded as the host's, which scenario.ps1 and smoke.py match,
//                   and everything the program prints (states, classes not built, a crash)
//   ts2exit.txt     written: "exit code N (0x...)" when the program ends by itself or crashes
//   ts2wintree.txt, ts2services.txt, ts2frame-<label>.bmp  written by the commands of those names
//
// Commands (docs/ui-testing.md describes them; only the differences are noted):
//   atframe, afterframes, aftertime, aftersimframes, mark, state, whenstate, click, loadlot <id-or-name> [v0],
//   post <hex id> [v0] [v1], quit [value], findwin, clickwin, press, buttons, caption, whenwin, whengone, everywin,
//   forgetwin, whenmodal, modal, dismiss, wintree, services, camera, frameshot, presentevery
//   key <vk>, type <text>  a key press; the text's characters (tools/click.ps1 does these for the host's window)
//   coverage               accepted and does nothing: there are no original functions to put breakpoints on
//   cheat, probe, draws, clocks, frameclock, devlog, simtrace   the host's own instruments: logged as not available
//
// Simulator frames (aftersimframes, whenstate lot) are framework ticks in which at least one SimAntics primitive ran, as
// the host counts them: our interpreter's own observer (src/simantics/StepObserver.h) is set by the first command that
// needs the count.
//
// A tick can run inside another (a modal dialog's loop ticks the framework), so whatever is due leaves its list before it
// runs, and no list is walked across a command.
#include "gz/FrameworkShape.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "hook/frameshot.h"
#include "hook/log.h"
#include "platform/Instance.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cCameraNeighborhood.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "simantics/StepObserver.h"
#include "simantics/TreeSim.h"
#include "ts/cTSGameStateController.h"
#include "ui/cGZWinBtn.h"

#define NOMINMAX
#include <windows.h>

#include <io.h>
#include <share.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <optional>
#include <string>
#include <typeinfo>
#include <vector>

// The host's pieces that know nothing of the image, compiled into this program as they are: what "loaded" means, the two
// dumps' formats, the frame capture. (They are in no library: src/hook and host/ belong to the hosted build.)
#include "../host/shared/loadstate.cpp"
#include "../host/shared/services.cpp"
#include "../host/shared/wintree.cpp"
#include "../src/hook/frameshot.cpp"

namespace bootcontrol {

inline bool sActive = false;
inline std::wstring sDirectory; // the program's folder, with a trailing backslash
inline uint32_t sFrame = 0;     // framework ticks since the start

void Run(const std::string &command);

// ---------------------------------------------------------------------------------------------
// The game's services and messages.

template <class Interface> cRZAutoRefCount<Interface> Service(uint32_t serviceId, uint32_t iid)
{
    void *found = nullptr;
    cIGZFrameWork *const framework = RZFramework();
    if (!framework || !framework->GetSystemService(serviceId, iid, &found) || !found) return {};
    auto *const service = static_cast<Interface *>(found);
    const cRZAutoRefCount<Interface> held(service);
    service->Release(); // the count GetSystemService gave
    return held;
}

const cTSGameStateController *GameState()
{
    return static_cast<const cTSGameStateController *>(static_cast<cITSGameStateController *>(GetGameStateController()));
}

// False when there is no message server yet.
bool PostGameMessage(uint32_t id, uint32_t data1, std::optional<uint32_t> data2, const char *text = nullptr)
{
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return false;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(id);
    message->SetData1(data1);
    if (data2) message->SetData2(*data2);
    if (text) {
        const cRZAutoRefCount<cIGZString> string((new cRZString(text))->AsInterface());
        message->SetString(string.Get());
    }
    server->MessagePost(message.Get(), false);
    return true;
}

// ---------------------------------------------------------------------------------------------
// The program's window, for input posted to it.

inline HWND sWindow = nullptr;

BOOL CALLBACK FindGameWindow(HWND window, LPARAM found)
{
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER)) return TRUE;
    *reinterpret_cast<HWND *>(found) = window;
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// Commands that wait for a frame, a time or a simulator frame.

struct Scheduled {
    uint32_t frame;
    std::string command;
    bool simulator; // `frame` counts simulator frames
};
struct Timed {
    ULONGLONG due; // GetTickCount64
    std::string command;
};
inline std::vector<Scheduled> sScheduled;
inline std::vector<Timed> sTimed;

inline uint32_t sSimulatorFrames = 0;

int __cdecl CountPrimitive(void *treeSim, void *frame, void *node)
{
    static uint32_t sLastTick = 0;
    if (sLastTick != sFrame) {
        sLastTick = sFrame;
        ++sSimulatorFrames;
    }
    return static_cast<cTSTreeSim *>(treeSim)->RunNode(static_cast<cTSTreeStackElem *>(frame),
                                                       static_cast<ifaces::cTSBehaviorNode *>(node));
}

bool CountingSimulatorFrames() { return stepobserver::gRunPrimitive == &CountPrimitive; }
void CountSimulatorFrames() { stepobserver::gRunPrimitive = &CountPrimitive; }

// Takes the first entry that is due off the list; false when none is.
template <class Entry, class IsDue> bool TakeDue(std::vector<Entry> &list, std::string *command, IsDue isDue)
{
    const auto found = std::find_if(list.begin(), list.end(), isDue);
    if (found == list.end()) return false;
    *command = std::move(found->command);
    list.erase(found);
    return true;
}

void RunDue()
{
    std::string command;
    const auto run = [&command] {
        Log("control: frame %u (sim frame %u): %s", sFrame, sSimulatorFrames, command.c_str());
        Run(command);
    };
    while (TakeDue(sScheduled, &command,
                   [](const Scheduled &s) { return s.frame <= (s.simulator ? sSimulatorFrames : sFrame); }))
        run();
    const ULONGLONG now = GetTickCount64();
    while (TakeDue(sTimed, &command, [now](const Timed &t) { return t.due <= now; })) run();
}

// "<number> <rest>": the number (decimal, or hex with 0x), and `rest` past the spaces.
uint32_t TakeNumber(const std::string &text, std::string *rest)
{
    char *end = nullptr;
    const unsigned long number = std::strtoul(text.c_str(), &end, 0);
    while (*end == ' ') ++end;
    *rest = end;
    return static_cast<uint32_t>(number);
}

void ScheduleAt(uint32_t frame, const std::string &command)
{
    if (frame <= sFrame) Log("control: frame %u: \"%s\" asked for frame %u, already past", sFrame, command.c_str(), frame);
    sScheduled.push_back({frame, command, false});
    Log("control: frame %u: \"%s\" scheduled for frame %u", sFrame, command.c_str(), frame);
}

void AtFrame(const std::string &args)
{
    std::string command;
    const uint32_t frame = TakeNumber(args, &command);
    ScheduleAt(frame, command);
}

void AfterFrames(const std::string &args)
{
    std::string command;
    const uint32_t frames = TakeNumber(args, &command);
    ScheduleAt(sFrame + frames, command);
}

void AfterTime(const std::string &args)
{
    std::string command;
    const uint32_t ms = TakeNumber(args, &command);
    sTimed.push_back({GetTickCount64() + ms, command});
    Log("control: frame %u: \"%s\" scheduled %u ms from now", sFrame, command.c_str(), ms);
}

void AfterSimFrames(const std::string &args)
{
    std::string command;
    const uint32_t frame = sSimulatorFrames + TakeNumber(args, &command);
    CountSimulatorFrames();
    sScheduled.push_back({frame, command, true});
    Log("control: frame %u: \"%s\" scheduled for simulator frame %u", sFrame, command.c_str(), frame);
}

// ---------------------------------------------------------------------------------------------
// Input, posted to the window as the player's would arrive.

LPARAM ClientPoint(const std::string &args)
{
    char *end = nullptr;
    const long x = std::strtol(args.c_str(), &end, 0);
    return MAKELPARAM(x, std::strtol(end, nullptr, 0));
}

void Click(const std::string &args)
{
    PostMessageW(sWindow, WM_MOUSEMOVE, 0, ClientPoint(args));
    sScheduled.push_back({sFrame + 2, "mousedown " + args, false});
    sScheduled.push_back({sFrame + 4, "mouseup " + args, false});
}

void MouseDown(const std::string &args) { PostMessageW(sWindow, WM_LBUTTONDOWN, MK_LBUTTON, ClientPoint(args)); }
void MouseUp(const std::string &args) { PostMessageW(sWindow, WM_LBUTTONUP, 0, ClientPoint(args)); }

void PostKey(UINT message, const std::string &args, LPARAM flags)
{
    const UINT key = static_cast<UINT>(std::strtoul(args.c_str(), nullptr, 0));
    PostMessageW(sWindow, message, key, flags | static_cast<LPARAM>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16);
}

void Key(const std::string &args)
{
    PostKey(WM_KEYDOWN, args, 1); // repeat count 1
    sScheduled.push_back({sFrame + 2, "keyup " + args, false});
}

void KeyUp(const std::string &args) { PostKey(WM_KEYUP, args, static_cast<LPARAM>(0xc0000001)); } // was down, now released

void Type(const std::string &args)
{
    for (const unsigned char character : args) PostMessageW(sWindow, WM_CHAR, character, 1);
    Log("control: typed %zu characters (frame %u)", args.size(), sFrame);
}

// ---------------------------------------------------------------------------------------------
// The game's own requests.

constexpr uint32_t kMessageRequestLot = 0x2bea2063;
constexpr uint32_t kMessageRequestQuit = 0x4beb45bb;
constexpr uint32_t kQuitWithoutDialogOrSave = 0x40000; // cTSGameStateController::Quit's flags

void LoadLot(const std::string &args)
{
    uint32_t data1 = 0x3000; // the lot dialog's
    std::string spec = args;
    if (!args.empty() && std::isdigit(static_cast<unsigned char>(args[0]))) {
        std::string rest;
        const uint32_t lot = TakeNumber(args, &rest);
        if (!rest.empty()) data1 = TakeNumber(rest, &rest);
        spec = "*" + std::to_string(lot);
        Log("control: loadlot %u (value 0 = 0x%x)", lot, data1);
    } else {
        Log("control: loadlot \"%s\" (value 0 = 0x%x)", spec.c_str(), data1);
    }
    if (PostGameMessage(kMessageRequestLot, data1, static_cast<uint32_t>(-1), spec.c_str())) Log("control: loadlot posted");
    else Log("control: loadlot: no message server yet");
}

void Post(const std::string &args)
{
    std::string rest;
    const uint32_t id = TakeNumber(args, &rest);
    const uint32_t data1 = TakeNumber(rest, &rest), data2 = TakeNumber(rest, &rest);
    Log("control: post 0x%08x (values 0x%x, 0x%x)", id, data1, data2);
    if (PostGameMessage(id, data1, data2)) Log("control: post done");
    else Log("control: post: no message server yet");
}

// The request the options panel's Quit posts once confirmed: cTSGameStateController::DoMessage hands its value to Quit, which
// leaves the lot or neighbourhood first. Before there is a controller to take it, the framework is told directly.
void Quit(const std::string &args)
{
    const uint32_t flags = args.empty() ? kQuitWithoutDialogOrSave : static_cast<uint32_t>(std::strtoul(args.c_str(), nullptr, 0));
    Log("control: quit: posting the game's quit request 0x%08x (value 0x%x) at frame %u", kMessageRequestQuit, flags, sFrame);
    if (GameState() && PostGameMessage(kMessageRequestQuit, flags, std::nullopt)) {
        Log("control: quit posted");
    } else {
        Log("control: quit: no game state controller yet; asking the framework");
        RZFramework()->Quit(0);
    }
}

// ---------------------------------------------------------------------------------------------
// The window tree. Areas are the UI's own units, relative to the parent; the game scales the root's size to the client area.

struct Window {
    cIGZWin *win = nullptr;
    uint32_t id = 0;
    int32_t left = 0, top = 0, right = 0, bottom = 0; // relative to the root
    bool shown = false, enabled = false;              // shown: it and every window above it
};
using Path = std::vector<uint32_t>; // ids, each a child of the one before

constexpr uint32_t kEveryChild = 0x22ba0121; // cIGZWin::VisitChildren: all of them, as cIGZWin
constexpr uint32_t kVisible = 1, kEnabled = 2; // cIGZWin::IsFlagSet

cRZAutoRefCount<cIGZWinMgr> WindowManager() { return Service<cIGZWinMgr>(cGZWinMgrBase::kServiceId, 0x5a4); }

cIGZWin *RootWindow()
{
    const auto manager = WindowManager();
    return manager.Get() ? dynamic_cast<cIGZWin *>(manager->GetMainWindow()) : nullptr;
}

std::string ClassName(const cIGZWin *win)
{
    const std::string decorated = typeid(*win).raw_name() + 4; // after ".?AV"
    return decorated.substr(0, decorated.find("@@"));
}

// cGZWin's own caption: a text edit's GetCaption answers its text instead.
std::string Caption(const cIGZWin *win)
{
    auto *const window = dynamic_cast<cGZWin *>(const_cast<cIGZWin *>(win));
    return window ? window->cGZWin::GetCaption()->ToChar() : "";
}

cGZWinBtn *AsButton(cIGZWin *win) { return dynamic_cast<cGZWinBtn *>(win); }

Window Read(cIGZWin *win, const Window *parent)
{
    int32_t area[4];
    win->GetArea(area);
    Window w{win, win->GetID()};
    w.enabled = win->IsFlagSet(kEnabled);
    w.shown = win->IsFlagSet(kVisible) && (!parent || parent->shown);
    const int32_t x = parent ? parent->left : -area[0], y = parent ? parent->top : -area[1];
    w.left = x + area[0], w.top = y + area[1], w.right = x + area[2], w.bottom = y + area[3];
    return w;
}

std::optional<Window> Root()
{
    cIGZWin *const root = RootWindow();
    return root ? std::optional(Read(root, nullptr)) : std::nullopt;
}

std::vector<Window> Children(const Window &parent)
{
    std::vector<cIGZWin *> children;
    const cIGZWin::ChildVisitor collect = [](cIGZWin *, uint32_t, void *child, void *list) {
        static_cast<std::vector<cIGZWin *> *>(list)->push_back(static_cast<cIGZWin *>(child));
        return true;
    };
    parent.win->VisitChildren(kEveryChild, collect, &children);
    std::vector<Window> out;
    for (cIGZWin *const child : children) out.push_back(Read(child, &parent));
    return out;
}

// Every shown window below `under`, in tree order.
template <class Visit> void VisitShown(const Window &under, const Visit &visit)
{
    for (const Window &child : Children(under)) {
        if (!child.shown) continue;
        visit(child);
        VisitShown(child, visit);
    }
}

// The window the path's ids from `at` on lead to, starting at `from` (which has the id before).
std::optional<Window> Follow(const Window &from, const Path &path, size_t at)
{
    if (at == path.size()) return from;
    for (const Window &child : Children(from)) {
        if (!child.shown || child.id != path[at]) continue;
        if (const auto found = Follow(child, path, at + 1)) return found;
    }
    return std::nullopt;
}

// The first shown window the path names, its first id anywhere below the root; `matches` counts them all.
std::optional<Window> Find(const Path &path, uint32_t *matches = nullptr)
{
    std::optional<Window> first;
    uint32_t count = 0;
    if (const auto root = Root(); root && !path.empty()) {
        VisitShown(*root, [&](const Window &head) {
            if (head.id != path[0]) return;
            const auto found = Follow(head, path, 1);
            if (found && count++ == 0) first = found;
        });
    }
    if (matches) *matches = count;
    return first;
}

// "<hex>/<hex>/... <rest>"; false when it doesn't start with a path.
bool ParsePath(const std::string &text, Path *path, std::string *rest)
{
    path->clear();
    const char *p = text.c_str();
    for (;;) {
        char *end = nullptr;
        const unsigned long id = std::strtoul(p, &end, 16);
        if (end == p) return false;
        path->push_back(static_cast<uint32_t>(id));
        p = end;
        if (*p != '/') break;
        ++p;
    }
    if (*p && *p != ' ') return false;
    while (*p == ' ') ++p;
    *rest = p;
    return true;
}

std::string PathText(const Path &path)
{
    std::string text;
    for (const uint32_t id : path) {
        char part[16];
        std::snprintf(part, sizeof part, text.empty() ? "%x" : "/%x", id);
        text += part;
    }
    return text;
}

POINT ClientCentre(const Window &w)
{
    double scaleX = 1, scaleY = 1;
    RECT client = {};
    const auto root = Root();
    if (root && root->right > 0 && root->bottom > 0 && GetClientRect(sWindow, &client) && client.right > 0 && client.bottom > 0) {
        scaleX = double(client.right) / root->right;
        scaleY = double(client.bottom) / root->bottom;
    }
    return {std::lround((w.left + w.right) * 0.5 * scaleX), std::lround((w.top + w.bottom) * 0.5 * scaleY)};
}

void LogWindow(const char *what, const Path &path, const Window &w, uint32_t matches)
{
    const POINT centre = ClientCentre(w);
    Log("control: %s %s: %s id %x ui %d,%d-%d,%d centre %ld,%ld%s%s%s (%u match%s)", what, PathText(path).c_str(),
        ClassName(w.win).c_str(), w.id, w.left, w.top, w.right, w.bottom, centre.x, centre.y, w.shown ? "" : " hidden",
        w.enabled ? "" : " disabled", AsButton(w.win) ? " button" : "", matches, matches == 1 ? "" : "es");
}

// What releasing the left button over it runs.
void PressButton(cGZWinBtn *button)
{
    cIGZWinBtn *const face = button;
    face->SetStyle(cIGZWinBtn::kStyleOn, face->IsOn() ? 0 : 1);
    button->NotifyToggled();
}

std::vector<Window> ShownButtons(const Window &under)
{
    std::vector<Window> buttons;
    VisitShown(under, [&buttons](const Window &w) {
        if (AsButton(w.win)) buttons.push_back(w);
    });
    return buttons;
}

void LogButtons(const std::string &what, const Window &under)
{
    const std::vector<Window> buttons = ShownButtons(under);
    Log("control: %s: %zu shown buttons under %x", what.c_str(), buttons.size(), under.id);
    for (const Window &b : buttons) {
        const POINT centre = ClientCentre(b);
        Log("control:   button %x %s centre %ld,%ld%s", b.id, ClassName(b.win).c_str(), centre.x, centre.y,
            b.enabled ? "" : " disabled");
    }
}

// The window a command's path names. Logs why when there is none.
std::optional<Window> Named(const char *word, const std::string &args, Path *path, std::string *rest, uint32_t *matches)
{
    if (!ParsePath(args, path, rest)) {
        Log("control: \"%s %s\": no window path (hex ids joined by '/')", word, args.c_str());
        return std::nullopt;
    }
    const auto found = Find(*path, matches);
    if (!found) Log("control: %s %s: no shown window (frame %u)", word, PathText(*path).c_str(), sFrame);
    return found;
}

void FindWin(const std::string &args)
{
    Path path;
    std::string rest;
    uint32_t matches = 0;
    if (const auto w = Named("findwin", args, &path, &rest, &matches)) LogWindow("findwin", path, *w, matches);
}

void ClickWin(const std::string &args)
{
    Path path;
    std::string rest;
    uint32_t matches = 0;
    const auto w = Named("clickwin", args, &path, &rest, &matches);
    if (!w) return;
    LogWindow("clickwin", path, *w, matches);
    const POINT centre = ClientCentre(*w);
    Click(std::to_string(centre.x) + " " + std::to_string(centre.y));
}

void Press(const std::string &args)
{
    Path path;
    std::string option;
    uint32_t matches = 0;
    const auto w = Named("press", args, &path, &option, &matches);
    if (!w) return;
    const bool clicked = option == "clicked"; // the right button's notification instead
    if (!option.empty() && !clicked)
        Log("control: press %s: unknown option \"%s\" (only \"clicked\")", PathText(path).c_str(), option.c_str());
    cGZWinBtn *const button = AsButton(w->win);
    if (!w->enabled) {
        LogWindow("press: disabled, not pressed:", path, *w, matches);
    } else if (!button) {
        LogWindow("press: not a button:", path, *w, matches);
    } else {
        // Described first: what the button does may destroy it.
        LogWindow(clicked ? "press (clicked)" : "press", path, *w, matches);
        if (clicked) button->NotifyClicked();
        else PressButton(button);
    }
}

void Buttons(const std::string &args)
{
    Path path;
    std::string rest;
    if (const auto w = Named("buttons", args, &path, &rest, nullptr)) LogButtons("buttons " + PathText(path), *w);
}

void CaptionOf(const std::string &args)
{
    Path path;
    std::string rest;
    if (const auto w = Named("caption", args, &path, &rest, nullptr))
        Log("control: caption %s: \"%s\" (frame %u, sim frame %u)", PathText(path).c_str(), Caption(w->win).c_str(), sFrame,
            sSimulatorFrames);
}

// The window manager's modal window, and how many are nested. A dismissed dialog can stay its modal window, hidden.
std::optional<Window> ModalWindow(uint32_t *depth)
{
    *depth = 0;
    const auto manager = WindowManager();
    auto *const base = dynamic_cast<cGZWinMgrBase *>(manager.Get());
    if (!base) return std::nullopt;
    *depth = manager->GetModalDepth();
    auto *const modal = dynamic_cast<cIGZWin *>(base->mModal.Get());
    const auto root = Root();
    if (!modal || !root) return std::nullopt;
    std::vector<Window> pending{*root}; // hidden windows too, for its place on the screen
    while (!pending.empty()) {
        const Window w = pending.back();
        pending.pop_back();
        if (w.win == modal) return w;
        for (const Window &child : Children(w)) pending.push_back(child);
    }
    return Read(modal, nullptr);
}

void Modal(const std::string &)
{
    uint32_t depth;
    const auto modal = ModalWindow(&depth);
    if (!modal) {
        Log("control: modal: none (depth %u, frame %u)", depth, sFrame);
        return;
    }
    Log("control: modal: depth %u, %s id %x ui %d,%d-%d,%d%s (frame %u)", depth, ClassName(modal->win).c_str(), modal->id,
        modal->left, modal->top, modal->right, modal->bottom, modal->shown ? "" : " hidden", sFrame);
    LogButtons("modal", *modal);
}

void Dismiss(const std::string &args)
{
    uint32_t depth;
    const auto modal = ModalWindow(&depth);
    if (!modal || !modal->shown) {
        Log("control: dismiss: no shown modal window (depth %u, frame %u)", depth, sFrame);
        return;
    }
    LogButtons("dismiss", *modal);
    std::vector<Window> buttons = ShownButtons(*modal);
    std::erase_if(buttons, [](const Window &b) { return !b.enabled; });
    if (!args.empty()) {
        const uint32_t wanted = static_cast<uint32_t>(std::strtoul(args.c_str(), nullptr, 16));
        std::erase_if(buttons, [wanted](const Window &b) { return b.id != wanted; });
    } else if (buttons.size() > 1) { // which one closes it is the dialog's business: the scenario names it
        Log("control: dismiss: modal %x has %zu enabled buttons; name one (dismiss <id>)", modal->id, buttons.size());
        return;
    }
    if (buttons.empty()) {
        Log("control: dismiss: no %s button in modal %x", args.empty() ? "shown, enabled" : "such enabled", modal->id);
        return;
    }
    Log("control: dismiss: pressed %x of modal %s id %x (frame %u)", buttons[0].id, ClassName(modal->win).c_str(), modal->id, sFrame);
    PressButton(AsButton(buttons[0].win));
}

void WinTree(const std::string &label)
{
    cIGZWin *const root = RootWindow();
    if (!root) {
        Log("control: wintree: no window manager yet (frame %u)", sFrame);
        return;
    }
    const wintree::Probe probe{[](const void *win) { return win != nullptr; },
                               [](const void *win) { return ClassName(static_cast<const cIGZWin *>(win)); },
                               [](const void *win) { return Caption(static_cast<const cIGZWin *>(win)); }};
    std::string text;
    const uint32_t count = wintree::Dump(root, probe, text);
    FILE *const file = _wfsopen((sDirectory + L"ts2wintree.txt").c_str(), L"ab", _SH_DENYNO);
    if (!file) {
        Log("control: wintree: cannot open ts2wintree.txt");
        return;
    }
    std::fprintf(file, "wintree %u %s windows=%u\n", sFrame, label.empty() ? "-" : label.c_str(), count);
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
    Log("control: wintree \"%s\": %u windows under %s (frame %u, ts2wintree.txt)", label.c_str(), count, ClassName(root).c_str(),
        sFrame);
}

// ---------------------------------------------------------------------------------------------
// Commands that wait for a window.

struct WindowWait {
    enum class For { Shown, Gone, Modal } kind;
    Path path;
    std::string command;
    uint32_t since;             // the frame it was asked at
    bool every = false;         // everywin: again each time it is shown
    uint32_t held = 0;          // ticks in a row it has been so
    uint32_t notBefore = 0;     // everywin: the frame the next run may count from
    uint32_t runs = 0;
};
inline std::vector<WindowWait> sWindowWaits;

constexpr uint32_t kHeldTicks = 3, kEveryGapFrames = 30;

bool Holds(const WindowWait &wait)
{
    if (sFrame < wait.notBefore) return false;
    if (wait.kind == WindowWait::For::Modal) {
        uint32_t depth;
        const auto modal = ModalWindow(&depth);
        return modal && modal->shown;
    }
    return Find(wait.path).has_value() == (wait.kind == WindowWait::For::Shown);
}

void RunWindowWaits()
{
    std::vector<WindowWait> due;
    for (WindowWait &wait : sWindowWaits) {
        wait.held = Holds(wait) ? wait.held + 1 : 0;
        if (wait.held < kHeldTicks) continue;
        ++wait.runs;
        due.push_back(wait);
        if (wait.every) {
            wait.held = 0;
            wait.notBefore = sFrame + kEveryGapFrames;
        }
    }
    std::erase_if(sWindowWaits, [](const WindowWait &wait) { return wait.runs > 0 && !wait.every; });
    for (const WindowWait &wait : due) {
        const std::string path = PathText(wait.path);
        if (wait.every) {
            Log("control: everywin %s shown at frame %u (run %u; asked at frame %u): %s", path.c_str(), sFrame, wait.runs, wait.since,
                wait.command.c_str());
        } else {
            const char *const word = wait.kind == WindowWait::For::Shown  ? "whenwin"
                                     : wait.kind == WindowWait::For::Gone ? "whengone"
                                                                          : "whenmodal";
            Log("control: %s %s ready at frame %u (asked at frame %u): %s", word, path.c_str(), sFrame, wait.since, wait.command.c_str());
        }
        Run(wait.command);
    }
}

void WaitForWindow(const char *word, const std::string &args, WindowWait::For kind, bool every)
{
    WindowWait wait{kind, {}, {}, sFrame, every};
    if (!ParsePath(args, &wait.path, &wait.command) || wait.command.empty()) {
        Log("control: \"%s %s\": expected %s <path> <command>", word, args.c_str(), word);
        return;
    }
    Log("control: frame %u: \"%s\" waits for window %s %s%s", sFrame, wait.command.c_str(), PathText(wait.path).c_str(),
        kind == WindowWait::For::Gone ? "gone" : "shown", every ? " (each time, 30 frames apart)" : "");
    sWindowWaits.push_back(std::move(wait));
}

void WhenWin(const std::string &args) { WaitForWindow("whenwin", args, WindowWait::For::Shown, false); }
void WhenGone(const std::string &args) { WaitForWindow("whengone", args, WindowWait::For::Gone, false); }
void EveryWin(const std::string &args) { WaitForWindow("everywin", args, WindowWait::For::Shown, true); }

void ForgetWin(const std::string &args)
{
    Path path;
    std::string rest;
    if (!ParsePath(args, &path, &rest)) {
        Log("control: \"forgetwin %s\": expected forgetwin <path>", args.c_str());
        return;
    }
    const size_t ended = std::erase_if(sWindowWaits, [&path](const WindowWait &wait) { return wait.every && wait.path == path; });
    Log("control: forgetwin %s: %zu ended (frame %u)", PathText(path).c_str(), ended, sFrame);
}

void WhenModal(const std::string &command)
{
    if (command.empty()) {
        Log("control: whenmodal: no command");
        return;
    }
    sWindowWaits.push_back({WindowWait::For::Modal, {}, command, sFrame});
    Log("control: frame %u: \"%s\" waits for a modal window", sFrame, command.c_str());
}

// ---------------------------------------------------------------------------------------------
// Commands that wait for the menu, a neighbourhood or a lot to have finished loading (host/shared/loadstate.h).

struct StateWait {
    loadstate::State state;
    std::string command;
    uint32_t since;
};
inline std::vector<StateWait> sStateWaits;
inline loadstate::Watch sStateWatch;
inline std::optional<loadstate::Observation> sLastObservation;

// Whether windows with these ids hang from the root, each a shown child of the one before.
template <size_t Count> bool PathShown(const std::optional<Window> &root, const uint32_t (&ids)[Count])
{
    return root && Follow(*root, Path(ids, ids + Count), 0).has_value();
}

loadstate::Observation Observe()
{
    loadstate::Observation o;
    if (const cTSGameStateController *const state = GameState()) o.gameState = state->mModeId;
    const auto root = Root();
    o.menuUi = PathShown(root, loadstate::kMenuPath);
    o.hoodUi = PathShown(root, loadstate::kHoodPath);
    o.lotUi = PathShown(root, loadstate::kLotPath);
    o.hoodView = PathShown(root, loadstate::kHoodViewPath);
    o.simCounted = CountingSimulatorFrames();
    o.simFrames = sSimulatorFrames;
    return o;
}

void LogObservation(const char *what, const loadstate::Observation &o)
{
    Log("control: state: %s: game state 0x%08x, menu-ui %d hood-ui %d lot-ui %d hood-view %d (frame %u, sim frame %u%s)", what,
        o.gameState, o.menuUi, o.hoodUi, o.lotUi, o.hoodView, sFrame, o.simFrames, o.simCounted ? "" : ", not counted");
}

bool SameStates(const loadstate::Observation &a, const loadstate::Observation &b)
{
    return a.gameState == b.gameState && a.menuUi == b.menuUi && a.hoodUi == b.hoodUi && a.lotUi == b.lotUi && a.hoodView == b.hoodView;
}

void RunStateWaits()
{
    if (sStateWaits.empty()) { // the next wait starts counting afresh: a gap in the observations could hide a change
        sStateWatch = {};
        sLastObservation.reset();
        return;
    }
    const loadstate::Observation o = Observe();
    sStateWatch.Observe(o);
    if (!sLastObservation) LogObservation("watching", o);
    else if (!SameStates(*sLastObservation, o)) LogObservation("changed", o);
    sLastObservation = o;

    std::vector<StateWait> due;
    std::copy_if(sStateWaits.begin(), sStateWaits.end(), std::back_inserter(due),
                 [](const StateWait &wait) { return sStateWatch.Ready(wait.state); });
    std::erase_if(sStateWaits, [](const StateWait &wait) { return sStateWatch.Ready(wait.state); });
    const loadstate::Watch watch = sStateWatch; // a command's nested tick may start it afresh
    for (const StateWait &wait : due) {
        Log("control: state %s ready at frame %u (sim frame %u; held %u frames, %u simulator frames; asked at frame %u): %s",
            loadstate::Name(wait.state), sFrame, o.simFrames, watch.Held(wait.state),
            wait.state == loadstate::State::Lot ? watch.LotSimFrames() : 0, wait.since, wait.command.c_str());
        Run(wait.command);
    }
}

void State(const std::string &) { LogObservation("now", Observe()); }

void WhenState(const std::string &args)
{
    loadstate::State state;
    std::string command;
    const char *error = nullptr;
    if (!loadstate::ParseWhenState(args.c_str(), &state, &command, &error)) {
        Log("control: whenstate: %s in \"whenstate %s\"", error, args.c_str());
        return;
    }
    if (state == loadstate::State::Lot) CountSimulatorFrames();
    sStateWaits.push_back({state, command, sFrame});
    Log("control: frame %u: \"%s\" waits for state %s", sFrame, command.c_str(), loadstate::Name(state));
}

// ---------------------------------------------------------------------------------------------
// The neighbourhood's camera: read, placed or held where it is, so that clicks and pictures match between runs.

struct Pose {
    nGZCompGeom::Vec3 point;
    int32_t zoom, heading;
};
inline std::optional<Pose> sPinned;
inline uint32_t sPinApplied = 0;

cITSCameraControllerManager *CameraManager()
{
    const auto system = Service<nTSSG::cITSSGSystem>(0x9a353ce8, 0xfa353cdb);
    return system.Get() ? static_cast<cITSCameraControllerManager *>(system->GetViewService()) : nullptr;
}

// Null, and said so unless `quiet`, when another camera (a lot's) or none is active.
nTSSG::cCameraNeighborhood *NeighborhoodCamera(bool quiet)
{
    cITSCameraControllerManager *const manager = CameraManager();
    cITSCameraGenericController *const active = manager ? manager->GetActiveController() : nullptr;
    auto *const camera = active ? dynamic_cast<nTSSG::cCameraNeighborhood *>(active) : nullptr;
    if (camera || quiet) return camera;
    if (!manager) Log("control: camera: no camera controller manager yet (frame %u)", sFrame);
    else if (!active) Log("control: camera: no active camera controller (frame %u)", sFrame);
    else Log("control: camera: the active camera is not the neighbourhood's (%s; frame %u)", typeid(*active).name(), sFrame);
    return nullptr;
}

void LogCamera(const char *what, const nTSSG::cCameraNeighborhood &camera)
{
    const nGZCompGeom::Vec3 &current = camera.mPoint.mCurrent, &target = camera.mPoint.mTarget;
    Log("control: %s: point %.2f %.2f %.2f (target %.2f %.2f %.2f) zoom level %d (current %.3f) heading %d (current %.3f) velocity "
        "%.2f %.2f %.2f%s%s (frame %u)",
        what, current.x, current.y, current.z, target.x, target.y, target.z, camera.mZoomLevel, camera.mZoom.mCurrent,
        camera.mHeadingIndex, camera.mMove.mCurrent, camera.mVelocityX, camera.mVelocityY, camera.mVelocityZ,
        CameraManager()->IsHeld() ? " held" : "", sPinned ? " pinned" : "", sFrame);
}

Pose TargetPose(const nTSSG::cCameraNeighborhood &camera) { return {camera.mPoint.mTarget, camera.mZoomLevel, camera.mHeadingIndex}; }

void PlaceCamera(nTSSG::cCameraNeighborhood &camera, const Pose &pose)
{
    camera.SetTargetPoint(&pose.point); // keeps it inside the terrain
    if (camera.mZoomLevel != pose.zoom) camera.SetZoomLevel(pose.zoom);
    if (camera.mHeadingIndex != pose.heading) camera.SetHeadingIndex(pose.heading);
    camera.SnapToTargets();
}

bool Near(const nGZCompGeom::Vec3 &a, const nGZCompGeom::Vec3 &b)
{
    return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z) < 0.01f;
}

// The fly-in, edge scrolling and panning all move the camera's targets: put them back.
void HoldPinnedCamera()
{
    if (!sPinned) return;
    nTSSG::cCameraNeighborhood *const camera = NeighborhoodCamera(true);
    if (!camera) return;
    if (Near(camera->mPoint.mTarget, sPinned->point) && Near(camera->mPoint.mCurrent, sPinned->point) &&
        camera->mZoomLevel == sPinned->zoom && camera->mHeadingIndex == sPinned->heading)
        return;
    PlaceCamera(*camera, *sPinned);
    if (++sPinApplied <= 20 || sPinApplied % 500 == 0)
        LogCamera(("camera pin: re-applied (" + std::to_string(sPinApplied) + ")").c_str(), *camera);
}

void Camera(const std::string &args)
{
    if (args == "unpin") {
        sPinned.reset();
        Log("control: camera unpinned (re-applied %u times; frame %u)", sPinApplied, sFrame);
        return;
    }
    nTSSG::cCameraNeighborhood *const camera = NeighborhoodCamera(false);
    if (!camera) return;
    if (args.empty()) {
        LogCamera("camera", *camera);
        return;
    }
    if (args == "snap") {
        camera->SnapToTargets();
        LogCamera("camera snapped", *camera);
        return;
    }
    const std::string word = args.substr(0, args.find(' '));
    const bool set = word == "set";
    if (!set && word != "pin") {
        Log("control: camera: unknown \"%s\" (set X Y Z [ZOOM [HEADING]], snap, pin [X Y Z ZOOM HEADING], unpin)", args.c_str());
        return;
    }
    Pose pose = TargetPose(*camera);
    const int given = std::sscanf(args.c_str() + word.size(), "%f %f %f %d %d", &pose.point.x, &pose.point.y, &pose.point.z,
                                  &pose.zoom, &pose.heading);
    if (set ? given < 3 : given > 0 && given < 5) {
        Log("control: camera %s: expected %s", word.c_str(), set ? "X Y Z [ZOOM [HEADING]]" : "nothing or X Y Z ZOOM HEADING");
        return;
    }
    PlaceCamera(*camera, pose);
    if (!set) {
        sPinned = TargetPose(*camera); // as the camera kept it
        sPinApplied = 0;
    }
    LogCamera(set ? "camera set" : "camera pinned", *camera);
}

// ---------------------------------------------------------------------------------------------
// Diagnostics.

void Mark(const std::string &label) { Log("control: mark %s (frame %u, sim frame %u)", label.c_str(), sFrame, sSimulatorFrames); }

// The framework's services with their classes, as the host's command writes them. A slot whose entry is an image address counts
// as the image's: boot_window_unmapped links those to where nothing is mapped, 0xa0000000 + RVA.
void Services(const std::string &label)
{
    auto *const framework = static_cast<gz::cCTGFramework *>(RZFramework());
    if (!framework) {
        Log("control: services: no framework yet (frame %u)", sFrame);
        return;
    }
    constexpr uintptr_t kImage = 0xa0000000;
    constexpr uint32_t kImageSize = 0x02000000;
    const services::Spaces spaces{{kImage, kImageSize, {{kImage, kImage + kImageSize}}}, services::ModuleAt(GetModuleHandleW(nullptr))};
    std::string text;
    const services::Summary summary = services::Dump(
        {&framework->mServices, &framework->mServiceById, &framework->mTickList, &framework->mIdleList}, spaces, text);
    const services::Object self = services::Inspect(framework, spaces);
    FILE *const file = _wfsopen((sDirectory + L"ts2services.txt").c_str(), L"ab", _SH_DENYNO);
    if (!file) {
        Log("control: services: cannot open ts2services.txt");
        return;
    }
    std::fprintf(file, "services %u %s framework=%s ours:0x%x\n", sFrame, label.empty() ? "-" : label.c_str(), self.className.c_str(),
                 self.faces.empty() ? 0 : self.faces[0].vtable);
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
    Log("control: services \"%s\": %u services: %u ours, %u image, %u mixed (ours with image slots), %u unknown; "
        "%u listed only; idmap %u differ%s (frame %u, ts2services.txt)",
        label.c_str(), summary.services, summary.ours, summary.image, summary.mixed, summary.unknown, summary.listedOnly,
        summary.idMapDiffer, summary.complete ? "" : "; containers not read to the end", sFrame);
}

void FrameShot(const std::string &label) { RequestFrameShot(sDirectory, label.c_str()); }
void PresentEvery(const std::string &spec) { SetPresentEvery(spec.c_str()); }
void Coverage(const std::string &label) { Log("control: coverage is off (no original functions in this program): %s", label.c_str()); }
void HostOnly(const std::string &) { Log("control: not available: an instrument of the hosted game (host/control.cpp)"); }

// TS2HOST_PRESENT_EVERY (tools/game.ps1 -FastPresent): "presentevery" from the moment there is a device.
inline std::string sPresentEvery;

void ApplyPresentEvery()
{
    if (sPresentEvery.empty() || !SetPresentEvery(sPresentEvery.c_str(), true)) return;
    Log("control: TS2HOST_PRESENT_EVERY=%s applied at frame %u", sPresentEvery.c_str(), sFrame);
    sPresentEvery.clear();
}

// ---------------------------------------------------------------------------------------------
// Running commands.

struct Command {
    const char *word;
    void (*run)(const std::string &args);
};
constexpr Command kCommands[] = {
    {"afterframes", &AfterFrames}, {"aftersimframes", &AfterSimFrames}, {"aftertime", &AfterTime}, {"atframe", &AtFrame},
    {"buttons", &Buttons}, {"camera", &Camera}, {"caption", &CaptionOf}, {"cheat", &HostOnly}, {"click", &Click},
    {"clickwin", &ClickWin}, {"clocks", &HostOnly}, {"coverage", &Coverage}, {"devlog", &HostOnly}, {"dismiss", &Dismiss},
    {"draws", &HostOnly}, {"everywin", &EveryWin}, {"findwin", &FindWin}, {"forgetwin", &ForgetWin}, {"frameclock", &HostOnly},
    {"frameshot", &FrameShot}, {"key", &Key}, {"keyup", &KeyUp}, {"loadlot", &LoadLot}, {"mark", &Mark}, {"modal", &Modal},
    {"mousedown", &MouseDown}, {"mouseup", &MouseUp}, {"post", &Post}, {"presentevery", &PresentEvery}, {"press", &Press},
    {"probe", &HostOnly}, {"quit", &Quit}, {"services", &Services}, {"simtrace", &HostOnly}, {"state", &State}, {"type", &Type},
    {"whengone", &WhenGone}, {"whenmodal", &WhenModal}, {"whenstate", &WhenState}, {"whenwin", &WhenWin}, {"wintree", &WinTree},
};

void Run(const std::string &command)
{
    const size_t space = command.find(' ');
    const std::string word = command.substr(0, space);
    const auto found = std::find_if(std::begin(kCommands), std::end(kCommands), [&word](const Command &c) { return word == c.word; });
    if (found == std::end(kCommands)) {
        Log("control: unknown command \"%s\"", command.c_str());
        return;
    }
    const size_t args = space == std::string::npos ? space : command.find_first_not_of(' ', space);
    found->run(args == std::string::npos ? "" : command.substr(args));
}

// The whole lines appended to ts2control.txt since the last call. The writer holds the file only while it writes.
std::vector<std::string> NewCommands()
{
    static long sOffset = 0;
    static std::string sPartial; // a line still being written
    std::vector<std::string> commands;
    FILE *const file = _wfsopen((sDirectory + L"ts2control.txt").c_str(), L"rb", _SH_DENYNO);
    if (!file) return commands;
    std::fseek(file, sOffset, SEEK_SET);
    char buffer[4096];
    while (const size_t read = std::fread(buffer, 1, sizeof buffer, file)) sPartial.append(buffer, read);
    sOffset = std::ftell(file);
    std::fclose(file);
    for (size_t end; (end = sPartial.find('\n')) != std::string::npos; sPartial.erase(0, end + 1)) {
        std::string line = sPartial.substr(0, end);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) commands.push_back(line);
    }
    return commands;
}

inline std::vector<std::string> sReceived; // read, not yet run

void ReceiveCommands()
{
    static ULONGLONG sNextLook = 0;
    const ULONGLONG now = GetTickCount64();
    if (now >= sNextLook) {
        sNextLook = now + 100;
        if (!sWindow) {
            EnumWindows(&FindGameWindow, reinterpret_cast<LPARAM>(&sWindow));
            if (sWindow) Log("control: window %p found", static_cast<void *>(sWindow));
        }
        if (sWindow) {
            const std::vector<std::string> commands = NewCommands();
            sReceived.insert(sReceived.end(), commands.begin(), commands.end());
        }
    }
    while (!sReceived.empty()) {
        const std::string command = sReceived.front();
        sReceived.erase(sReceived.begin());
        Log("control: frame %u: command \"%s\"", sFrame, command.c_str());
        Run(command);
    }
}

// Once per framework tick, before the services' turns.
void OnTick()
{
    ++sFrame;
    ReceiveCommands();
    RunDue();
    ApplyPresentEvery();
    RunStateWaits();
    RunWindowWaits();
    HoldPinnedCamera();
}

// ---------------------------------------------------------------------------------------------
// The start and the end.

// The game's two single-instance mutexes under names of this instance's own, as the host gives a hosted game's
// (src/platform/Instance.h): another instance, or the player's own game, may be running. Our import table's entry for
// CreateMutexA is what the game's code calls through.
inline int sInstance = 0;
inline decltype(&CreateMutexA) sCreateMutex = nullptr;

HANDLE WINAPI CreateInstanceMutex(LPSECURITY_ATTRIBUTES attributes, BOOL owner, LPCSTR name)
{
    std::string renamed;
    if (!instance::MutexNameForInstance(name, sInstance, renamed)) return sCreateMutex(attributes, owner, name);
    Log("instance %d: mutex \"%s\" is \"%s\"", sInstance, name, renamed.c_str());
    return sCreateMutex(attributes, owner, renamed.c_str());
}

void SeparateMutexes()
{
    auto *const program = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
    const auto *const headers =
        reinterpret_cast<const IMAGE_NT_HEADERS *>(program + reinterpret_cast<const IMAGE_DOS_HEADER *>(program)->e_lfanew);
    const IMAGE_DATA_DIRECTORY &imports = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];
    auto *const first = reinterpret_cast<decltype(&CreateMutexA) *>(program + imports.VirtualAddress);
    auto *const last = first + imports.Size / sizeof *first;
    sCreateMutex = &CreateMutexA; // read from that same entry
    auto *const entry = std::find(first, last, sCreateMutex);
    DWORD protection;
    if (entry == last || !VirtualProtect(entry, sizeof *entry, PAGE_READWRITE, &protection)) {
        Log("instance %d: the mutex import was not found; another game running would stop this one", sInstance);
        return;
    }
    *entry = &CreateInstanceMutex;
    VirtualProtect(entry, sizeof *entry, protection, &protection);
}

void DeleteOldCommands()
{
    const std::wstring path = sDirectory + L"ts2control.txt";
    WIN32_FILE_ATTRIBUTE_DATA file;
    FILETIME started, exited, kernel, user;
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &file) &&
        GetProcessTimes(GetCurrentProcess(), &started, &exited, &kernel, &user) &&
        CompareFileTime(&file.ftLastWriteTime, &started) < 0)
        DeleteFileW(path.c_str());
}

// Everything the program prints from here on goes to ts2host.log, a write at a time.
void OpenLog()
{
    _wfreopen(L"NUL", L"w", stderr); // started without a console, neither stream has a file to redirect
    _wfreopen((sDirectory + L"ts2host.log").c_str(), L"w", stdout);
    _dup2(_fileno(stdout), _fileno(stderr));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
}

// Call only after the sandbox check: this is the program's first write.
void StartIfRequested()
{
    const char *const requested = std::getenv("TS2_BOOT_CONTROL");
    if (!requested || std::strcmp(requested, "1") != 0) return;
    wchar_t program[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    sDirectory = program;
    sDirectory.erase(sDirectory.rfind(L'\\') + 1);
    if (const size_t game = sDirectory.rfind(L"\\game-"); game != std::wstring::npos) sInstance = _wtoi(&sDirectory[game + 6]);
    sActive = true;
    DeleteOldCommands();
    DeleteFileW((sDirectory + L"ts2exit.txt").c_str());
    OpenLog();
    Log("control: boot_window, instance %d, without the game's image", sInstance);
    SeparateMutexes();
    if (const char *const every = std::getenv("TS2HOST_PRESENT_EVERY"); every && *every) sPresentEvery = every;
}

// The code the program is about to end with. tools/game.ps1 waits for the process and has the last word: a crash on the way
// out comes after this.
void RecordExit(int code)
{
    if (!sActive) return;
    if (FILE *const file = _wfsopen((sDirectory + L"ts2exit.txt").c_str(), L"w", _SH_DENYNO)) {
        std::fprintf(file, "exit code %d (0x%08X)\n", code, static_cast<unsigned>(code));
        std::fclose(file);
    }
}

} // namespace bootcontrol

// hook/log.h: the host's log line. One write, so that lines of several threads don't mix and a reader sees whole ones.
void Log(const char *format, ...)
{
    if (!bootcontrol::sActive) return;
    SYSTEMTIME now;
    GetLocalTime(&now);
    char line[1024];
    const int start = std::snprintf(line, sizeof line, "%02u:%02u:%02u.%03u ", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    va_list values;
    va_start(values, format);
    std::vsnprintf(line + start, sizeof line - start - 1, format, values); // room for the line's end
    va_end(values);
    const size_t length = std::strlen(line);
    line[length] = '\n';
    std::fwrite(line, 1, length + 1, stdout);
}
