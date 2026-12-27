// Differential tests for cTSWinProcUITool (lane 261225h; src/ui/cTSWinProcUITool.h), the developers' UI browser. The world,
// how a side's object is built and what is compared: tests/ui_clothing_dialogs_fx.h. Only the COM factory is hooked, so
// there are no adapters: each case runs once per side, on an object of that side's constructor, the virtual functions through
// its vtable and the others by their address.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - The constructor 0x6754f0 leaves mSelected, mOriginalLeft, mOriginalTop and mFlagMasks (+0x10..+0x18, +0x54) as the
//    memory was; ours clears the first three. Nothing reads them before OnGenMessage5 0x678187, the first message a window
//    procedure gets, has set the masks and (through Refresh 0x676d10) the selection. The scene clears them on both sides.
//  - The help's text (0x6786ac) is ours, so only that there is one is compared.
//  - Getters are not logged, so neither their number nor their order is compared.
// Preconditions (the original reads through these unchecked): a tree wherever a window is selected (ShowDetails 0x677143,
// OnButtonClick 0x678701); a bookmark list with the tree (Refresh 0x676d44); a parent of the selected window for the sibling
// buttons (OnButtonClick 0x67879b, 0x67881c); a main window in OnTick (0x678e58).
//
// Run through others: the destructor 0x675572 by the deleting one, the +8 face's thunk 0x676d08 by that face's table, and the
// visitors 0x67816c (AddWindowNode's) and 0x67563e (AddMemoryUsage's) by the fake windows' VisitChildren.

#include "ui_widget_checks.h"

#include "code_patch.h"
#include "fuzz_helpers.h"

#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZDrawContextEngine.h"
#include "gz/cIGZWinScrollbar2.h"
#include "rz/GameAllocator.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cGZWinTreeView.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinScrollbar.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSWinProcUITool.h"

#include <array>
#include <cstdlib>
#include <list>
#include <random>

namespace clothing_test {
namespace {

using Tool = cTSWinProcUITool;
using Filter = Tool::cSearchFilter;
using GzWin = ::cIGZWin;

const void *FilterVTable()
{
    const Filter filter;
    const void *table;
    std::memcpy(&table, &filter, sizeof table);
    return table;
}

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcUITool+0", Tool::kOriginalVTable, &Tool::OwnVTable},
    {"cTSWinProcUITool+8", Tool::kOriginalFaceVTable, &Tool::OwnFaceVTable},
    {"cTSWinProcUITool::cSearchFilter", Filter::kVTable, &FilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The C runtime inside the image is not initialised here.
int __cdecl GameAtoi(const char *text) { return std::atoi(text); }
unsigned long __cdecl GameStrtoul(const char *text, char **end, int base) { return std::strtoul(text, end, base); }

struct ToolStands : Stands {
    shape::CodePatch atoiPatch{0x830972u, Code(&GameAtoi)};
    shape::CodePatch strtoulPatch{0x836d4eu, Code(&GameStrtoul)};
};

// ---- The controls ---------------------------------------------------------------------------------------------------

// fakes: cIGZWinTextEdit
struct EditThing : Thing {
    WindowThing window;
    std::string text;
    Thing *back = nullptr, *vertical = nullptr, *horizontal = nullptr;
    EditThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        using T = cIGZWinTextEdit;
        faces[T::kIID] = this;
        Get(&T::GetWindow, [this] { return U(window.get()); });
        Get(&T::GetInitialValue, [this] { return U(text.c_str()); });
        Get(&T::GetTextLength, [this] { return uint32_t(text.size()); });
        Spy(&T::SetText, "SetText");
        Spy(&T::SetFlagBits, "SetFlagBits");
        Spy(&T::ClearFlagBits, "ClearFlagBits");
        Get(&T::GetBackgroundImage, [this](const uint32_t *a) {
            Out(a[0], back ? back->get() : nullptr);
            *reinterpret_cast<uint8_t *>(a[1]) = 1; // a bool
            return 0u;
        });
        Get(&T::GetVScrollImage, [this](const uint32_t *a) { return Picture(vertical, a); });
        Get(&T::GetHScrollImage, [this](const uint32_t *a) { return Picture(horizontal, a); });
    }
    static uint32_t Picture(Thing *image, const uint32_t *a) // nothing written without one
    {
        if (image == nullptr) return 0;
        Out(a[0], image->get());
        std::memset(reinterpret_cast<void *>(a[1]), 0x11, 16);
        return 1;
    }
};

// fakes: cIGZWinBtn
struct BoxThing : ButtonThing {
    std::string tooltip;
    Thing *image = nullptr;
    BoxThing(const std::string &name, uint32_t id) : ButtonThing(name, id)
    {
        Get(&cIGZWinBtn::IsChecked, [this] { return on; });
        Do(SlotOf(&cIGZWinBtn::SetStyle), 2, [this](const uint32_t *a) {
            on = (a[1] & 0xff) != 0; // the word's low byte is what the button reads
            Log(obj.label + ".SetStyle(" + Hex(a[0]) + "," + N(on) + ")");
            return Answered<bool>(1);
        });
        Get(&cIGZWinBtn::GetTooltip, [this](const uint32_t *a) {
            if (tooltip.empty()) return 0u;
            reinterpret_cast<cIGZString *>(a[0])->FromChar(tooltip.c_str()); // short: no allocation
            return 1u;
        });
        Get(&cIGZWinBtn::GetImage, [this](const uint32_t *a) {
            if (image) Out(a[0], image->get());
            return uint32_t(image != nullptr);
        });
    }
};

// fakes: cIGZWinListBox
struct ListThing : Thing {
    WindowThing window;
    std::vector<uint32_t> elements;
    ListThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        using L = cIGZWinListBox;
        faces[L::kIID] = this;
        Get(&L::GetWindow, [this] { return U(window.get()); });
        Spy(&L::ClearElements, "ClearElements", [this](const uint32_t *) { return elements.clear(), 1u; });
        Do(SlotOf(&L::AddElement), 3, [this](const uint32_t *a) {
            Log(obj.label + ".AddElement(" + reinterpret_cast<const cIGZString *>(a[0])->ToChar() + "," + N(int32_t(a[1])) + "," +
                Tag(reinterpret_cast<void *>(a[2])) + ")");
            elements.push_back(a[2]);
            return Answered<bool>(1);
        });
        Spy(&L::RemoveElements, "RemoveElements", [this](const uint32_t *a) {
            if (a[0] < elements.size()) elements.erase(elements.begin() + ptrdiff_t(a[0]));
            return 1u;
        });
        Get(&L::GetElement, [this](const uint32_t *a) {
            if (a[0] >= elements.size()) return 0u;
            reinterpret_cast<cIGZString *>(a[1])->FromChar("bookmark"); // short: no allocation
            *reinterpret_cast<uint32_t *>(a[2]) = elements[a[0]];
            return 1u;
        });
    }
};

// fakes: cIGZWinFlatRect
struct RectThing : Thing {
    WindowThing window;
    RectThing() : Thing("frame"), window("frame.win", 0)
    {
        using F = cIGZWinFlatRect;
        faces[F::kIID] = this;
        Get(&F::GetWindow, [this] { return U(window.get()); });
        Spy(&F::SetStyle, "SetStyle");
        Spy(&F::SetBorderColor, "SetBorderColor");
    }
};

// fakes: cIGZWinGen
struct GenThing : Thing {
    void *procedure = nullptr;
    Thing *image = nullptr;
    explicit GenThing(const std::string &name) : Thing(name)
    {
        faces[cIGZWinGen::kIID] = this;
        Get(&cIGZWinGen::GetWinProc, [this] { return U(procedure); });
        Spy(&cIGZWinGen::SetGenFlag, "SetGenFlag");
        Get(&cIGZWinGen::GetBackImageInfo, [this](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = 3;
            if (image) Out(a[1], image->get());
            return uint32_t(image != nullptr);
        });
    }
};

// fakes: cIGZWinTreeView
struct TreeThing : Thing {
    struct Node {
        uint32_t data, color = 0;
        std::vector<uint32_t> children;
    };
    WindowThing window;
    std::vector<Node> nodes;
    size_t room = 100;
    uint32_t selected = Tool::kNoNode, shown = 0xff204060, background = 0xffe1c3a7;

    TreeThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        using T = cIGZWinTreeView;
        nodes.push_back({0});
        faces[T::kIID] = this;
        Get(&T::GetWindow, [this] { return U(window.get()); });
        Get(&T::GetDefaultColor, [this](const uint32_t *a) { return a[0] == 0 ? shown : a[0] == 1 ? background : 0xbad; });
        // Not a fake's body: the information's destructor gives the list back.
        On(SlotOf(&T::GetNodeInfo), 2, [this](void *, const uint32_t *a) {
            if (a[0] >= nodes.size()) return Answered<bool>(0);
            auto *info = reinterpret_cast<cGZWinTreeViewNodeInfo *>(a[1]);
            info->mText->FromChar("node"); // short: no allocation
            info->mData = nodes[a[0]].data;
            info->mColorNormalFg = nodes[a[0]].color;
            info->mColorNormalBg = 0x100 + a[0];
            // The game's list takes its nodes from the allocator service, ours (one layout) from the heap.
            using GameList = std::list<uint32_t, GZServiceAllocator<uint32_t>>;
            for (const uint32_t child : nodes[a[0]].children) {
                if (gWorld->side == 0) reinterpret_cast<GameList *>(&info->mChildIds)->push_back(child);
                else info->mChildIds.push_back(child);
            }
            return Answered<bool>(1);
        });
        Do(SlotOf(&T::SetNodeInfo), 2, [this](const uint32_t *a) {
            const auto *info = reinterpret_cast<const cGZWinTreeViewNodeInfo *>(a[1]);
            Log(obj.label + ".SetNodeInfo(" + Hex(a[0]) + "," + info->mText->ToChar() + "," +
                Tag(reinterpret_cast<void *>(info->mData)) + "," + Hex(info->mColorNormalFg) + "," + Hex(info->mColorNormalBg) +
                "," + Hex(info->mColorSelectedFg) + "," + N(int64_t(info->mChildIds.size())) + ")");
            if (a[0] < nodes.size()) nodes[a[0]].color = info->mColorNormalFg;
            return Answered<bool>(1);
        });
        Do(SlotOf(&T::AddNode), 4, [this](const uint32_t *a) {
            Log(obj.label + ".AddNode(" + Hex(a[0]) + "," + N(int32_t(a[1])) + "," +
                reinterpret_cast<const cRZString *>(a[2])->ToChar() + "," + Tag(reinterpret_cast<void *>(a[3])) + ")");
            if (nodes.size() >= room || a[0] >= nodes.size()) return Tool::kNoNode;
            nodes.push_back({a[3]});
            nodes[a[0]].children.push_back(uint32_t(nodes.size() - 1));
            return uint32_t(nodes.size() - 1);
        });
        Spy(&T::RemoveAllNodes, "RemoveAllNodes", [this](const uint32_t *) {
            nodes.resize(1);
            nodes[0].children.clear();
            selected = Tool::kNoNode;
            return 1u;
        });
        Do(SlotOf(&T::SetNodeText), 2, [this](const uint32_t *a) {
            Log(obj.label + ".SetNodeText(" + Hex(a[0]) + "," + reinterpret_cast<const cRZString *>(a[1])->ToChar() + ")");
            return Answered<bool>(1);
        });
        Get(&T::GetNodeData, [this](const uint32_t *a) { return a[0] < nodes.size() ? nodes[a[0]].data : 0u; });
        Get(&T::GetFirstSelectedNode, [this] { return selected; });
        Spy(&T::EnsureNodeVisible, "EnsureNodeVisible");
        Do(SlotOf(&T::SetNodeSelected), 2, [this](const uint32_t *a) {
            Log(obj.label + ".SetNodeSelected(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")");
            selected = a[0];
            return Answered<bool>(1);
        });
    }
};

// Window procedures and pictures. fakes: cIGZWinProc, cIGZBuffer
struct ImageThing : Thing {
    uint32_t bytes;
    ImageThing(const std::string &name, uint32_t size) : Thing(name), bytes(size)
    {
        faces[cIGZBuffer::kIid] = this;
        Get(&cIGZBuffer::GetMemoryUsage, [this] { return bytes; });
    }
};

// ---- The scene ------------------------------------------------------------------------------------------------------

void *__fastcall MakeOurs(void *memory) { return ::new (memory) Tool; }

const Entry kConstructor{0x6754f0, 0, -1, Code(&MakeOurs)};
const Entry kDeletingDestructor{0x67561c, 0, 5, nullptr};
const Entry kQueryInterface{0x676ccb, 0, 0, nullptr};
const Entry kDoWinProcMessage{0x675a7e, 0, 3, nullptr};
const Entry kOnGenMessage5{0x678187, 0, 6, nullptr};
const Entry kOnGenMessage6{0x6322b6, 0, 7, nullptr};
const Entry kOnCommand{0x678ae0, 0, 13, nullptr};
const Entry kOnKeyDown{0x678c42, 0, 15, nullptr};
const Entry kOnTick{0x678db5, 0, 24, nullptr};
const Entry kOnButtonClick{0x6786ac, 0, 25, nullptr};
const Entry kRefresh{0x676d10, 0, -1, shape::MemberCode(&Tool::Refresh)};
const Entry kSelectWindow{0x677f2a, 0, -1, shape::MemberCode(&Tool::SelectWindow)};
const Entry kShowDetails{0x6770a4, 0, -1, shape::MemberCode(&Tool::ShowDetails)};
const Entry kShowNumber{0x677f8a, 0, -1, shape::MemberCode(&Tool::ShowNumber)};
const Entry kBookmarkWindow{0x675963, 0, -1, shape::MemberCode(&Tool::BookmarkWindow)};
const Entry kAddWindowNode{0x675676, 0, -1, shape::MemberCode(&Tool::AddWindowNode)};
const Entry kFindNode{0x675d68, 0, -1, shape::MemberCode(&Tool::FindNode)};
const Entry kShowNode{0x676c89, 0, -1, shape::MemberCode(&Tool::ShowNode)};
const Entry kSetNodeVisible{0x6780db, 0, -1, shape::MemberCode(&Tool::SetNodeVisible)};
const Entry kReadSearch{0x675e38, 0, -1, shape::MemberCode(&Tool::ReadSearch)};
const Entry kFindNext{0x676ae1, 0, -1, shape::MemberCode(&Tool::FindNext)};
const Entry kWindowTypeName{0x67648a, 0, -1, shape::MemberCode(&Tool::WindowTypeName)};
const Entry kWinProcName{0x675eea, 0, -1, shape::MemberCode(&Tool::WinProcName)};
const Entry kAddMemoryUsage{0x6777f0, 0, -1, shape::MemberCode(&Tool::AddMemoryUsage)};

constexpr uint32_t kFlagBoxes = 0xa1, kBookmarkList = 0x4e9cd44f, kFrameId = 0xc9e9580, kUnlistedId = 0x4baffc15;
constexpr uint32_t kModal = 0x1000, kDirty = 0x7e57ab00;
constexpr uint32_t kEdits[] = {0xcb, 0xcc, 0xcd, 0xce, 0xdb, 0xdc};
constexpr uint32_t kMoveButtons[] = {0xc6, 0xc7, 0xc8, 0xc9, 0xca};

struct ToolScene : Scene<Tool> {
    std::map<const WindowThing *, uint32_t> flags;
    std::map<const WindowThing *, std::array<int32_t, 4>> areas;
    std::set<uint32_t> gone; // windows the manager no longer knows
    bool inserts = true, modal = false, managerBoxes[3] = {true, false, true};
    bool fresh = true; // nothing has selected a window yet
    int32_t mouseX = 17, mouseY = -5;
    WindowThing *underMouse = nullptr;
    std::array<uint32_t, 7> buffers{}; // what the draw system has; all 0: it writes nothing for the first two
    TreeThing tree{"tree", 1};
    ListThing bookmarks{"bookmarks", kBookmarkList};
    EditThing details{"details", 0xc5}, search{"search", 0xe1};
    std::map<uint32_t, EditThing *> edits;
    std::map<uint32_t, BoxThing *> boxes;
    RectThing frame;
    GenThing gen{"gen"};
    Thing drawSystem{"drawSystem"};
    WindowThing *panel = nullptr, *result = nullptr;

    ToolScene(difftest::Context &context, int whichSide) : Scene(context, whichSide, false, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        for (Thing *thing : {static_cast<Thing *>(&tree), static_cast<Thing *>(&bookmarks), static_cast<Thing *>(&details),
                             static_cast<Thing *>(&search), static_cast<Thing *>(&frame), static_cast<Thing *>(&gen),
                             &drawSystem})
            Know(*thing);
        d->mSelected = nullptr; // Narrowings
        d->mOriginalLeft = d->mOriginalTop = 0;
        std::memset(d->mFlagMasks, 0, sizeof d->mFlagMasks);
        SetManager();
        Equip(mainWindow);
        Equip(window);
        window.parent = &mainWindow;
        mainWindow.inside.push_back(&window);
        window.faces[cIGZWinGen::kIID] = &gen;
        window.caption.FromChar("UI Browser");
        flags[&mainWindow] = flags[&window] = cGZWin::kFlagVisible;
        products[cIGZWinFlatRect::kClassID] = {&frame};
        Know(frame.window);
        Equip(frame.window);
        Furnish();
    }

    // The flags, the tree of windows and the rest WindowThing leaves out.
    void Equip(WindowThing &w)
    {
        w.Get(&Win::GetWinMgr, [this] { return U(winMgr.get()); });
        w.Get(&Win::GetMainWindow, [this] { return hasMainWindow ? U(mainWindow.get()) : 0u; });
        w.Get(&Win::GetChildCount, [&w] { return uint32_t(w.inside.size()); });
        w.Get(&Win::IsFlagSet, [this, &w](const uint32_t *a) { return uint32_t((flags[&w] & a[0]) != 0); });
        w.Get(&Win::IsVisible, [this, &w] { return (flags[&w] & cGZWin::kFlagVisible) != 0; });
        w.Do(SlotOf(&Win::SetFlag), 2, [this, &w](const uint32_t *a) {
            const bool on = (a[1] & 0xff) != 0;
            Log(w.obj.label + ".SetFlag(" + Hex(a[0]) + "," + N(on) + ")");
            flags[&w] = on ? flags[&w] | a[0] : flags[&w] & ~a[0];
            return 1u;
        });
        const auto show = [this, &w](bool on) {
            Log(w.obj.label + (on ? " shown" : " hidden"));
            flags[&w] = on ? flags[&w] | cGZWin::kFlagVisible : flags[&w] & ~cGZWin::kFlagVisible;
            return 1u;
        };
        w.Get(&Win::SetVisible, [show](const uint32_t *a) { return show((a[0] & 0xff) != 0); });
        w.Get(&Win::Hide, [show] { return show(false); });
        w.Spy(&Win::MoveTo, "MoveTo", [&w](const uint32_t *a) { return w.left = int32_t(a[0]), w.top = int32_t(a[1]), 1u; });
        w.Spy(&Win::MoveBy, "MoveBy", [&w](const uint32_t *a) { return w.left += int32_t(a[0]), w.top += int32_t(a[1]), 1u; });
        w.Do(SlotOf(&Win::SetAreaRect), 1, [&w](const uint32_t *a) {
            Log(w.obj.label + ".SetAreaRect(" + KeyText(reinterpret_cast<void *>(a[0])) + ")");
            return 1u;
        });
        w.Get(&Win::GetAreaPtr, [this, &w] {
            areas[&w] = {w.left, w.top, w.left + w.width, w.top + w.height};
            return U(areas[&w].data());
        });
        w.Get(&Win::GetScreenAreaPtr, [&w] {
            const int32_t area[] = {w.left + 1000, w.top + 2000, w.left + w.width + 1000, w.top + w.height + 2000};
            std::memcpy(w.screen, area, sizeof area);
            return U(w.screen);
        });
        w.Spy(&Win::UpdateAnchors, "UpdateAnchors");
        w.Spy(&Win::BringToFront, "BringToFront");
        w.Spy(&Win::MoveChildTowardStart, "MoveChildTowardStart");
        w.Spy(&Win::MoveChildTowardEnd, "MoveChildTowardEnd");
        w.Spy(&Win::InsertChild, "InsertChild", [this](const uint32_t *) { return uint32_t(inserts); });
        w.Get(&GzWin::IsDescendantOf, [&w](const uint32_t *a) { return uint32_t(IsUnder(w, a[0])); });
        w.Get(&Win::IsAncestorOf, [&w](const uint32_t *a) {
            WindowThing *other = WindowAt(reinterpret_cast<void *>(a[0]));
            return uint32_t(other != nullptr && IsUnder(*other, U(w.get())));
        });
        w.Spy(&Win::FindActiveWindowAt, "FindActiveWindowAt",
              [this](const uint32_t *) { return underMouse ? U(underMouse->get()) : 0u; });
        w.Spy(&Win::CountMatchingInTree, "CountMatchingInTree",
              [&w](const uint32_t *a) { return CountMatching(w, reinterpret_cast<void *>(a[0])); });
        w.Get(&Win::FindInTree, [&w](const uint32_t *a) {
            WindowThing *found = FindMatching(w, reinterpret_cast<void *>(a[0]));
            return found ? U(found->get()) : 0u;
        });
        // Not a fake's body: what the visitor allocates is counted.
        w.On(SlotOf(&Win::VisitChildren), 3, [&w](void *, const uint32_t *a) {
            if (a[0] != GzWin::kIid) Log("VisitChildren of " + Hex(a[0]));
            const auto visit =
                reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(static_cast<uintptr_t>(a[1]));
            for (WindowThing *child : w.inside)
                if (!visit(w.get(), a[0], child->get(), reinterpret_cast<void *>(a[2]))) Log("the visitor stops");
            return Answered<bool>(1);
        });
    }
    static bool IsUnder(const WindowThing &w, uint32_t ancestor)
    {
        for (WindowThing *above = w.parent; above; above = above->parent)
            if (U(above->get()) == ancestor) return true;
        return false;
    }
    static bool Accepts(void *filter, WindowThing &w) { return cc_test::CallSlot<bool>(filter, 0, w.get()); }
    static uint32_t CountMatching(WindowThing &w, void *filter)
    {
        uint32_t count = Accepts(filter, w);
        for (WindowThing *child : w.inside) count += CountMatching(*child, filter);
        return count;
    }
    static WindowThing *FindMatching(WindowThing &w, void *filter)
    {
        if (Accepts(filter, w)) return &w;
        for (WindowThing *child : w.inside)
            if (WindowThing *found = FindMatching(*child, filter)) return found;
        return nullptr;
    }

    void SetManager()
    {
        using Manager = ifaces::cIGZWinMgr;
        framework.Do(5, 3, [this](const uint32_t *a) { // GetSystemService
            if (a[0] == 0xa417445e && a[1] == 0x5a4) return winMgr.HandOut(a[2]), Answered<bool>(1);
            if (a[0] == cIGZDrawSystem::kServiceId && a[1] == cIGZDrawSystem::kIid)
                return drawSystem.HandOut(a[2]), Answered<bool>(1);
            Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return Answered<bool>(0);
        });
        winMgr.Get(&Manager::IsWindowRegistered, [this](const uint32_t *a) { return uint32_t(gone.count(a[0]) == 0); });
        winMgr.Get(&Manager::Unused56, [this] { return managerBoxes[0]; });
        winMgr.Get(&Manager::Unused58, [this] { return managerBoxes[1]; });
        winMgr.Get(&Manager::Unused60, [this] { return managerBoxes[2]; });
        for (const int slot : {SlotOf(&Manager::Unused57), SlotOf(&Manager::Unused59), SlotOf(&Manager::Unused61)})
            winMgr.Do(slot, 1, [slot](const uint32_t *a) {
                Log("winMgr slot " + N(slot) + "(" + Hex(a[0] & 0xff) + ")");
                return 1u;
            });
        winMgr.Get(&Manager::IsModal, [this] { return modal; });
        winMgr.Do(SlotOf(&Manager::GetCursorPosIn), 3, [this](const uint32_t *a) {
            Log("winMgr.GetCursorPosIn(" + Tag(reinterpret_cast<void *>(a[0])) + ")");
            *reinterpret_cast<int32_t *>(a[1]) = mouseX;
            *reinterpret_cast<int32_t *>(a[2]) = mouseY;
            return 1u;
        });
        winMgr.Do(SlotOf(&Manager::DoMessageBox), 5, [this](const uint32_t *a) {
            const auto text = [](uint32_t string) { return reinterpret_cast<const cIGZString *>(string)->ToChar(); };
            Log("winMgr.DoMessageBox(" + N(text(a[0])[0] != 0) + "," + text(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ") " + AtModal());
            return 1u;
        });
        winMgr.Do(SlotOf(&Manager::SendInputEvent), 3, [](const uint32_t *a) {
            Log("winMgr.SendInputEvent(" + Hex(a[0]) + "," + Tag(reinterpret_cast<void *>(a[1])) + "," + Hex(a[2]) + ")");
            return Answered<bool>(1);
        });

        const auto put = [this](uint32_t address, size_t which) { *reinterpret_cast<uint32_t *>(address) = buffers[which]; };
        drawSystem.Do(SlotOf(&cIGZDrawSystem::UnidentifiedSlot18), 2, [this, put](const uint32_t *a) {
            if (buffers[0] == 0) return Answered<bool>(0); // as this build's
            put(a[0], 0);
            put(a[1], 1);
            return Answered<bool>(1);
        });
        drawSystem.Do(SlotOf(&cIGZDrawSystem::GetHardwareCacheUsage), 2, [put](const uint32_t *a) {
            put(a[0], 2);
            put(a[1], 3);
            return 0u;
        });
        drawSystem.Do(SlotOf(&cIGZDrawSystem::GetTransientBufferUsage), 3, [put](const uint32_t *a) {
            put(a[0], 4);
            put(a[1], 5);
            put(a[2], 6);
            return 0u;
        });
    }

    // Puts a control in the tool's window: its window in a panel of its own, found by its id.
    void Place(Thing &control, WindowThing &controlWindow, uint32_t iid)
    {
        Know(controlWindow);
        Equip(controlWindow);
        flags[&controlWindow] = cGZWin::kFlagVisible;
        WindowThing &holder = New<WindowThing>(controlWindow.obj.label + ".panel", 0x5000);
        Equip(holder);
        holder.parent = &window;
        controlWindow.parent = &holder;
        window.parts[{controlWindow.id, iid}] = &control;
        window.children[controlWindow.id] = &controlWindow;
    }
    void Furnish()
    {
        Place(tree, tree.window, cIGZWinTreeView::kIID);
        Place(bookmarks, bookmarks.window, cIGZWinListBox::kIID);
        Place(details, details.window, cIGZWinTextEdit::kIID);
        Place(search, search.window, cIGZWinTextEdit::kIID);
        for (const uint32_t id : kEdits) {
            edits[id] = &New<EditThing>("edit" + Hex(id), id);
            Place(*edits[id], edits[id]->window, cIGZWinTextEdit::kIID);
        }
        for (uint32_t i = 0; i < Tool::kFlagCount; ++i) AddBox(kFlagBoxes + i);
        for (const uint32_t id : kMoveButtons) AddBox(id);
        for (const uint32_t id : {0xc1, 0xc2, 0xc3, 0xc4, 0xcf, 0xe2, 0xe3}) AddBox(uint32_t(id));
        result = &New<WindowThing>("result", 0xe4);
        Equip(*result);
        window.children[0xe4] = result;
    }
    void AddBox(uint32_t id)
    {
        boxes[id] = &New<BoxThing>("box" + Hex(id), id);
        Place(*boxes[id], boxes[id]->window, cIGZWinBtn::kIID);
    }
    void Remove(uint32_t id)
    {
        window.children.erase(id);
        for (auto it = window.parts.begin(); it != window.parts.end();)
            it = it->first.first == id ? window.parts.erase(it) : std::next(it);
    }

    // A window of the game's.
    WindowThing &AddWindow(const std::string &name, uint32_t id, WindowThing &parent, uint32_t windowFlags = 1)
    {
        const InFake inFake;
        WindowThing &made = NewWindow(name, id, parent);
        Equip(made);
        flags[&made] = windowFlags;
        return made;
    }
    ImageThing &NewImage(uint32_t bytes)
    {
        const InFake inFake;
        return New<ImageThing>("image" + N(int64_t(owned.size())), bytes);
    }

    void Attach() // the script's window is there
    {
        WindowMessage message = Message(0);
        CallBool("OnGenMessage5", kOnGenMessage5, window.get(), &message);
        fresh = false;
    }
    void Send(const char *what, const Entry &entry, WindowMessage message) { CallBool(what, entry, window.get(), &message); }
    void Press(uint32_t button, uint32_t on = 0)
    {
        Send(("button " + Hex(button)).c_str(), kOnButtonClick, Message(3, 0x287259f6, button, on));
    }
    void Key(uint32_t key, uint32_t modifiers = 0) { Send("key", kOnKeyDown, Message(5, key, modifiers)); }
    void Tick() { CallBool("OnTick", kOnTick, window.get()); }

    std::string AtModal() override { return Fields(); }
    std::string Fields() override
    {
        std::string text = "window=" + Tag(d->mWindow) + " selected=" + Tag(d->mSelected) + " from=" + N(d->mOriginalLeft) + "," +
                           N(d->mOriginalTop) + " title=" + d->mTitle.ToChar() + " track=" + N(d->mTrackMouse) +
                           " modal=" + N(d->mInModal) + " " + RefText(d->mTree) + "," + RefText(d->mDetails) + "," +
                           RefText(d->mFrame) + "," + RefText(d->mBookmarks) + "," + RefText(d->mSearchText) + " masks=";
        for (const uint32_t mask : d->mFlagMasks) text += Hex(mask) + " ";
        return text + "path=" + N(int64_t(d->mParentNodes.size())) + " search=" + Hex(d->mSearch.mID) + "," + N(d->mSearch.mIndex) +
               "," + N(d->mSearch.mCount) + "," + N(d->mSearch.mOption) + " of " + N(d->mMatchCount);
    }
};

template <class Body> void Run(difftest::Context &ctx, const std::string &what, Body body)
{
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        ToolScene scene(ctx, side);
        body(scene);
        scene.Finish();
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, what, logs[0], logs[1]);
    if (logs[1].empty() || logs[1].back().find("blocks 0/0") == std::string::npos)
        ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].empty() ? "" : logs[1].back().c_str());
}

// ---- Made and destroyed ---------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_MadeAndDestroyed, 0x6754f0)
{
    const ToolStands stands;
    Run(ctx, "new", [](ToolScene &s) {
        LogTables(s, {{0, Tool::kOriginalVTable}, {8, Tool::kOriginalFaceVTable}, {0x9c, Filter::kVTable}});
        s.Dump("new");
        AskInterface(s, kQueryInterface, cITSWinProcUITool::kIid, {8});
        AskInterface(s, kQueryInterface, cIGZWinProc::kIid, {8});
        AskInterface(s, kQueryInterface, 1, {8});
        AskInterface(s, kQueryInterface, 0x1234, {8});
        Expect(s, Logged("face 1" + Hex(8)), "its own interface was found");
    });
    Run(ctx, "in use", [](ToolScene &s) {
        s.window.caption.FromChar("a caption too long for the string's own buffer");
        s.AddWindow("one", 5, s.mainWindow);
        s.Attach();
    });
    // The deleting destructor told not to free, and the factory.
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        ToolScene s(ctx, side);
        s.Attach();
        using Destroy = void *(__thiscall *)(void *, uint32_t);
        const auto destroy = [](void *object) { return reinterpret_cast<Destroy>((*static_cast<void ***>(object))[5]); };
        const bool same = destroy(s.object)(s.object, 0) == s.object;
        Log(same ? "returns this" : "returns something else");
        Log("counts " + s.CountsText());
        ::operator delete(s.object);

        using Make = void *(__cdecl *)();
        difftest::AllocationCounter counter;
        void *const face = (side == 0 ? ctx.Original<Make>(0x675df2) : reinterpret_cast<Make>(&Tool::Create))();
        void *const made = static_cast<uint8_t *>(face) - 8;
        const auto which = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("made " + N(vtpair::IsTableOf(vtpair::WordAt(made, 0), which, Tool::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(made, 8), which, Tool::kOriginalFaceVTable)) + " refs " +
            N(int32_t(vtpair::WordAt(made, 4))));
        cc_test::CallSlot<uint32_t>(face, 1);
        cc_test::CallSlot<uint32_t>(face, 2); // the last reference
        Log("blocks " + N(counter.Blocks()));
        Expect(s, Logged("made 11 refs 0") && Logged("blocks 0"), "the factory's object");
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "destroyed, and the factory", logs[0], logs[1]);
}

// ---- The search's filter --------------------------------------------------------------------------------------------

// Random filters against windows with and without the id, through the vtable; then the functions that set one up.
DIFF_TEST(cTSWinProcUITool_SearchFilter, 0x676aac)
{
    const ToolStands stands;
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x6754d8);
    const auto setSearch = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x677f6b);
    const auto getSearch = ctx.Original<uint32_t(__thiscall *)(const void *, bool *)>(0x675ed7);
    const auto setIndex = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x677f5c);
    const auto restart = ctx.Original<void(__thiscall *)(void *)>(0x6777eb);
    ToolScene s(ctx, 0);
    WindowThing &window = s.AddWindow("window", 0, s.mainWindow);
    alignas(Filter) uint8_t memory[2][sizeof(Filter)];
    uint32_t accepted = 0, kept = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 rng(seed);
        std::memset(memory, 0xa7, sizeof memory);
        construct(memory[0]);
        auto &ours = *::new (memory[1]) Filter;
        auto &original = *std::launder(reinterpret_cast<Filter *>(memory[0]));
        const auto same = [&](const char *after) {
            ++ctx.cases;
            if (original.mID != ours.mID || original.mIndex != ours.mIndex || original.mCount != ours.mCount ||
                original.mOption != ours.mOption)
                ctx.Fail("seed %u, after %s: %08x,%d,%d,%d and ours %08x,%d,%d,%d", seed, after, original.mID, original.mIndex,
                         original.mCount, original.mOption, ours.mID, ours.mIndex, ours.mCount, ours.mOption);
        };
        same("the constructor");
        for (int step = 0; step < 20; ++step) {
            switch (rng() % 6) {
            case 0: {
                const uint32_t id = rng() % 3, option = kDirty | (rng() & 1);
                kept += id == ours.mID;
                setSearch(&original, id, option);
                ours.SetSearch(id, (option & 1) != 0);
                same("SetSearch");
                break;
            }
            case 1: {
                const int32_t index = int32_t(rng() % 5) - 2;
                setIndex(&original, index);
                ours.SetIndex(index);
                same("SetIndex");
                break;
            }
            case 2:
                if (rng() % 4 == 0) {
                    restart(&original);
                    ours.Restart();
                    same("Restart");
                }
                original.mOption = ours.mOption = (rng() & 1) != 0;
                break;
            case 3: {
                bool options[2] = {};
                const bool asked = rng() % 4 != 0;
                const uint32_t a = getSearch(&original, asked ? &options[0] : nullptr);
                const uint32_t b = ours.GetSearch(asked ? &options[1] : nullptr);
                if (a != b || options[0] != options[1]) ctx.Fail("seed %u: GetSearch", seed);
                break;
            }
            default: {
                window.id = rng() % 3;
                void *const asked = rng() % 16 == 0 ? nullptr : window.get();
                const bool a = cc_test::CallSlot<bool>(&original, 0, asked), b = cc_test::CallSlot<bool>(&ours, 0, asked);
                if (a != b) ctx.Fail("seed %u: accepts %d, ours %d", seed, a, b);
                accepted += a;
                same("Matches");
            }
            }
        }
    }
    fuzz::RequireOccurred(ctx, "windows accepted", accepted);
    fuzz::RequireOccurred(ctx, "a search set again", kept);
    s.Finish();
    gLog.clear();
}

// ---- Names ----------------------------------------------------------------------------------------------------------

template <class T> std::string NameOf(ToolScene &s, const Entry &entry, T *asked)
{
    alignas(cRZString) uint8_t memory[sizeof(cRZString)];
    if (s.Call<void *>(entry, static_cast<void *>(memory), static_cast<void *>(asked)) != memory) Log("another string");
    auto *name = std::launder(reinterpret_cast<cRZString *>(memory));
    const std::string text = name->ToChar();
    s.Counted([name] { name->~cRZString(); });
    return text;
}

DIFF_TEST(cTSWinProcUITool_Names, 0x67648a)
{
    const ToolStands stands;
    constexpr uint32_t kWindows[] = {0xc2afa76f, 0x212cdc1f, 0x231a1c57, 0x4132242b, 0x412ce496, 0x8810,     0xc12cea13,
                                     0x61325a2d, 0x21325207, 0x21335c59, 0xa1336cc0, 0x612ce0c3, 0xe303e5ae, 0x032f0b3c,
                                     0x5386d516, 0x3aa52e64, 0x3ae8bad2, 0xa13351b8, 0xdaa6b9be, 0x678d1e84, 0x22ba0121};
    constexpr uint32_t kProcedures[] = {0x17d98e40, 0x37d98e44, 0x27e17d0a, 0x1155d4c8, 0x67e17d05, 0x2c4484bf, 0x77d98e47,
                                        0x915335b8, 0x37e17d16, 0xcb98319f, 0x27d98e37, 0x47e17d0f, 0x6ba17dc8, 0x0b93f5cb,
                                        0x6b943be0, 0x17d5d3d7, 0x0ba6a8a5, 0xbb6729da, 0xb5342276};
    Run(ctx, "names", [&](ToolScene &s) {
        size_t named = 0;
        const auto ask = [&](const Entry &entry, const uint32_t *ids, size_t count) {
            // Each alone, then with every later one: the first counts.
            for (size_t i = 0; i < count; ++i) {
                Thing &one = s.New<Thing>("one"), &several = s.New<Thing>("several");
                {
                    const InFake inFake;
                    one.faces[ids[i]] = &one;
                    for (size_t j = i; j < count; ++j) several.faces[ids[j]] = &several;
                }
                const std::string name = NameOf(s, entry, one.get());
                Log(Hex(ids[i]) + " is " + name + " and " + NameOf(s, entry, several.get()));
                named += !name.empty();
            }
            Thing &other = s.New<Thing>("other");
            Log("another is " + NameOf(s, entry, other.get()) + ", none is " + NameOf<void>(s, entry, nullptr));
        };
        ask(kWindowTypeName, kWindows, std::size(kWindows));
        ask(kWinProcName, kProcedures, std::size(kProcedures));
        Expect(s, named == std::size(kWindows) + std::size(kProcedures), "every interface has a name");
    });
}

// ---- The tree -------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_Tree, 0x675676)
{
    const ToolStands stands;
    const auto build = [](ToolScene &s) {
        WindowThing &outer = s.AddWindow("outer", 0x10, s.mainWindow);
        WindowThing &hidden = s.AddWindow("hidden", 0x11, outer, 0);
        s.AddWindow("deep", 0x12, hidden);
        s.AddWindow("frame twin", kFrameId, outer);
        s.AddWindow("unlisted", kUnlistedId, outer);
        const InFake inFake;
        // Buttons with a caption, with a tooltip only, and with neither.
        const char *const captions[] = {"Press", "", ""}, *const tooltips[] = {"not used", "a tip", ""};
        for (int i = 0; i < 3; ++i) {
            WindowThing &button = s.AddWindow("button" + N(i), 0x20 + i, outer);
            BoxThing &box = s.New<BoxThing>("face" + N(i), 0x20 + i);
            button.caption.FromChar(captions[i]);
            box.tooltip = tooltips[i];
            button.faces[cIGZWinBtn::kIID] = &box;
        }
        // Windows with a known procedure, an unknown one and none.
        for (int i = 0; i < 3; ++i) {
            WindowThing &host = s.AddWindow("host" + N(i), 0x30 + i, s.mainWindow);
            GenThing &gen = s.New<GenThing>("gen" + N(i));
            Thing &procedure = s.New<Thing>("procedure" + N(i));
            if (i == 0) procedure.faces[0x17d98e40] = &procedure;
            gen.procedure = i == 2 ? nullptr : procedure.get();
            host.faces[cIGZWinGen::kIID] = &gen;
        }
    };
    Run(ctx, "tree", [&](ToolScene &s) {
        build(s);
        s.Attach();
        s.CallVoid("AddWindowNode", kAddWindowNode, static_cast<void *>(nullptr));
        s.CallVoid("AddWindowNode", kAddWindowNode, s.mainWindow.inside.back()->get()); // a second time, under the root
        for (WindowThing *w : {s.mainWindow.inside[1], s.mainWindow.inside[1]->inside[0]->inside[0], &s.frame.window}) {
            Log("found " + Hex(s.Call<uint32_t>(kFindNode, w->get(), 0u)) + " " + Hex(s.Call<uint32_t>(kFindNode, w->get(), 3u)));
            s.CallVoid("ShowNode", kShowNode, w->get());
        }
        s.CallVoid("ShowNode", kShowNode, static_cast<void *>(nullptr));
        Expect(s, Logged("\"Press\"") && Logged("\"a tip\"") && Logged("kGZIID_cITSWinProcBuildPanel") && Logged("Unknown"),
               "the texts");
        Expect(s, Logged("tree.SetNodeSelected"), "a node was selected");
        Expect(s, !Logged("0x0c9e9580") && !Logged("0x4baffc15"), "two windows are left out");
    });
    Run(ctx, "no tree", [](ToolScene &s) {
        s.Remove(1);
        s.Attach();
        s.CallVoid("SetNodeVisible", kSetNodeVisible, 1u, 0u);
        Log("found " + Hex(s.Call<uint32_t>(kFindNode, s.mainWindow.get(), 0u)));
        s.CallVoid("ShowNode", kShowNode, s.mainWindow.get());
        s.CallVoid("Refresh", kRefresh);
    });
    Run(ctx, "full", [&](ToolScene &s) { // no more room for nodes: nothing under a refused one is asked for
        build(s);
        s.tree.room = 4;
        s.Attach();
    });
    uint32_t odd = 0;
    for (const uint32_t seed : fuzz::Seeds(20)) {
        std::mt19937 rng(seed);
        const uint32_t shown = rng(), background = rng(), visible = kDirty | (rng() & 1);
        odd += ((shown ^ background) & 1) != 0 && (visible & 1) == 0;
        Run(ctx, "colours " + N(seed), [&](ToolScene &s) {
            s.Attach();
            s.tree.shown = shown;
            s.tree.background = background;
            s.CallVoid("SetNodeVisible", kSetNodeVisible, visible, 1u);
            s.CallVoid("SetNodeVisible", kSetNodeVisible, visible, 77u);
        });
    }
    fuzz::RequireOccurred(ctx, "a hidden window's colour that is rounded", odd);
}

DIFF_TEST(cTSWinProcUITool_Bookmarks, 0x675963)
{
    const ToolStands stands;
    Run(ctx, "bookmarks", [](ToolScene &s) {
        WindowThing &plain = s.AddWindow("plain", 0x10, s.mainWindow), &named = s.AddWindow("named", 0x11, plain);
        named.caption.FromChar("Some caption");
        s.Attach();
        s.CallVoid("BookmarkWindow", kBookmarkWindow, plain.get());
        s.CallVoid("BookmarkWindow", kBookmarkWindow, named.get());
        s.CallVoid("BookmarkWindow", kBookmarkWindow, static_cast<void *>(nullptr));
        Expect(s, s.bookmarks.elements.size() == 2 && Logged("_(Some caption)"), "two bookmarks");
        const uint32_t changed = cGZWinListBox::kNotifySelectionChanged, doubled = cGZWinListBox::kNotifyDoubleClick;
        s.Send("another list", kOnCommand, Message(3, changed, 0x77, 0));
        s.Send("first", kOnCommand, Message(3, changed, kBookmarkList, 0));
        s.Send("second", kOnCommand, Message(3, changed, kBookmarkList, 1));
        Expect(s, s.d->mSelected == static_cast<void *>(named.get()), "the second is selected");
        s.Send("no such", kOnCommand, Message(3, changed, kBookmarkList, 9));
        s.gone.insert(U(plain.get()));
        s.Send("first, gone", kOnCommand, Message(3, changed, kBookmarkList, 0));
        s.Send("first, gone, twice", kOnCommand, Message(3, doubled, kBookmarkList, 0));
        s.Send("second, twice", kOnCommand, Message(3, doubled, kBookmarkList, 1));
        Expect(s, s.bookmarks.elements.size() == 1, "one is removed");
        s.bookmarks.elements[0] = 0;
        s.Send("empty", kOnCommand, Message(3, changed, kBookmarkList, 0));
        s.Send("another command", kOnCommand, Message(3, 0x1234, kBookmarkList, 0));
    });
    Run(ctx, "no list", [](ToolScene &s) { // and no tree, which goes with it
        s.Remove(kBookmarkList);
        s.Remove(1);
        s.Attach();
        s.CallVoid("BookmarkWindow", kBookmarkWindow, s.mainWindow.get());
        s.Send("list", kOnCommand, Message(3, cGZWinListBox::kNotifySelectionChanged, kBookmarkList, 0));
    });
}

// ---- The search -----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_Search, 0x676ae1)
{
    const ToolStands stands;
    const auto read = [](ToolScene &s) {
        uint32_t id = 0x5555;
        bool option = false;
        s.CallBool("ReadSearch", kReadSearch, &id, &option);
        Log(Hex(id) + "," + N(option));
    };
    Run(ctx, "search", [&](ToolScene &s) {
        WindowThing &outer = s.AddWindow("outer", 0x10, s.mainWindow);
        s.AddWindow("first", 0x20, outer);
        s.AddWindow("second", 0x20, s.mainWindow);
        s.AddWindow("third", 0x20, outer);
        read(s); // before there is a window
        s.Attach();
        read(s);
        s.CallVoid("FindNext", kFindNext); // nothing typed
        for (const char *text : {"0x20", "0x20", "0x20", "0x20", "16", "16", "0x98", "0x98", "", "32"}) {
            s.search.text = text;
            s.Press(0xe3);
        }
        Expect(s, Logged("result.SetCaption(3 of 3)") && Logged("result.SetCaption(1 of 1)") &&
                      Logged("result.SetCaption(No windows found)"),
               "the searches' results");
        // ORIGINAL-BUG: with the option on, the same window is found again.
        s.boxes[0xe2]->on = true;
        read(s);
        s.Press(0xe3);
        s.Press(0xe3);
        s.hasMainWindow = false;
        s.CallVoid("FindNext", kFindNext);
    });
    Run(ctx, "without its controls", [&](ToolScene &s) {
        s.Remove(0xe2);
        s.Attach();
        s.search.text = "7";
        read(s);
        s.Remove(0xe4);
        s.Press(0xe3);
    });
    Run(ctx, "without the box", [&](ToolScene &s) {
        s.Remove(0xe1);
        s.Attach();
        read(s);
        s.Press(0xe3);
    });
}

// ---- The memory in use ----------------------------------------------------------------------------------------------

enum ImageKind { kNoImages, kBitmap, kButton, kGen, kScrollbar, kScrollbar2, kText, kSlider, kImageKinds };

// Makes `w` a control of the kind, with pictures of some of the sizes; 0 for none.
void GiveImages(ToolScene &s, WindowThing &w, ImageKind kind, const std::array<uint32_t, 3> &sizes)
{
    const InFake inFake;
    Thing *images[3];
    for (int i = 0; i < 3; ++i) images[i] = sizes[i] != 0 ? &s.NewImage(sizes[i]) : nullptr;
    const std::string name = w.obj.label + ".face";
    const auto address = [](Thing *image) { return image ? U(image->get()) : 0u; };
    switch (kind) {
    case kBitmap: {
        BitmapThing &made = s.New<BitmapThing>(name, w.id);
        made.image = images[0];
        w.faces[cIGZWinBitmap::kIID] = &made;
        break;
    }
    case kButton: {
        BoxThing &made = s.New<BoxThing>(name, w.id);
        made.image = images[0];
        w.faces[cIGZWinBtn::kIID] = &made;
        break;
    }
    case kGen: {
        GenThing &made = s.New<GenThing>(name);
        made.image = images[0];
        w.faces[cIGZWinGen::kIID] = &made;
        break;
    }
    case kScrollbar: { // fakes: cIGZWinScrollbar
        Thing &made = s.New<Thing>(name);
        made.Get(&cIGZWinScrollbar::GetImage, [image = images[0]](const uint32_t *a) {
            if (image == nullptr) return 0u;
            std::memset(reinterpret_cast<void *>(a[0]), 0x11, 16);
            Out(a[1], image->get());
            *reinterpret_cast<int32_t *>(a[2]) = 1;
            return 1u;
        });
        w.faces[cIGZWinScrollbar::kIID] = &made;
        break;
    }
    case kScrollbar2: { // fakes: cIGZWinScrollbar2
        Thing &made = s.New<Thing>(name);
        made.Get(&cIGZWinScrollbar2::GetArrowsImage, [=] { return address(images[0]); });
        made.Get(&cIGZWinScrollbar2::GetContainerImage, [=] { return address(images[1]); });
        made.Get(&cIGZWinScrollbar2::GetThumbImage, [=] { return address(images[2]); });
        w.faces[cIGZWinScrollbar2::kIID] = &made;
        break;
    }
    case kText: {
        EditThing &made = s.New<EditThing>(name, w.id);
        made.back = images[0];
        made.vertical = images[1];
        made.horizontal = images[2];
        w.faces[cIGZWinTextEdit::kIID] = &made;
        break;
    }
    case kSlider: { // fakes: cIGZWinSlider
        Thing &made = s.New<Thing>(name);
        made.Get(&cIGZWinSlider::GetImage,
                 [image = images[0]](const uint32_t *a) { return EditThing::Picture(image, a); });
        w.faces[cIGZWinSlider::kIID] = &made;
        break;
    }
    default: break;
    }
}

struct Usage {
    uint32_t buffers = 1, video = 2, images = 3; // added to
};
Usage AskUsage(ToolScene &s, WindowThing *w, bool wholeTree)
{
    Usage usage;
    s.CallBool("AddMemoryUsage", kAddMemoryUsage, w ? w->get() : nullptr, &usage.buffers, &usage.video, &usage.images,
               kDirty | uint32_t(wholeTree));
    Log(N(usage.buffers) + " " + N(usage.video) + " " + N(usage.images));
    return usage;
}

// A random tree of up to `most` windows under the main one, the tool's own among them.
std::vector<WindowThing *> Populate(ToolScene &s, std::mt19937 &rng, uint32_t most)
{
    std::vector<WindowThing *> windows{&s.mainWindow, &s.window};
    for (uint32_t i = 0, count = 1 + rng() % most; i < count; ++i) {
        const uint32_t ids[] = {0x20, 0x21, 0x100 + i, 0x200 + i, rng() % 8 ? 0x300 + i : kUnlistedId};
        const uint32_t odds = rng();
        uint32_t flags = (odds & 7) != 0 ? cGZWin::kFlagVisible : 0;
        if (odds & 0x18) flags |= cGZWin::kFlagOwnBuffer;
        if ((odds & 0xe0) == 0) flags |= cGZWin::kFlagDrawsItself;
        if (odds & 0x100) flags |= cGZWin::kFlagEnabled | cGZWin::kFlagRaisable;
        WindowThing &made = s.AddWindow("w" + N(i), ids[rng() % 5], *windows[rng() % windows.size()], flags);
        made.left = int32_t(rng() % 900) - 50;
        made.top = int32_t(rng() % 700) - 50;
        made.width = int32_t(rng() % 300);
        made.height = int32_t(rng() % 200);
        if (rng() % 3 == 0) made.caption.FromChar("caption");
        std::array<uint32_t, 3> sizes;
        for (uint32_t &size : sizes) size = rng() % 4 == 0 ? 0 : 1 + rng() % 5000;
        GiveImages(s, made, ImageKind(rng() % kImageKinds), sizes);
        windows.push_back(&made);
    }
    return windows;
}

DIFF_TEST(cTSWinProcUITool_MemoryUsage, 0x6777f0)
{
    const ToolStands stands;
    // Each kind of control, with each of its pictures alone and with all.
    for (int kind = kNoImages; kind < kImageKinds; ++kind) {
        Run(ctx, "pictures " + N(kind), [&](ToolScene &s) {
            uint32_t found = 0;
            for (const std::array<uint32_t, 3> &sizes :
                 std::initializer_list<std::array<uint32_t, 3>>{{100, 0, 0}, {0, 30, 0}, {0, 0, 7}, {100, 30, 7}, {0, 0, 0}}) {
                s.d->mWindow = s.window.As<Win>();
                WindowThing &w = s.AddWindow("window", 9, s.mainWindow);
                GiveImages(s, w, ImageKind(kind), sizes);
                found += AskUsage(s, &w, false).images - 3;
            }
            Expect(s, (found != 0) == (kind != kNoImages), "the pictures were counted");
        });
    }
    uint32_t buffered = 0, direct = 0, shared = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        Run(ctx, "usage " + N(seed), [&](ToolScene &s) {
            std::mt19937 rng(seed);
            s.d->mWindow = s.window.As<Win>();
            const std::vector<WindowThing *> windows = Populate(s, rng, 12);
            if (rng() % 2 == 0) s.flags[&s.mainWindow] |= cGZWin::kFlagOwnBuffer;
            if (rng() % 8 == 0) s.flags[&s.mainWindow] &= ~cGZWin::kFlagVisible;
            for (WindowThing *w : windows) {
                for (const bool wholeTree : {false, true}) {
                    const Usage usage = AskUsage(s, w, wholeTree);
                    buffered += usage.buffers > 1;
                    direct += usage.video > 2;
                    shared += usage.video - 2 < usage.buffers - 1;
                }
            }
            AskUsage(s, nullptr, rng() % 2 == 0);
        });
    }
    fuzz::RequireOccurred(ctx, "buffers counted", buffered);
    fuzz::RequireOccurred(ctx, "buffers that go to the screen", direct);
    fuzz::RequireOccurred(ctx, "buffers that go into another", shared);
}

// ---- The selected window --------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_Details, 0x6770a4)
{
    const ToolStands stands;
    Run(ctx, "details", [](ToolScene &s) {
        s.CallVoid("before there is a window", kShowDetails);
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow, cGZWin::kFlagVisible | cGZWin::kFlagOwnBuffer);
        WindowThing &two = s.AddWindow("two", 0x11, one, 0);
        {
            const InFake inFake;
            one.caption.FromChar("Caption");
            GenThing &gen = s.New<GenThing>("gen of one");
            Thing &procedure = s.New<Thing>("procedure");
            gen.procedure = procedure.get();
            gen.image = &s.NewImage(1024);
            one.faces[cIGZWinGen::kIID] = &gen;
            GenThing &idle = s.New<GenThing>("gen of two");
            idle.image = &s.NewImage(1025);
            two.faces[cIGZWinGen::kIID] = &idle;
        }
        s.Attach();
        s.CallVoid("SelectWindow", kSelectWindow, one.get());
        s.search.text = "1";
        s.CallVoid("ShowNode", kShowNode, two.get());
        s.CallVoid("SelectWindow", kSelectWindow, two.get());
        s.CallVoid("SelectWindow", kSelectWindow, static_cast<void *>(nullptr));
        s.CallVoid("SelectWindow", kSelectWindow, one.get());
        s.gone.insert(U(one.get()));
        s.CallVoid("ShowDetails, gone", kShowDetails);
        Expect(s, s.d->mSelected == nullptr && Logged("no longer exists") && Logged("Children count: 1") &&
                      Logged("PB: 236K SRAM"),
               "the texts");
        for (const uint32_t id : kEdits) s.CallVoid("ShowNumber", kShowNumber, id);
        s.CallVoid("ShowNumber", kShowNumber, 0xe1u); // an edit box of another number
        s.CallVoid("ShowNumber", kShowNumber, 0x9999u);
    });
    Run(ctx, "few controls", [](ToolScene &s) {
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow);
        for (const uint32_t id : {0xc5u, 0xa3u, 0xcbu, 0xc7u, 0xe1u, 0xe3u}) s.Remove(id);
        s.products.clear(); // no frame
        s.Attach();
        s.CallVoid("SelectWindow", kSelectWindow, one.get());
        s.CallVoid("SelectWindow", kSelectWindow, static_cast<void *>(nullptr));
    });
    Run(ctx, "every number", [](ToolScene &s) {
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow);
        s.Attach();
        s.CallVoid("SelectWindow", kSelectWindow, one.get());
        s.CallVoid("ShowNumber", kShowNumber, 0xe1u); // an edit box of no number
        const auto type = [&s](uint32_t id, const char *text, uint32_t message, uint32_t key) {
            s.edits[id]->text = text;
            WindowMessage typed = Message(message, 0, key);
            typed.object = s.edits[id]->get();
            s.Send(("typed in " + Hex(id)).c_str(), kDoWinProcMessage, typed);
        };
        int32_t value = 40;
        for (const uint32_t id : kEdits) type(id, N(++value).c_str(), cGZWinTextEdit::kNotifyKey, 0xd);
        Expect(s, one.left == 45 - 1000 && one.top == 46 - 2000 && one.width == 43 && one.height == 44, "the numbers are taken");
        type(0xcb, "-9", cGZWinTextEdit::kNotifyFocusLost, 0);
        type(0xcb, "77", cGZWinTextEdit::kNotifyKey, 'x'); // not Enter
        type(0xcb, "", cGZWinTextEdit::kNotifyKey, 0xd);
        s.search.text = "5";
        WindowMessage other = Message(cGZWinTextEdit::kNotifyKey, 0, 0xd);
        other.object = s.search.get(); // no number of a window
        s.Send("typed elsewhere", kDoWinProcMessage, other);
        s.Send("typed nowhere", kDoWinProcMessage, Message(cGZWinTextEdit::kNotifyKey, 0, 0xd));
        s.CallVoid("SelectWindow", kSelectWindow, static_cast<void *>(nullptr));
        type(0xcc, "12", cGZWinTextEdit::kNotifyKey, 0xd);
    });
}

// ---- The window comes and goes --------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_Attached, 0x678187)
{
    const ToolStands stands;
    const auto attach = [](ToolScene &s) {
        s.AddWindow("one", 0x10, s.mainWindow);
        s.Attach();
        s.Dump("attached");
    };
    Run(ctx, "attached", [&](ToolScene &s) {
        s.buffers = {7, 5000, 3, 1024, 11, 9, 1025};
        attach(s);
        Expect(s, Logged("Total: 7 (5K). Cached: 3 (1K). Transient: 11/9 (2K)."), "the draw system's numbers");
        s.buffers = {};
        s.managerBoxes[0] = false;
        s.managerBoxes[1] = true;
        s.d->mTrackMouse = true;
        s.Press(0xc1);
        Expect(s, Logged("Total: 0 (0K)"), "a draw system without a total");
        s.Send("OnGenMessage6", kOnGenMessage6, Message(0));
        s.Dump("without its window");
        s.Press(0xc1);
        s.CallVoid("Refresh", kRefresh);
        s.Tick();
        s.Key('T', 4);
    });
    Run(ctx, "not inserted", [&](ToolScene &s) { s.inserts = false, attach(s); });
    Run(ctx, "no main window", [&](ToolScene &s) { s.hasMainWindow = false, attach(s); });
    Run(ctx, "no frame", [&](ToolScene &s) { s.products.clear(), attach(s); });
    Run(ctx, "no controls", [&](ToolScene &s) {
        s.window.children.clear();
        s.window.parts.clear();
        s.window.faces.erase(cIGZWinGen::kIID);
        attach(s);
    });
    Run(ctx, "no window", [](ToolScene &s) {
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage5", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
}

DIFF_TEST(cTSWinProcUITool_Messages, 0x675a7e)
{
    const ToolStands stands;
    Run(ctx, "messages", [](ToolScene &s) {
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow), &two = s.AddWindow("two", 0x11, s.mainWindow);
        constexpr uint32_t kSelected = cGZWinTreeView::kNotifySelectionChanged, kPainted = cGZWinGen::kPaintFinishedMessage;
        s.Send("tree, none yet", kDoWinProcMessage, Message(kSelected, 1));
        s.Send("painted, no frame yet", kDoWinProcMessage, Message(kPainted));
        s.Attach();
        s.Send("painted, nothing selected", kDoWinProcMessage, Message(kPainted));
        s.Send("another tree", kDoWinProcMessage, Message(kSelected, 2));
        s.tree.selected = 3;
        s.Send("tree", kDoWinProcMessage, Message(kSelected, 1));
        Expect(s, s.d->mSelected == static_cast<void *>(one.get()), "the node's window is selected");
        s.Send("painted", kDoWinProcMessage, Message(kPainted));
        s.gone.insert(U(two.get()));
        s.tree.selected = 4;
        s.Send("tree, gone", kDoWinProcMessage, Message(kSelected, 1));
        s.gone.insert(U(one.get()));
        s.Send("painted, gone", kDoWinProcMessage, Message(kPainted));
        Expect(s, s.d->mSelected == nullptr, "the window that is gone is forgotten");
        s.CallVoid("SelectWindow", kSelectWindow, s.mainWindow.get());
        s.tree.selected = 0;
        s.Send("tree, the root", kDoWinProcMessage, Message(kSelected, 1));
        s.tree.selected = Tool::kNoNode;
        s.Send("tree, none", kDoWinProcMessage, Message(kSelected, 1));
        s.Send("a key", kDoWinProcMessage, Message(5, 'T', 4)); // the base class's part
        s.Send("a command", kDoWinProcMessage, Message(3, 0x287259f6, 0xcf, 1));
        s.Send("another", kDoWinProcMessage, Message(0x7777));
    });
}

DIFF_TEST(cTSWinProcUITool_Buttons, 0x6786ac)
{
    const ToolStands stands;
    // Every button, with `w` selected before each.
    const auto pressAll = [](ToolScene &s, WindowThing *w) {
        const auto press = [&s, w](uint32_t button, uint32_t on) {
            if (w != nullptr) s.CallVoid("SelectWindow", kSelectWindow, w->get());
            s.Press(button, on);
        };
        for (uint32_t i = 0; i <= Tool::kFlagCount; ++i) press(kFlagBoxes + i, i % 3 != 0);
        for (const uint32_t id : kMoveButtons) press(id, 0);
        for (uint32_t id = 0xc1; id <= 0xc4; ++id)
            for (const uint32_t on : {1u, 0u}) press(id, on);
        for (const uint32_t id : {0xcfu, 0xd0u, 0xd1u, 0xd2u, 0xd3u, 0xcfu, 0xd4u, 0xa0u}) press(id, id == 0xcf);
    };
    Run(ctx, "no window yet", [&](ToolScene &s) { pressAll(s, nullptr); });
    Run(ctx, "nothing selected", [&](ToolScene &s) {
        s.Attach();
        pressAll(s, nullptr);
    });
    Run(ctx, "selected", [&](ToolScene &s) {
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow, 1 | cGZWin::kFlagRaisable);
        WindowThing &two = s.AddWindow("two", 0x11, one);
        s.Attach();
        for (WindowThing *w : {&one, &two}) pressAll(s, w);
        s.Press(0xc9);
        s.Press(0xc8);
        s.Press(0xca); // back to where it was
        Expect(s, Logged("winMgr.DoMessageBox(1,Sims2 UI Browser Help,") && Logged("mainWindow.MoveChildTowardStart(one)") &&
                      Logged("one.MoveChildTowardEnd(two)"),
               "the buttons");
    });
    Run(ctx, "closed", [](ToolScene &s) {
        s.Attach();
        s.Press(cGZWinGen::kResultClose);
        s.flags[&s.window] |= kModal;
        s.Press(cGZWinGen::kResultGoBack);
        Expect(s, Logged("winMgr.SendInputEvent"), "the modal run ends");
    });
    Run(ctx, "closed without a frame", [](ToolScene &s) {
        s.products.clear();
        s.Attach();
        s.Press(cGZWinGen::kResultClose);
    });
}

DIFF_TEST(cTSWinProcUITool_Keys, 0x678c42)
{
    const ToolStands stands;
    Run(ctx, "keys", [](ToolScene &s) {
        s.Key('T', 4); // before there is a window
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow);
        s.Attach();
        for (const bool selected : {false, true}) {
            if (selected) s.CallVoid("SelectWindow", kSelectWindow, one.get());
            for (const uint32_t key : {'B', 'E', 'P', 'V', 'T', 'Q', 'b'})
                for (const uint32_t modifiers : {0u, 4u, 3u, 0u}) s.Key(key, modifiers);
        }
        Expect(s, s.bookmarks.elements.size() == 1 && Logged("one.SetFlag(") && Logged("one hidden") == false, "the keys");
    });
}

DIFF_TEST(cTSWinProcUITool_Tick, 0x678db5)
{
    const ToolStands stands;
    Run(ctx, "ticks", [](ToolScene &s) {
        WindowThing &one = s.AddWindow("one", 0x10, s.mainWindow);
        WindowThing &own = s.AddWindow("own", 0x11, s.window);
        s.Tick(); // before there is a window
        s.Attach();
        s.Tick();
        // Off each side of the 800 x 601 screen, and at its very edges.
        const int32_t places[][2] = {{-1, 5}, {5, -1}, {811, 5}, {5, 624}, {810, 623}, {812, 625}, {-3, -3}, {0, 0}, {900, 900}};
        for (const auto &place : places) {
            s.window.left = place[0];
            s.window.top = place[1];
            s.Tick();
        }
        s.modal = true;
        s.Tick();
        s.Dump("after its modal run");
        s.Tick(); // and again
        s.flags[&s.window] |= kModal;
        s.Tick();
        s.flags[&s.window] &= ~kModal;
        s.d->mInModal = true;
        s.Tick();
        s.d->mInModal = false;
        s.modal = false;
        s.Press(0xcf, 1);
        for (WindowThing *under : {static_cast<WindowThing *>(nullptr), &one, &one, &s.window, &own, &s.mainWindow}) {
            s.underMouse = under;
            s.Tick();
        }
        Expect(s, s.d->mSelected == static_cast<void *>(s.mainWindow.get()) && Logged("winMgr.DoModal(window)") &&
                      Logged("window.MoveTo("),
               "what a tick does");
        s.flags[&s.window] &= ~cGZWin::kFlagVisible;
        s.Tick();
    });
}

// ---- All of it, at random -------------------------------------------------------------------------------------------

DIFF_TEST(cTSWinProcUITool_Sessions, 0x676d10)
{
    const ToolStands stands;
    uint32_t selected = 0, bookmarked = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Run(ctx, "session " + N(seed), [&](ToolScene &s) {
            std::mt19937 rng(seed);
            const std::vector<WindowThing *> windows = Populate(s, rng, 10);
            for (uint32_t &number : s.buffers) number = rng() % 100000;
            s.Attach();
            const auto pick = [&] { return windows[rng() % windows.size()]; };
            for (int step = 0; step < 25; ++step) {
                switch (rng() % 9) {
                case 0:
                    s.tree.selected = rng() % uint32_t(s.tree.nodes.size() + 1);
                    if (s.tree.selected == s.tree.nodes.size()) s.tree.selected = Tool::kNoNode;
                    s.Send("tree", kDoWinProcMessage, Message(cGZWinTreeView::kNotifySelectionChanged, 1));
                    break;
                case 1: s.Press(kFlagBoxes + rng() % Tool::kFlagCount, rng() & 1); break;
                case 2: s.Press(0xc6 + rng() % 5); break;
                case 3:
                    // The sibling buttons need a parent, which the main window has not.
                    if (s.d->mSelected != static_cast<void *>(s.mainWindow.get())) s.Press(0xd0 + rng() % 2);
                    break;
                case 4: s.Press(rng() % 2 ? 0xd2 : 0xc1); break;
                case 5:
                    s.search.text = rng() % 3 ? "0x20" : "33";
                    s.Press(0xe3);
                    break;
                case 6: s.Key("BEPVTX"[rng() % 6], rng() % 2 ? 4 : 0); break;
                case 7:
                    s.underMouse = pick();
                    s.mouseX = int32_t(rng() % 800);
                    s.Tick();
                    break;
                default: {
                    const uint32_t id = kEdits[rng() % 6];
                    s.edits[id]->text = N(int32_t(rng() % 1200) - 200);
                    WindowMessage typed = Message(cGZWinTextEdit::kNotifyKey, 0, 0xd);
                    typed.object = s.edits[id]->get();
                    s.Send("typed", kDoWinProcMessage, typed);
                }
                }
                selected += s.d->mSelected != nullptr;
                bookmarked += !s.bookmarks.elements.empty();
            }
        });
    }
    fuzz::RequireOccurred(ctx, "steps with a selected window", selected);
    fuzz::RequireOccurred(ctx, "steps with a bookmark", bookmarked);
}

} // namespace
} // namespace clothing_test
