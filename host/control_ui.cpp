// Window commands (docs/ui-testing.md, "Command entry"): find a window of the game's UI by its id path and act on it
// through the game's own handlers, or wait for it, instead of clicking at fixed pixels.
//
//   findwin <path>            log the window a path names: class, client box and centre, shown/enabled, button or not
//   clickwin <path>           the "click" command at the window's client centre (a posted mouse move, down and up)
//   press <path> [clicked]    a button's own click handling, without the mouse: what its left-button release runs
//                             (cGZWinBtn: the "on" style bit flipped through cIGZWinBtn slot 5, then slot 51
//                             NotifyToggled, which posts 0x287259f6 with the button id to its target); "clicked" runs
//                             slot 52 NotifyClicked instead (0x287259f0, the right-button path). Only shown, enabled
//                             buttons are pressed.
//   whenwin <path> <command>  <command> once the window is shown (held 3 ticks; the path re-resolved each tick)
//   whengone <path> <command> <command> once no shown window matches the path (held 3 ticks)
//   everywin <path> <command> as whenwin, but re-armed after each run (at least 30 frames apart): a dialog of several
//                             steps (the lot tutorial) or one that comes back; "forgetwin <path>" ends it
//   modal                     log the window manager's modal depth and its modal window (class, id, path, buttons)
//   whenmodal <command>       <command> once a shown modal window is up (held 3 ticks; a dismissed dialog can stay
//                             the manager's modal window, hidden: that one counts as none)
//   dismiss [id]              press a button of the modal window: the one with this id (hex), else its only shown,
//                             enabled button (with several, none: the scenario names one; every candidate is logged)
//   buttons <path>            log the shown buttons under a window (id path, enabled, centre)
//   caption <path>            log a window's caption (e.g. the live puck's clock 480e8304/77d986a1/37d82a93, which
//                             shows the speed buttons at work). Host log only: captions are player-facing text
//
// A path is hex window ids joined by '/': the first anywhere in the shown tree (below the game's top window, the root
// above the focused window as "wintree" walks), each later one a shown child of the one before. Where several windows
// match, the first in tree order is taken (the count is logged). tools/wintree.py prints paths from a "wintree" dump.
//
// What is read and called (cIGZWin slots as host/shared/wintree.h; all guarded): GetArea, GetID, IsFlagSet,
// EnumChildren. Client coordinates scale the UI's units by client size / root size (the root window's area is the
// UI's design size; the game scales it to the client area). The window manager (cGZWinMgrW32, ours, src/gz/
// cGZWinMgrW32.h) is the object cached at 0x10f51ac: GetModalDepth (slot 44) and its modal window (mModal, +0x3c, read
// directly: the interface has no getter).
#include "control.h"

#include "shared/wintree.h"

#include "game/game.h"
#include "hook/log.h"

#define NOMINMAX
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kManagerGlobal = 0x10f51ac;
constexpr int kManagerGetModalDepth = 44;
constexpr uint32_t kManagerModalOffset = 0x3c;

// cIGZWinBtn slots (src/ui/cGZWinBtn.h).
constexpr int kBtnSetStyle = 5, kBtnIsOn = 8, kBtnNotifyToggled = 51, kBtnNotifyClicked = 52;
constexpr uint32_t kStyleOn = 1;

constexpr uint32_t kHeldTicks = 3;

template <typename Fn> Fn Slot(void *object, int slot) { return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot]); }

using EnumCallback = bool(__cdecl *)(void *parent, uint32_t id, void *child, void *data);

bool __cdecl Collect(void *, uint32_t, void *child, void *data)
{
    static_cast<std::vector<void *> *>(data)->push_back(child);
    return true;
}

struct Node {
    void *win = nullptr;
    uint32_t id = 0;
    int32_t abs[4] = {}; // UI units, relative to the root
    bool shown = false, enabled = false;
};

bool ReadNode(void *win, const Node *parent, Node *out)
{
    if (!GameIsWindow(win)) return false;
    __try {
        int32_t area[4];
        Slot<void(__thiscall *)(void *, int32_t *)>(win, wintree::kGetArea)(win, area);
        out->win = win;
        out->id = Slot<uint32_t(__thiscall *)(void *)>(win, wintree::kGetId)(win);
        const bool visible = Slot<bool(__thiscall *)(void *, uint32_t)>(win, wintree::kIsFlagSet)(win, 1);
        out->enabled = Slot<bool(__thiscall *)(void *, uint32_t)>(win, wintree::kIsFlagSet)(win, 2);
        if (parent) {
            out->abs[0] = parent->abs[0] + area[0];
            out->abs[1] = parent->abs[1] + area[1];
            out->abs[2] = parent->abs[0] + area[2];
            out->abs[3] = parent->abs[1] + area[3];
            out->shown = parent->shown && visible;
        } else { // the root: its area's size is the UI's
            out->abs[0] = 0;
            out->abs[1] = 0;
            out->abs[2] = area[2] - area[0];
            out->abs[3] = area[3] - area[1];
            out->shown = visible;
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool Enumerate(void *win, std::vector<void *> *raw)
{
    __try {
        Slot<bool(__thiscall *)(void *, uint32_t, EnumCallback, void *)>(win, wintree::kEnumChildren)(win, wintree::kEnumAll,
                                                                                                    &Collect, raw);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

std::vector<Node> Children(const Node &parent)
{
    std::vector<void *> raw;
    if (!Enumerate(parent.win, &raw)) raw.clear();
    std::vector<Node> out;
    for (void *child : raw) {
        Node n;
        if (ReadNode(child, &parent, &n)) out.push_back(n);
    }
    return out;
}

bool ParsePath(const char *text, std::vector<uint32_t> *ids, const char **rest)
{
    ids->clear();
    const char *p = text;
    while (*p == ' ') ++p;
    for (;;) {
        char *end = nullptr;
        const unsigned long id = std::strtoul(p, &end, 16);
        if (end == p) return false;
        ids->push_back(static_cast<uint32_t>(id));
        p = end;
        if (*p != '/') break;
        ++p;
    }
    if (*p && *p != ' ') return false;
    while (*p == ' ') ++p;
    if (rest) *rest = p;
    return true;
}

// The shown windows with ids[0] anywhere below `node` (tree order), then the chain from each; the first full match.
void Search(const Node &node, const std::vector<uint32_t> &ids, std::vector<Node> *heads, int depth)
{
    if (depth > wintree::kMaxDepth) return;
    for (const Node &child : Children(node)) {
        if (!child.shown) continue;
        if (child.id == ids[0]) heads->push_back(child);
        Search(child, ids, heads, depth + 1);
    }
}

bool Chain(const Node &head, const std::vector<uint32_t> &ids, size_t at, Node *out)
{
    if (at == ids.size()) {
        *out = head;
        return true;
    }
    for (const Node &child : Children(head))
        if (child.shown && child.id == ids[at] && Chain(child, ids, at + 1, out)) return true;
    return false;
}

bool Root(Node *root)
{
    void *top = GameTopWindow();
    return top && ReadNode(top, nullptr, root);
}

// The first match of `ids` below the top window; *matches counts every full match.
bool Find(const std::vector<uint32_t> &ids, Node *out, uint32_t *matches = nullptr)
{
    Node root;
    if (ids.empty() || !Root(&root)) return false;
    std::vector<Node> heads;
    Search(root, ids, &heads, 0);
    uint32_t count = 0;
    for (const Node &head : heads) {
        Node hit;
        if (Chain(head, ids, 1, &hit)) {
            if (count++ == 0) *out = hit;
        }
    }
    if (matches) *matches = count;
    return count > 0;
}

void ClientCentre(const Node &n, long *x, long *y)
{
    Node root;
    int cw = 0, ch = 0;
    if (ControlClientSize(&cw, &ch) && Root(&root) && root.abs[2] > 0 && root.abs[3] > 0) {
        const double sx = static_cast<double>(cw) / root.abs[2], sy = static_cast<double>(ch) / root.abs[3];
        *x = static_cast<long>((n.abs[0] + n.abs[2]) * 0.5 * sx + 0.5);
        *y = static_cast<long>((n.abs[1] + n.abs[3]) * 0.5 * sy + 0.5);
    } else {
        *x = (n.abs[0] + n.abs[2]) / 2;
        *y = (n.abs[1] + n.abs[3]) / 2;
    }
}

std::string PathText(const std::vector<uint32_t> &ids)
{
    std::string s;
    char part[16];
    for (size_t i = 0; i < ids.size(); ++i) {
        std::snprintf(part, sizeof(part), i ? "/%x" : "%x", ids[i]);
        s += part;
    }
    return s;
}

void *ButtonFace(void *win) { return GameFaceOf(win, ".?AVcIGZWinBtn@@"); }

void LogNode(const char *what, const char *path, const Node &n, uint32_t matches)
{
    long x, y;
    ClientCentre(n, &x, &y);
    Log("control: %s %s: %s id %x ui %d,%d-%d,%d centre %ld,%ld%s%s%s (%u match%s)", what, path, GameWindowClass(n.win).c_str(), n.id,
        n.abs[0], n.abs[1], n.abs[2], n.abs[3], x, y, n.shown ? "" : " hidden", n.enabled ? "" : " disabled",
        ButtonFace(n.win) ? " button" : "", matches, matches == 1 ? "" : "es");
}

// Presses a button: false when `win` isn't one.
bool PressButton(void *win, bool clicked, DWORD *fault)
{
    void *btn = ButtonFace(win);
    if (!btn) return false;
    __try {
        if (clicked) {
            Slot<bool(__thiscall *)(void *)>(btn, kBtnNotifyClicked)(btn);
        } else {
            const bool on = Slot<bool(__thiscall *)(void *)>(btn, kBtnIsOn)(btn);
            Slot<bool(__thiscall *)(void *, uint32_t, uint32_t)>(btn, kBtnSetStyle)(btn, kStyleOn, on ? 0 : 1);
            Slot<bool(__thiscall *)(void *)>(btn, kBtnNotifyToggled)(btn);
        }
        *fault = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *fault = GetExceptionCode();
    }
    return true;
}

void *ModalWindow(uint32_t *depth)
{
    __try {
        void *manager = *GameAddress<void *>(kManagerGlobal);
        if (!manager) return nullptr;
        *depth = Slot<uint32_t(__thiscall *)(void *)>(manager, kManagerGetModalDepth)(manager);
        void *modal = *reinterpret_cast<void **>(static_cast<uint8_t *>(manager) + kManagerModalOffset);
        if (!modal) return nullptr;
        if (GameIsWindow(modal)) return modal;
        return GameFaceOf(modal, ".?AVcIGZWin@@");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

// The modal window as a node (absolute area from the root down), found in the shown tree; false when there is none.
bool ModalNode(Node *out, uint32_t *depth)
{
    *depth = 0;
    void *modal = ModalWindow(depth);
    if (!modal) return false;
    Node root;
    if (!Root(&root)) return false;
    // Walk the tree for the window object itself (areas are relative, so the walk computes its absolute box).
    std::vector<Node> stack{root};
    while (!stack.empty()) {
        Node n = stack.back();
        stack.pop_back();
        if (n.win == modal) {
            *out = n;
            return true;
        }
        for (const Node &c : Children(n)) stack.push_back(c);
    }
    // Not under the top window: read it alone (its box then relative to its parent).
    return ReadNode(modal, nullptr, out);
}

void Buttons(const Node &under, std::vector<Node> *out, int depth = 0)
{
    if (depth > wintree::kMaxDepth) return;
    for (const Node &c : Children(under)) {
        if (!c.shown) continue;
        if (ButtonFace(c.win)) out->push_back(c);
        Buttons(c, out, depth + 1);
    }
}

void LogButtons(const char *what, const Node &under)
{
    std::vector<Node> list;
    Buttons(under, &list);
    Log("control: %s: %zu shown buttons under %x", what, list.size(), under.id);
    for (const Node &b : list) {
        long x, y;
        ClientCentre(b, &x, &y);
        Log("control:   button %x %s centre %ld,%ld%s", b.id, GameWindowClass(b.win).c_str(), x, y, b.enabled ? "" : " disabled");
    }
}

struct Waiting {
    enum Kind { Shown, Gone, Modal } kind;
    std::vector<uint32_t> ids;
    std::string command;
    uint32_t since, held;
    bool every = false;     // re-armed after each run (everywin)
    uint32_t notBefore = 0; // frame before which it does not count (everywin's gap)
    uint32_t runs = 0;
};
constexpr uint32_t kEveryGapFrames = 30;
std::vector<Waiting> gWaiting; // main thread only

} // namespace

void UiOnFrame(uint32_t frame, void (*run)(const std::string &command))
{
    if (gWaiting.empty()) return;
    std::vector<Waiting> due;
    for (size_t i = 0; i < gWaiting.size();) {
        Waiting &w = gWaiting[i];
        bool now;
        if (frame < w.notBefore) {
            now = false;
        } else if (w.kind == Waiting::Modal) {
            uint32_t depth;
            Node n;
            now = ModalNode(&n, &depth) && n.shown; // a dismissed dialog can stay the manager's modal window, hidden
        } else {
            Node n;
            const bool found = Find(w.ids, &n);
            now = w.kind == Waiting::Shown ? found : !found;
        }
        w.held = now ? w.held + 1 : 0;
        if (w.held >= kHeldTicks && w.every) {
            ++w.runs;
            due.push_back(w);
            w.held = 0;
            w.notBefore = frame + kEveryGapFrames;
            ++i;
        } else if (w.held >= kHeldTicks) {
            due.push_back(w);
            gWaiting.erase(gWaiting.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    for (const Waiting &w : due) {
        const char *kind = w.every ? "everywin" : w.kind == Waiting::Shown ? "whenwin" : w.kind == Waiting::Gone ? "whengone" : "whenmodal";
        if (w.every)
            Log("control: everywin %s shown at frame %u (run %u; asked at frame %u): %s", PathText(w.ids).c_str(), frame, w.runs, w.since,
                w.command.c_str());
        else
            Log("control: %s %s ready at frame %u (asked at frame %u): %s", kind, PathText(w.ids).c_str(), frame, w.since, w.command.c_str());
        run(w.command);
    }
}

bool UiCommand(const std::string &command, void (*run)(const std::string &command))
{
    auto starts = [&](const char *word) {
        const size_t n = std::strlen(word);
        return command.compare(0, n, word) == 0 && (command.size() == n || command[n] == ' ');
    };
    const uint32_t frame = ControlFrame();
    if (starts("findwin") || starts("clickwin") || starts("press") || starts("buttons") || starts("caption")) {
        const size_t space = command.find(' ');
        std::vector<uint32_t> ids;
        const char *rest = "";
        if (space == std::string::npos || !ParsePath(command.c_str() + space + 1, &ids, &rest)) {
            Log("control: \"%s\": no window path (hex ids joined by '/')", command.c_str());
            return true;
        }
        const std::string path = PathText(ids);
        Node n;
        uint32_t matches = 0;
        if (!Find(ids, &n, &matches)) {
            Log("control: %s %s: no shown window (frame %u)", command.substr(0, space).c_str(), path.c_str(), frame);
            return true;
        }
        if (starts("findwin")) {
            LogNode("findwin", path.c_str(), n, matches);
        } else if (starts("buttons")) {
            LogButtons(("buttons " + path).c_str(), n);
        } else if (starts("caption")) {
            Log("control: caption %s: \"%s\" (frame %u, sim frame %u)", path.c_str(), GameWindowCaption(n.win).c_str(), frame, SimFrames());
        } else if (starts("clickwin")) {
            long x, y;
            ClientCentre(n, &x, &y);
            LogNode("clickwin", path.c_str(), n, matches);
            run("click " + std::to_string(x) + " " + std::to_string(y));
        } else { // press
            const bool clicked = std::strcmp(rest, "clicked") == 0;
            if (*rest && !clicked) Log("control: press %s: unknown option \"%s\" (only \"clicked\")", path.c_str(), rest);
            if (!n.enabled) {
                LogNode("press: disabled, not pressed:", path.c_str(), n, matches);
                return true;
            }
            DWORD fault = 0;
            if (!PressButton(n.win, clicked, &fault)) LogNode("press: not a button:", path.c_str(), n, matches);
            else if (fault) Log("control: press %s raised exception 0x%08lx", path.c_str(), fault);
            else LogNode(clicked ? "press (clicked)" : "press", path.c_str(), n, matches);
        }
        return true;
    }
    if (starts("whenwin") || starts("whengone") || starts("everywin")) {
        const bool gone = starts("whengone"), every = starts("everywin");
        const char *word = gone ? "whengone" : every ? "everywin" : "whenwin";
        std::vector<uint32_t> ids;
        const char *rest = nullptr;
        if (!ParsePath(command.c_str() + std::strlen(word), &ids, &rest) || !*rest) {
            Log("control: \"%s\": expected %s <path> <command>", command.c_str(), word);
            return true;
        }
        Waiting w{gone ? Waiting::Gone : Waiting::Shown, ids, rest, frame, 0};
        w.every = every;
        gWaiting.push_back(w);
        Log("control: frame %u: \"%s\" waits for window %s %s%s", frame, rest, PathText(ids).c_str(), gone ? "gone" : "shown",
            every ? " (each time, 30 frames apart)" : "");
        return true;
    }
    if (starts("forgetwin")) { // ends every everywin on this path
        std::vector<uint32_t> ids;
        if (!ParsePath(command.c_str() + 9, &ids, nullptr)) {
            Log("control: \"%s\": expected forgetwin <path>", command.c_str());
            return true;
        }
        size_t removed = 0;
        for (size_t i = 0; i < gWaiting.size();) {
            if (gWaiting[i].every && gWaiting[i].ids == ids) {
                gWaiting.erase(gWaiting.begin() + static_cast<std::ptrdiff_t>(i));
                ++removed;
            } else {
                ++i;
            }
        }
        Log("control: forgetwin %s: %zu ended (frame %u)", PathText(ids).c_str(), removed, frame);
        return true;
    }
    if (starts("whenmodal")) {
        if (command.size() <= 10) {
            Log("control: whenmodal: no command");
            return true;
        }
        gWaiting.push_back({Waiting::Modal, {}, command.substr(10), frame, 0});
        Log("control: frame %u: \"%s\" waits for a modal window", frame, command.c_str() + 10);
        return true;
    }
    if (command == "modal") {
        uint32_t depth = 0;
        Node n;
        if (!ModalNode(&n, &depth)) {
            Log("control: modal: none (depth %u, frame %u)", depth, frame);
            return true;
        }
        Log("control: modal: depth %u, %s id %x ui %d,%d-%d,%d%s (frame %u)", depth, GameWindowClass(n.win).c_str(), n.id, n.abs[0], n.abs[1],
            n.abs[2], n.abs[3], n.shown ? "" : " hidden", frame);
        LogButtons("modal", n);
        return true;
    }
    if (starts("dismiss")) {
        uint32_t depth = 0;
        Node n;
        if (!ModalNode(&n, &depth) || !n.shown) {
            Log("control: dismiss: no shown modal window (depth %u, frame %u)", depth, frame);
            return true;
        }
        const bool byId = command.size() > 8;
        const uint32_t want = byId ? static_cast<uint32_t>(std::strtoul(command.c_str() + 8, nullptr, 16)) : 0;
        std::vector<Node> list;
        Buttons(n, &list);
        LogButtons("dismiss", n);
        if (!byId) {
            size_t enabled = 0;
            for (const Node &b : list) enabled += b.enabled ? 1 : 0;
            if (enabled > 1) { // which one closes it is the dialog's business: the scenario names it
                Log("control: dismiss: modal %x has %u enabled buttons; name one (dismiss <id>)", n.id, static_cast<unsigned>(enabled));
                return true;
            }
        }
        for (const Node &b : list) {
            if (!b.enabled || (byId && b.id != want)) continue;
            DWORD fault = 0;
            PressButton(b.win, false, &fault);
            if (fault) Log("control: dismiss: pressing %x raised exception 0x%08lx", b.id, fault);
            else Log("control: dismiss: pressed %x of modal %s id %x (frame %u)", b.id, GameWindowClass(n.win).c_str(), n.id, frame);
            return true;
        }
        Log("control: dismiss: no %s button in modal %x", byId ? "such enabled" : "shown, enabled", n.id);
        return true;
    }
    return false;
}
