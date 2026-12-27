// The window tree dump (host/shared/wintree.cpp; the "wintree" control command, host/control_wintree.cpp) on fake
// windows: slot numbers and calling conventions as the dump assumes them (thiscall, callee-cleaned; EnumChildren calls
// a cdecl callback), so a wrong slot or argument count reads the wrong fake function or unbalances the stack. Not a
// differential test (no original function): rva 0.
#include "difftest.h"

#include "../host/shared/wintree.h"
#include "game/game.h"
#include "rz/cRZString.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinText.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct FakeWin;
void *gVTable[96];
void *gOtherVTable[96];

struct FakeWin {
    void **vtable = gVTable;
    const char *name = "cGZWin";
    uint32_t id = 0;
    int32_t area[4] = {};
    uint32_t flags = 0;
    FakeWin *parent = nullptr;
    std::vector<FakeWin *> children;
    int countOverride = -1;
    bool faultArea = false;
    bool faultEnum = false;
};

using Callback = bool(__cdecl *)(void *parent, uint32_t id, void *child, void *data);

// __fastcall with an unused edx is thiscall's register use and stack cleanup.
void *__fastcall GetParent(FakeWin *self, void *) { return self->parent; }
uint32_t __fastcall GetChildCount(FakeWin *self, void *)
{
    return self->countOverride >= 0 ? static_cast<uint32_t>(self->countOverride) : static_cast<uint32_t>(self->children.size());
}
bool __fastcall EnumChildren(FakeWin *self, void *, uint32_t query, Callback callback, void *data)
{
    if (self->faultEnum) *static_cast<volatile int *>(nullptr) = 0;
    if (query != 0x22ba0121) return false; // "all children"; another id lists those with that interface
    for (FakeWin *child : self->children) callback(self, child->id, child, data);
    return true;
}
void __fastcall GetArea(FakeWin *self, void *, int32_t *out)
{
    if (self->faultArea) *static_cast<volatile int *>(nullptr) = 0;
    std::memcpy(out, self->area, sizeof(self->area));
}
uint32_t __fastcall GetId(FakeWin *self, void *) { return self->id; }
bool __fastcall IsFlagSet(FakeWin *self, void *, uint32_t mask) { return (self->flags & mask) != 0; }
void __fastcall Wrong(FakeWin *, void *) {}

void FillVTables()
{
    for (void *&slot : gVTable) slot = reinterpret_cast<void *>(&Wrong);
    // The slot numbers as facts (cGZWin's vtable 0xe52f54), not the header's constants, so a changed constant fails.
    gVTable[11] = reinterpret_cast<void *>(&GetParent);
    gVTable[15] = reinterpret_cast<void *>(&GetChildCount);
    gVTable[37] = reinterpret_cast<void *>(&EnumChildren);
    gVTable[55] = reinterpret_cast<void *>(&GetArea);
    gVTable[78] = reinterpret_cast<void *>(&GetId);
    gVTable[82] = reinterpret_cast<void *>(&IsFlagSet);
    for (void *&slot : gOtherVTable) slot = reinterpret_cast<void *>(&Wrong);
}

bool IsFake(const void *object) { return *static_cast<void *const *>(object) == gVTable; }
std::string NameOf(const void *object) { return static_cast<const FakeWin *>(object)->name; }
const wintree::Probe kProbe{&IsFake, &NameOf};

void Add(FakeWin &parent, FakeWin &child)
{
    parent.children.push_back(&child);
    child.parent = &parent;
}

} // namespace

DIFF_TEST(HostWinTree_Dump, 0)
{
    FillVTables();
    FakeWin top, panel, button, label, deep;
    top.name = "cGZWinMgrRoot";
    top.id = 0x1;
    top.area[2] = 1024, top.area[3] = 768;
    top.flags = 3;
    panel.name = "cGZWinGen";
    panel.id = 0xa1b2c3d4;
    panel.area[0] = 10, panel.area[1] = -20, panel.area[2] = 310, panel.area[3] = 180;
    panel.flags = 1;
    button.name = "cGZWinBtn";
    button.id = 0x42;
    button.area[2] = 64, button.area[3] = 32;
    button.flags = 2;
    label.name = "cGZWinText";
    label.id = 0x43;
    deep.name = "cGZWinFlatRect";
    deep.id = 7;
    Add(top, panel);
    Add(panel, button);
    Add(panel, label);
    Add(label, deep);

    if (wintree::Root(&deep, kProbe) != &top) ctx.Fail("Root from a leaf");
    if (wintree::Root(&top, kProbe) != &top) ctx.Fail("Root of the root");
    if (wintree::Root(nullptr, kProbe) != nullptr) ctx.Fail("Root of null");
    ++ctx.cases;

    std::string out;
    const uint32_t n = wintree::Dump(&top, kProbe, out);
    const char *expected = "cGZWinMgrRoot id=00000001 area=0,0,1024,768 vis ena children=1\n"
                           "  cGZWinGen id=a1b2c3d4 area=10,-20,310,180 vis dis children=2\n"
                           "    cGZWinBtn id=00000042 area=0,0,64,32 hid ena children=0\n"
                           "    cGZWinText id=00000043 area=0,0,0,0 hid dis children=1\n"
                           "      cGZWinFlatRect id=00000007 area=0,0,0,0 hid dis children=0\n";
    if (n != 5 || out != expected) ctx.Fail("dump (%u windows):\n%s", n, out.c_str());
    ++ctx.cases;

    // Child order is the list order; a different order is a different dump.
    std::swap(panel.children[0], panel.children[1]);
    std::string swapped;
    wintree::Dump(&top, kProbe, swapped);
    if (swapped == out || swapped.find("cGZWinText") > swapped.find("cGZWinBtn")) ctx.Fail("order:\n%s", swapped.c_str());
    ++ctx.cases;
}

// Captions (the host reads cGZWin's caption string; here the fake's caption field): written after the child count when
// not empty, escaped (quote, backslash, bytes outside 0x20..0x7e) and cut at kMaxCaption bytes.
std::string gCaptions[3];
std::string CaptionOf(const void *object)
{
    const uint32_t id = static_cast<const FakeWin *>(object)->id;
    return id < 3 ? gCaptions[id] : std::string();
}

DIFF_TEST(HostWinTree_Caption, 0)
{
    FillVTables();
    const wintree::Probe probe{&IsFake, &NameOf, &CaptionOf};
    FakeWin top, a, b;
    top.id = 0, a.id = 1, b.id = 2;
    gCaptions[0] = "";
    gCaptions[1] = std::string("Say \"hi\"\\\n\xe9", 11);
    gCaptions[2] = std::string(100, 'x');
    Add(top, a);
    Add(top, b);
    std::string out;
    wintree::Dump(&top, probe, out);
    const std::string expected = "cGZWin id=00000000 area=0,0,0,0 hid dis children=2\n"
                                 "  cGZWin id=00000001 area=0,0,0,0 hid dis children=0 text=\"Say \\x22hi\\x22\\x5c\\x0a\\xe9\"\n"
                                 "  cGZWin id=00000002 area=0,0,0,0 hid dis children=0 text=\"" + std::string(80, 'x') + "\"\n";
    if (out != expected) ctx.Fail("dump:\n%s", out.c_str());
    ++ctx.cases;
}

DIFF_TEST(HostWinTree_Odd, 0)
{
    FillVTables();
    FakeWin top, odd, faulty, listed, enumFault;
    top.name = "cTop";
    odd.vtable = gOtherVTable; // a child that isn't a window
    faulty.name = "cFaulty";
    faulty.faultArea = true;
    listed.name = "cListed";
    listed.countOverride = 3; // says 3, lists none
    enumFault.name = "cEnumFault";
    enumFault.faultEnum = true;
    enumFault.countOverride = 1;
    Add(top, odd);
    Add(top, faulty);
    Add(top, listed);
    Add(top, enumFault);
    std::string out;
    const uint32_t n = wintree::Dump(&top, kProbe, out);
    const char *expected = "cTop id=00000000 area=0,0,0,0 hid dis children=4\n"
                           "  ? (not a window)\n"
                           "  cFaulty (fault)\n"
                           "  cListed id=00000000 area=0,0,0,0 hid dis children=3 (listed 0)\n"
                           "  cEnumFault id=00000000 area=0,0,0,0 hid dis children=1 (fault listing children)\n";
    if (n != 4 || out != expected) ctx.Fail("odd dump (%u windows):\n%s", n, out.c_str());
    ++ctx.cases;

    // Root stops below a parent that isn't a window, and at a window that is its own parent.
    FakeWin child, self;
    child.parent = &odd;
    if (wintree::Root(&child, kProbe) != &child) ctx.Fail("Root under a non-window");
    self.parent = &self;
    if (wintree::Root(&self, kProbe) != &self) ctx.Fail("Root of a self-parent");
    if (wintree::Root(&odd, kProbe) != nullptr) ctx.Fail("Root of a non-window");
    ++ctx.cases;

    // A chain deeper than the limit ends in a marker instead of recursing on.
    std::vector<FakeWin> chain(wintree::kMaxDepth + 5);
    for (size_t i = 0; i + 1 < chain.size(); ++i) Add(chain[i], chain[i + 1]);
    std::string deep;
    const uint32_t m = wintree::Dump(&chain[0], kProbe, deep);
    if (m != static_cast<uint32_t>(wintree::kMaxDepth) || deep.find("... (deeper than the dump's limit)") == std::string::npos)
        ctx.Fail("depth limit: %u windows", m);
    ++ctx.cases;
}

// VisiblePath (the "whenstate" load states' window chains, host/shared/loadstate.h): each id a visible child of the one
// before; a hidden window, a wrong id, a non-window or a faulting child list breaks the chain; where two children share an
// id, a visible one later in the list still continues it.
DIFF_TEST(HostWinTree_VisiblePath, 0)
{
    FillVTables();
    FakeWin top, panel, hiddenTwin, puck, other, odd;
    top.id = 0x47a799ae;
    panel.id = 0xc9615a3f, panel.flags = 1;
    hiddenTwin.id = 0xc9615a3f, hiddenTwin.flags = 0; // same id, hidden, listed first
    puck.id = 0x4be6ed7d, puck.flags = 3;
    other.id = 0x4be6ed7d, other.flags = 1;
    odd.vtable = gOtherVTable;
    odd.id = 0xc9615a3f;
    Add(top, odd);
    Add(top, hiddenTwin);
    Add(top, panel);
    Add(panel, puck);
    Add(hiddenTwin, other); // reachable only through the hidden twin
    const uint32_t path[] = {0xc9615a3f, 0x4be6ed7d};
    if (!wintree::VisiblePath(&top, kProbe, path, 2)) ctx.Fail("visible chain not found");
    if (!wintree::VisiblePath(&top, kProbe, path, 1)) ctx.Fail("first link not found");
    if (!wintree::VisiblePath(&top, kProbe, path, 0)) ctx.Fail("an empty chain is found");
    ++ctx.cases;

    puck.flags = 2; // enabled, not visible: the chain through the visible panel breaks, the hidden twin's doesn't count
    if (wintree::VisiblePath(&top, kProbe, path, 2)) ctx.Fail("hidden leaf counted");
    puck.flags = 1;
    panel.flags = 0;
    if (wintree::VisiblePath(&top, kProbe, path, 2)) ctx.Fail("hidden middle counted");
    panel.flags = 1;
    const uint32_t wrong[] = {0xc9615a3f, 0x4be6ed7e};
    if (wintree::VisiblePath(&top, kProbe, wrong, 2)) ctx.Fail("wrong id counted");
    const uint32_t reversed[] = {0x4be6ed7d, 0xc9615a3f};
    if (wintree::VisiblePath(&top, kProbe, reversed, 2)) ctx.Fail("a grandchild counted as a child");
    if (wintree::VisiblePath(nullptr, kProbe, path, 2) || wintree::VisiblePath(&odd, kProbe, path, 0)) ctx.Fail("non-window root");
    ++ctx.cases;

    panel.faultEnum = true;
    if (wintree::VisiblePath(&top, kProbe, path, 2)) ctx.Fail("faulting child list counted");
    if (!wintree::VisiblePath(&top, kProbe, path, 1)) ctx.Fail("fault below the first link broke it");
    ++ctx.cases;
}

// Guarded RTTI probes (wintree::IsWindow, ClassName, FaceOf) on both the game image's vtables and our own real C++
// window classes: cGZWinBtn has cIGZWinBtn at +0 and cGZWin (cIGZWin) at +4; cGZWinText and cGZWinScrollbar2 have
// cGZWin at +0. Both modules' objects must be recognized and face-adjusted identically.
DIFF_TEST(HostWinTree_RttiBothModules, 0)
{
    const wintree::Modules modules{
        wintree::ModuleAt(GameAddress<void>(0)),
        wintree::ModuleAt(GetModuleHandleW(nullptr)),
    };
    if (modules.image.size == 0 || modules.ours.size == 0) ctx.Fail("ModuleAt failed");

    // Our real cGZWinBtn: +0 is cIGZWinBtn, +4 is cGZWin (the cIGZWin face).
    const void *ownBtn[2] = {cGZWinBtn::OwnVTable(), cGZWinBtn::OwnWinVTable()};
    if (wintree::IsWindow(&ownBtn[0], modules)) ctx.Fail("own cGZWinBtn +0 accepted as cIGZWin face");
    if (!wintree::IsWindow(&ownBtn[1], modules)) ctx.Fail("own cGZWinBtn +4 rejected as window");
    if (wintree::ClassName(&ownBtn[1], modules) != "cGZWinBtn")
        ctx.Fail("own cGZWinBtn name: %s", wintree::ClassName(&ownBtn[1], modules).c_str());
    if (wintree::FaceOf(&ownBtn[1], ".?AVcIGZWinBtn@@", modules) != &ownBtn[0])
        ctx.Fail("own cGZWinBtn +4 -> cIGZWinBtn face wrong");
    if (wintree::FaceOf(&ownBtn[0], ".?AVcIGZWin@@", modules) != &ownBtn[1])
        ctx.Fail("own cGZWinBtn +0 -> cIGZWin face wrong");
    ++ctx.cases;

    // Our real cGZWinText and cGZWinScrollbar2 (cGZWin at +0).
    const void *ownText[1] = {cGZWinText::OwnVTable()};
    const void *ownBar[1] = {cGZWinScrollbar2::OwnVTable()};
    if (!wintree::IsWindow(&ownText[0], modules) || wintree::ClassName(&ownText[0], modules) != "cGZWinText")
        ctx.Fail("own cGZWinText: %s", wintree::ClassName(&ownText[0], modules).c_str());
    if (wintree::FaceOf(&ownText[0], ".?AVcIGZWinBtn@@", modules) != nullptr)
        ctx.Fail("own cGZWinText matched cIGZWinBtn");
    if (!wintree::IsWindow(&ownBar[0], modules) || wintree::ClassName(&ownBar[0], modules) != "cGZWinScrollbar2")
        ctx.Fail("own cGZWinScrollbar2: %s", wintree::ClassName(&ownBar[0], modules).c_str());
    ++ctx.cases;

    // The game image's cGZWinBtn (+0 is 0xe53e14, +4 is 0xe53eec).
    const void *imgBtn[2] = {GameAddress<const void>(cGZWinBtn::kVTable), GameAddress<const void>(cGZWinBtn::kWinVTable)};
    if (wintree::IsWindow(&imgBtn[0], modules)) ctx.Fail("image cGZWinBtn +0 accepted as cIGZWin face");
    if (!wintree::IsWindow(&imgBtn[1], modules)) ctx.Fail("image cGZWinBtn +4 rejected as window");
    if (wintree::ClassName(&imgBtn[1], modules) != "cGZWinBtn")
        ctx.Fail("image cGZWinBtn name: %s", wintree::ClassName(&imgBtn[1], modules).c_str());
    if (wintree::FaceOf(&imgBtn[1], ".?AVcIGZWinBtn@@", modules) != &imgBtn[0])
        ctx.Fail("image cGZWinBtn +4 -> cIGZWinBtn face wrong");
    ++ctx.cases;

    // Non-window object in our module and a vtable outside both modules.
    cRZString nonWin;
    if (wintree::IsWindow(&nonWin, modules)) ctx.Fail("cRZString accepted as window");
    if (wintree::FaceOf(&nonWin, ".?AVcIGZWin@@", modules) != nullptr) ctx.Fail("cRZString matched cIGZWin");
    void *heapVt[2] = {nullptr, nullptr};
    void *badObj = &heapVt[1];
    if (wintree::IsWindow(&badObj, modules) || wintree::ClassName(&badObj, modules) != "?")
        ctx.Fail("out-of-module vtable accepted");
    ++ctx.cases;
}
