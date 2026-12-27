// Differential tests for three standalone leaf dialogs (lane 261220g, U9a), all cRZWinProc4-derived:
//   - cTSWinProcBulldozeDialog (src/ui/cTSWinProcBulldozeDialog.h, 0x2c bytes; +0 0xdff5ac, +8 0xdff618)
//   - cTSWinProcGroupNameDialog (src/ui/cTSWinProcGroupNameDialog.h, 0x1c bytes; +0 0xdeeda8)
//   - cTSWinProcTutorialDialog (src/ui/cTSWinProcTutorialDialog.h, 0x20 bytes; +0 0xe02198, +8 0xe02204)
//
// Ours is built with our constructors and dispatched through our compiler-emitted vtables; the original side runs the
// same calls through the game's. Both sides run in one world of recording fakes (tests/ui_world_fx.h) and the logs must be
// equal line for line. The script loader (0xb41b50), the string-table text (0x1d0e90) and the service call that answers a
// window (0xb41750) are stood in on both sides: they have tests of their own. The Manage Groups panel is a hand-made
// block both sides read: each side runs its own window getter (0x254680; ours reads mWindow) and answers (0x6e879a,
// 0x6e87b3; tested in tests/ui_winproc_manage_groups.cpp). It is for no Sim (+0x118 is 0), so naming only lets the button
// go. The tutorial's episode catalog and drawing body (0x7dacab, 0x7ca2b3) are stood in on both sides (tested in
// tests/ui_winproc_tutorial_episodes.cpp).

#include "code_patch.h"
#include "difftest.h"
#include "ui_world_fx.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "rz/MiscHelpersA.h"
#include "rz/cRZString.h"
#include "ts/cTSString.h"
#include "ui/cTSWinProcBulldozeDialog.h"
#include "ui/cTSWinProcGroupNameDialog.h"
#include "ui/cTSWinProcTutorialDialog.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace leafdlg_test {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBulldozeDialog+0", cTSWinProcBulldozeDialog::kOriginalVTable, &cTSWinProcBulldozeDialog::OwnVTable},
    {"cTSWinProcBulldozeDialog+8", cTSWinProcBulldozeDialog::kOriginalFaceVTable, &cTSWinProcBulldozeDialog::OwnFaceVTable},
    {"cTSWinProcGroupNameDialog+0", cTSWinProcGroupNameDialog::kOriginalVTable, &cTSWinProcGroupNameDialog::OwnVTable},
    {"cTSWinProcTutorialDialog+0", cTSWinProcTutorialDialog::kOriginalVTable, &cTSWinProcTutorialDialog::OwnVTable},
    {"cTSWinProcTutorialDialog+8", cTSWinProcTutorialDialog::kOriginalFaceVTable, &cTSWinProcTutorialDialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using uiworld::Fake;
namespace slot = uiworld::slot;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <class R, class... A> R CallSlot(void *face, unsigned slotNo, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slotNo]);
    return fn(face, a...);
}

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}
void WriteU32(void *p, size_t off, uint32_t v) { std::memcpy(static_cast<uint8_t *>(p) + off, &v, 4); }
uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Fmt(const char *tag, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s(%08x,%08x,%08x)", tag, a, b, c);
    return buf;
}

void Note(const std::string &line) { cc_test::cfx::Log(line); }
std::string B(bool v) { return v ? "true" : "false"; }

// The object's words after its vtable, with the world's fakes named (addresses differ between runs and sides).
std::string Dump(const uiworld::World &world, const void *object, size_t size, size_t skipFaceAt = 0, size_t byteAt = 0)
{
    std::string text;
    for (size_t off = 4; off < size; off += 4) {
        if (off == skipFaceAt) continue; // a second face's vtable word: the game's on one side, ours on the other
        uint32_t word = ReadU32(object, off);
        if (off == byteAt) word &= 0xff; // a bool: the bytes after it are padding the game leaves as they were
        const std::string name = world.Name(reinterpret_cast<const void *>(static_cast<uintptr_t>(word)));
        char buf[40];
        if (word != 0 && name != "<ptr>") std::snprintf(buf, sizeof(buf), " +%zx=%s", off, name.c_str());
        else std::snprintf(buf, sizeof(buf), " +%zx=%x", off, word);
        text += buf;
    }
    return text;
}

bool SameLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &orig,
              const std::vector<std::string> &ours)
{
    for (size_t i = 0; i < orig.size() && i < ours.size(); ++i)
        if (orig[i] != ours[i]) {
            ctx.Fail("%s differs at %zu: orig=[%s] ours=[%s]", what, i, orig[i].c_str(), ours[i].c_str());
            return false;
        }
    if (orig.size() != ours.size()) {
        ctx.Fail("%s log length: orig=%zu ours=%zu", what, orig.size(), ours.size());
        return false;
    }
    return true;
}

// ---- stand-ins (the same function runs under both sides) ----

const uiworld::World *gWorld = nullptr;
void *gDialog = nullptr;           // the dialog under test (named in logs by its offset)
void *gControlSet = nullptr;       // what the script loader answers
bool gLoadFails = false;
void *gListFake = nullptr;         // the tutorial's episode list (its face at +0x160 of what the builder answers)
std::string Who(const void *p) { return gWorld ? gWorld->Name(p) : std::string("?"); }

void __cdecl StandServiceCall(const void *window, uint32_t answer)
{
    Note("ServiceCall(" + Who(window) + "," + std::to_string(answer) + ")");
}

bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *proc,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    Note("LoadUIScript(" + Fmt("", instance, uint32_t(screenSized)) + ",arg=" + Who(scriptArg) +
         ",proc=" + (proc ? std::to_string(reinterpret_cast<intptr_t>(proc) - reinterpret_cast<intptr_t>(gDialog)) : std::string("null")) +
         ",out=" + B(out != nullptr) + ")");
    if (gLoadFails) return false;
    if (out) *out = static_cast<cIGZScriptableControlSet *>(gControlSet);
    return true;
}

cTSString *__fastcall StandTSString(cTSString *self, void *, uint16_t tbl, uint16_t entry, uint32_t grp, uint32_t rtype)
{
    Note("cTSString(" + Fmt("", tbl, entry, grp) + "," + std::to_string(rtype) + ")");
    self->mString.Construct();
    self->mString.mString = "words";
    self->mResourceType = rtype;
    self->mGroup = grp;
    self->mEntry = entry;
    self->mTable = tbl;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

void *__fastcall StandBuildList(void *memory)
{
    Note("buildList");
    ::operator delete(memory);
    return static_cast<uint8_t *>(gListFake) - 0x160;
}

void __fastcall StandShowEpisode(void *self, void *, void *episode)
{
    Note("showEpisode(" + std::to_string(reinterpret_cast<intptr_t>(self) - reinterpret_cast<intptr_t>(gDialog)) + "," +
         Who(episode) + ")");
}

// ---- recording fakes ----

// A control window: geometry, visibility and a caption, logging each call by its name.
struct Control {
    Fake fake;
    bool visible = false;
    int left, top, right, bottom;
    Control(const char *name, int l, int t, int r, int b) : fake(name), left(l), top(t), right(r), bottom(b)
    {
        uiworld::CountRefs(fake);
        const std::string n = name;
        fake.On(slot::kWinSetVisible, 1, [this, n](void *, const uint32_t *a) {
            Note(n + ".SetVisible(" + std::to_string(a[0]) + ")");
            visible = a[0] != 0;
            return 0u;
        });
        fake.On(slot::kWinHide, 0, [this, n](void *, const uint32_t *) {
            Note(n + ".Hide");
            visible = false;
            return 0u;
        });
        fake.On(slot::kWinIsVisible, 0, [this](void *, const uint32_t *) { return visible ? 1u : 0u; });
        fake.On(90, 1, [n](void *, const uint32_t *a) {
            Note(n + ".SetCaption(" + std::to_string(a[0] != 0) + ")");
            return 1u;
        });
        fake.On(slot::kWinMoveTo, 2, [this, n](void *, const uint32_t *a) {
            Note(n + ".MoveTo(" + std::to_string(int32_t(a[0])) + "," + std::to_string(int32_t(a[1])) + ")");
            top = int32_t(a[1]);
            return 0u;
        });
        fake.On(slot::kWinGetLeft, 0, [this](void *, const uint32_t *) { return uint32_t(left); });
        fake.On(slot::kWinGetTop, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        fake.On(slot::kWinGetBottom, 0, [this](void *, const uint32_t *) { return uint32_t(bottom); });
        fake.On(slot::kWinGetRight, 0, [this](void *, const uint32_t *) { return uint32_t(right); });
    }
    void *get() { return fake.get(); }
};

// The dialog's window (the world's) with the geometry and child lookup the dialogs use.
struct Window {
    uiworld::World &world;
    bool visible = false;
    int height = 200;
    int left = 7, top = 9;
    Fake *byId[4]{};
    uint32_t ids[4]{};
    int children = 0;
    bool recursive = false;
    void *parentOf = nullptr;
    Fake *hostFake = nullptr;
    uiworld::RefTracker *refs = nullptr;
    explicit Window(uiworld::World &w) : world(w)
    {
        Fake &win = world.window;
        win.On(slot::kWinSetVisible, 1, [this](void *, const uint32_t *a) {
            Note("window.SetVisible(" + std::to_string(a[0]) + ")");
            visible = a[0] != 0;
            return 0u;
        });
        win.On(slot::kWinHide, 0, [this](void *, const uint32_t *) {
            Note("window.Hide");
            visible = false;
            return 0u;
        });
        win.On(slot::kWinIsVisible, 0, [this](void *, const uint32_t *) { return visible ? 1u : 0u; });
        win.On(slot::kWinBringToFront, 0, [](void *, const uint32_t *) {
            Note("window.BringToFront");
            return 1u;
        });
        win.On(slot::kWinGetHeight, 0, [this](void *, const uint32_t *) { return uint32_t(height); });
        win.On(slot::kWinSetHeight, 1, [this](void *, const uint32_t *a) {
            Note("window.SetHeight(" + std::to_string(int32_t(a[0])) + ")");
            height = int32_t(a[0]);
            return 0u;
        });
        win.On(slot::kWinGetLeft, 0, [this](void *, const uint32_t *) { return uint32_t(left); });
        win.On(slot::kWinGetTop, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        win.On(slot::kWinGetParent, 0, [this](void *, const uint32_t *) { return U(parentOf); });
        win.On(slot::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            Note("window.QueryInterface(" + Fmt("", a[0]) + ")");
            if (a[0] != 0x5386d516 || hostFake == nullptr) {
                void *none = nullptr;
                std::memcpy(reinterpret_cast<void *>(a[1]), &none, sizeof none);
                return 0u;
            }
            if (refs) refs->Bump(*hostFake);
            void *host = hostFake->get();
            std::memcpy(reinterpret_cast<void *>(a[1]), &host, sizeof host);
            return 1u;
        });
        auto find = [this](const char *tag) {
            return [this, tag](void *, const uint32_t *a) {
                Note(std::string("window.") + tag + "(" + Fmt("", a[0], a[1]) + ")");
                for (int i = 0; i < children; ++i)
                    if (ids[i] == a[0]) {
                        if (refs) refs->Bump(*byId[i]);
                        void *child = byId[i]->get();
                        std::memcpy(reinterpret_cast<void *>(a[2]), &child, sizeof child);
                        return 1u;
                    }
                void *none = nullptr;
                std::memcpy(reinterpret_cast<void *>(a[2]), &none, sizeof none);
                return 0u;
            };
        };
        win.On(slot::kWinGetChildInterfaceDirect, 3, find("GetChildInterface"));
        win.On(slot::kWinGetChildInterface, 3, find("GetChildInterfaceRecursive"));
    }
    void Child(uint32_t id, Fake &f)
    {
        ids[children] = id;
        byId[children++] = &f;
    }
};

// A fake text edit (cIGZWinTextEdit): text, selection, its window.
void MakeEdit(Fake &edit, Fake &editWindow)
{
    uiworld::CountRefs(edit);
    edit.On(5, 0, [&editWindow](void *, const uint32_t *) { return U(editWindow.get()); });
    edit.On(47, 1, [](void *, const uint32_t *) {
        Note("edit.GetText");
        return 0u;
    });
    edit.On(50, 2, [](void *, const uint32_t *a) {
        Note("edit.SetText(" + std::string(a[0] != 0 ? reinterpret_cast<const cIGZString *>(a[0])->ToChar() : "null") + "," +
             std::to_string(a[1] & 0xff) + ")");
        return 1u;
    });
    edit.On(81, 2, [](void *, const uint32_t *a) {
        Note("edit.SetSelection(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
        return 1u;
    });
}

// The script loader's answer: a control set whose window at index 0 is `window` (or none).
struct ControlSet {
    Fake fake{"ctlset"};
    uiworld::World &world;
    Fake *window = nullptr;
    explicit ControlSet(uiworld::World &w) : world(w)
    {
        uiworld::CountRefs(fake);
        fake.On(8, 1, [this](void *, const uint32_t *a) {
            Note("ctlset.GetWindowAt(" + std::to_string(a[0]) + ")");
            return window ? U(window->get()) : 0u;
        });
        world.all.push_back(&fake);
    }
};

void NoteResult(const char *tag, uint32_t value) { Note(std::string(tag) + "=" + std::to_string(value)); }

// What a command path does for a spread of messages (the dialog sees the control through the message's second word).
template <class Dlg> void DriveCommands(void *dlg, ifaces::cIGZWin *win, const uint32_t *controls, size_t nControls, uint32_t command)
{
    WindowMessage message{};
    for (uint32_t param1 : {command, command + 1, 0u}) {
        for (size_t i = 0; i < nControls; ++i) {
            message.param1 = static_cast<int32_t>(param1);
            message.param2 = static_cast<int32_t>(controls[i]);
            Note("command(" + Fmt("", param1, controls[i]) + ")=" + B(CallSlot<bool>(dlg, 13, win, &message)));
            Note("button(" + Fmt("", param1, controls[i]) + ")=" + B(CallSlot<bool>(dlg, 25, win, &message)));
            Note("buttonNoWin(" + Fmt("", param1, controls[i]) + ")=" +
                 B(CallSlot<bool>(dlg, 25, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        }
    }
}

// A QueryInterface through `face`: the answer, how far into the object it points and the count.
void DriveQueryInterface(void *dlg, void *face, std::initializer_list<uint32_t> iids)
{
    for (uint32_t iid : iids) {
        Note("qiNull(" + Fmt("", iid) + ")=" + B(CallSlot<bool>(face, 0, iid, static_cast<void **>(nullptr))));
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
        const bool ok = CallSlot<bool>(face, 0, iid, &out);
        Note("qi(" + Fmt("", iid) + ")=" + B(ok) + " at=" +
             (ok ? std::to_string(reinterpret_cast<intptr_t>(out) - reinterpret_cast<intptr_t>(dlg))
                 : std::string(out == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au)) ? "untouched" : "written")) +
             " refs=" + std::to_string(ReadU32(dlg, 4)));
        if (ok) CallSlot<uint32_t>(out, 2);
    }
}

} // namespace leafdlg_test

using namespace leafdlg_test;

// ---- cTSWinProcBulldozeDialog ----

namespace leafdlg_test {

// The lot world of ArrangeForLot: globals -> neighbourhood / family manager, a lot (or none) with a flag and a family.
struct LotWorld {
    Fake neighborhood{"neighborhood"}, families{"families"}, lot{"lot"}, family{"family"};
    bool haveLot = true, haveFamily = true, flag = true;
    explicit LotWorld(uiworld::World &world)
    {
        for (Fake *f : {&neighborhood, &families, &lot, &family}) {
            uiworld::CountRefs(*f);
            world.all.push_back(f);
        }
        world.globals.On(6, 0, [this](void *, const uint32_t *) { return U(neighborhood.get()); });
        world.globals.On(9, 0, [this](void *, const uint32_t *) { return U(families.get()); });
        neighborhood.On(56, 1, [this](void *, const uint32_t *a) {
            Note("neighborhood.FindLotByName(" +
                 std::string(a[0] != 0 ? reinterpret_cast<const cIGZString *>(a[0])->ToChar() : "null") + ")");
            return haveLot ? U(lot.get()) : 0u;
        });
        lot.On(18, 0, [](void *, const uint32_t *) {
            Note("lot.GetLotNumber");
            return 42u;
        });
        lot.On(26, 0, [this](void *, const uint32_t *) {
            Note("lot.GetLotFlag");
            return flag ? 1u : 0u;
        });
        families.On(10, 1, [this](void *, const uint32_t *a) {
            Note("families.GetFamilyByLot(" + std::to_string(a[0]) + ")");
            return haveFamily ? U(family.get()) : 0u;
        });
    }
};

} // namespace leafdlg_test


namespace leafdlg_test {

// The list control's host (cIGZWinGen-like): SetWinProc logs which dialog (by offset) became its procedure.
void MakeHost(Fake &host)
{
    uiworld::CountRefs(host);
    host.On(7, 1, [](void *, const uint32_t *a) {
        Note("host.SetWinProc(" +
             std::to_string(reinterpret_cast<intptr_t>(reinterpret_cast<void *>(a[0])) - reinterpret_cast<intptr_t>(gDialog)) + ")");
        return 1u;
    });
}

// Builds the dialog on one side: the game's constructor over a zeroed block (original), or ours.
template <class Dlg> void *Build(difftest::Context &ctx, int side, uint32_t rva)
{
    if (side == 0) {
        void *block = GameNew(Dlg::kSize);
        std::memset(block, 0, Dlg::kSize);
        ctx.Original<void *(__thiscall *)(void *)>(rva)(block);
        return block;
    }
    return static_cast<void *>(static_cast<cRZWinProc4 *>(new Dlg()));
}

bool VtOk(difftest::Context &ctx, void *dlg, int side, uint32_t vt, uint32_t faceVt, const char *name)
{
    const vtpair::Side which = side ? vtpair::Side::Ours : vtpair::Side::Original;
    if (!vtpair::IsTableOf(ReadU32(dlg, 0), which, vt) || (faceVt && !vtpair::IsTableOf(ReadU32(dlg, 8), which, faceVt))) {
        ctx.Fail("%s constructor vtable words (side %d)", name, side);
        return false;
    }
    return true;
}

} // namespace leafdlg_test

DIFF_TEST(TSWinProcBulldozeDialog_SlotsAndShow, 0x7affb5)
{
    // Also covers: 0x7affff, 0x7b009a, 0x7b03ed, 0x7b04f4, 0x7b04af, 0x7b060b, 0x7b0702, 0x7b0765.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn endStand(0xb41750, &ServiceCallWithHeld, &StandServiceCall);
    shape::StandIn loadStand(0xb41b50, &LoadUIScript, &StandLoadUIScript);
    shape::StandIn strStand(0x1d0e90,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                            &StandTSString);
    uiworld::World world(ctx);
    gWorld = &world;
    Control first("text1", 10, 20, 100, 40), second("text2", 10, 50, 100, 70), panel("panel", 5, 90, 100, 150);
    Fake host("host");
    MakeHost(host);
    ControlSet script(world);
    for (Fake *f : {&first.fake, &second.fake, &panel.fake, &host}) world.all.push_back(f);
    world.parent.On(slot::kWinRemoveChild, 1, [](void *, const uint32_t *) {
        Note("parent.RemoveChild");
        return 1u;
    });
    LotWorld lots(world);
    Window win(world);
    win.Child(0xa1, first.fake);
    win.Child(0xa2, second.fake);
    win.Child(0xa3, panel.fake);
    win.hostFake = &host;
    script.window = &world.window;
    gControlSet = script.fake.get();
    uint32_t modalResult = 5;
    world.winMgr.On(slot::kWinMgrDoModal, 1, [&](void *, const uint32_t *a) {
        Note("winMgr.DoModal(" + world.Name(reinterpret_cast<void *>(a[0])) + ")");
        return modalResult;
    });

    uiworld::RefTracker refs;
    for (Fake *f : {&first.fake, &second.fake, &panel.fake, &host, &script.fake,
                    &lots.neighborhood, &lots.families, &lots.lot, &lots.family}) {
        refs.Track(*f);
    }
    win.refs = &refs;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        world.ResetRefs();
        refs.Reset();
        cc_test::cfx::gLog.clear();
        void *dlg = Build<cTSWinProcBulldozeDialog>(ctx, side, 0x7affb5);
        if (!VtOk(ctx, dlg, side, cTSWinProcBulldozeDialog::kOriginalVTable, cTSWinProcBulldozeDialog::kOriginalFaceVTable,
                  "cTSWinProcBulldozeDialog"))
            return;
        gDialog = dlg;
        void *face = static_cast<uint8_t *>(dlg) + 8;
        auto arrange = [&](const cIGZString *name) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, const cIGZString *)>(0x7b009a)(dlg, name);
            else static_cast<cTSWinProcBulldozeDialog *>(static_cast<cRZWinProc4 *>(dlg))->ArrangeForLot(name);
        };
        auto reset = [&] {
            first.visible = second.visible = panel.visible = false;
            panel.top = 90;
            panel.bottom = 150;
            win.height = 200;
            win.visible = false;
        };
        reset();
        win.parentOf = world.parent.get();
        gLoadFails = false;
        Note("ctor:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        CallSlot<uint32_t>(dlg, 1); // a reference of the test's: the probes' Release never frees the object
        auto *wnd = static_cast<ifaces::cIGZWin *>(world.window.get());
        WindowMessage message{};
        cRZString lot("lot");

        DriveQueryInterface(dlg, dlg, {cITSWinProcBulldozeDialog::kIID, 1u, 0x5386d516u});
        DriveQueryInterface(dlg, face, {cITSWinProcBulldozeDialog::kIID, 1u});

        // Without a window: Show is refused (and clears the busy flag), a lot changes nothing.
        WriteU32(dlg, 0xc, 1);
        Note("showNoWindow=" + std::to_string(CallSlot<uint32_t>(face, 4, static_cast<const cIGZString *>(&lot))));
        Note("busyCleared:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        arrange(&lot);
        Note("arrangeNoWindow:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        const uint32_t kControls[] = {0xa1, 0xa2, 0xa3, 0x77};
        DriveCommands<cTSWinProcBulldozeDialog>(dlg, wnd, kControls, 4, cTSWinProcBulldozeDialog::kCommandControl);

        // LoadWindow: no output slot, a failed load, then the script's first window (parent, procedure).
        Note("loadNull=" + B(CallSlot<bool>(face, 3, static_cast<cIGZScriptableControlSet **>(nullptr))));
        gLoadFails = true;
        cIGZScriptableControlSet *set = nullptr;
        Note("loadFail=" + B(CallSlot<bool>(face, 3, &set)));
        gLoadFails = false;
        Note("loadOk=" + B(CallSlot<bool>(face, 3, &set)) + " set=" + (set == script.fake.get() ? "script" : "other"));

        // The window arrives: null is refused; then the three controls are found and the gaps measured.
        Note("keepNull=" + B(CallSlot<bool>(dlg, 6, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        Note("keep=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("keptDump:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        win.children = 2; // the panel is gone: no gaps, the old panel is let go
        Note("keepNoPanel=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("noPanelDump:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        win.children = 3;
        Note("keepAgain=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));

        // Each wording, and no lot / a missing name.
        struct Case { bool haveLot, haveFamily, flag; };
        for (const Case &c : {Case{true, true, true}, Case{true, true, false}, Case{true, false, true}, Case{true, false, false},
                              Case{false, true, true}}) {
            reset();
            lots.haveLot = c.haveLot;
            lots.haveFamily = c.haveFamily;
            lots.flag = c.flag;
            arrange(&lot);
            Note("arranged(" + Fmt("", c.haveLot, c.haveFamily, c.flag) + "):" +
                 Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc) + " h=" + std::to_string(win.height) +
                 " vis=" + std::to_string(first.visible) + std::to_string(second.visible) + std::to_string(panel.visible));
        }
        reset();
        arrange(nullptr);
        lots.haveLot = lots.haveFamily = lots.flag = true;

        // The buttons in each wording.
        for (uint32_t mode = 0; mode <= 5; ++mode) {
            WriteU32(dlg, 0x10, mode);
            Note("mode " + std::to_string(mode));
            DriveCommands<cTSWinProcBulldozeDialog>(dlg, wnd, kControls, 4, cTSWinProcBulldozeDialog::kCommandControl);
        }

        // Show: the whole run (centred, modal, hidden again), a run under way, and without a window manager.
        reset();
        Note("show=" + std::to_string(CallSlot<uint32_t>(face, 4, static_cast<const cIGZString *>(&lot))));
        Note("shown:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        WriteU32(dlg, 0xc, 1);
        Note("showBusy=" + std::to_string(CallSlot<uint32_t>(face, 4, static_cast<const cIGZString *>(&lot))));
        world.haveWinMgr = false;
        Note("showNoMgr=" + std::to_string(CallSlot<uint32_t>(face, 4, static_cast<const cIGZString *>(&lot))));
        world.haveWinMgr = true;
        Note("noMgr:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));

        // The window goes: everything let go; the destructor lets go of what is held then.
        Note("lose=" + B(CallSlot<bool>(dlg, 7, wnd, &message)));
        Note("lostDump:" + Dump(world, dlg, cTSWinProcBulldozeDialog::kSize, 8, 0xc));
        CallSlot<bool>(dlg, 6, wnd, &message);
        CallSlot<void *>(dlg, 5, 1u);
        logs[side] = cc_test::cfx::gLog;
    }
    SameLogs(ctx, "cTSWinProcBulldozeDialog", logs[0], logs[1]);
}

DIFF_TEST(TSWinProcGroupNameDialog_SlotsAndShow, 0x6e6709)
{
    // Also covers: 0x6e69de, 0x6e793d, 0x6e9e4d, 0x6ea727, 0x6ea4da, 0x6e99f5, 0x6e7d60, 0x6e976a, 0x6e8a2f, 0x6e84a3.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn endStand(0xb41750, &ServiceCallWithHeld, &StandServiceCall);
    shape::StandIn loadStand(0xb41b50, &LoadUIScript, &StandLoadUIScript);
    uiworld::World world(ctx);
    gWorld = &world;
    world.cells.Set(uiworld::kCellWinMgrCache, world.winMgr.get());
    Control firstButton("button1", 0, 0, 10, 10), secondButton("button2", 0, 0, 10, 10), editWin("editWin", 0, 0, 10, 10);
    Fake edit("edit"), objFake("panelObject");
    MakeEdit(edit, editWin.fake);
    uiworld::CountRefs(objFake);
    objFake.On(9, 1, [](void *, const uint32_t *a) {
        Note("panelObject.Slot9(" + std::to_string(a[0]) + ")");
        return 0u;
    });
    for (Fake *f : {&firstButton.fake, &secondButton.fake, &editWin.fake, &edit, &objFake}) world.all.push_back(f);
    world.parent.On(slot::kWinGetWidth, 0, [](void *, const uint32_t *) { return 500u; });
    world.parent.On(slot::kWinGetHeight, 0, [](void *, const uint32_t *) { return 400u; });
    world.parent.On(slot::kWinGetLeft, 0, [](void *, const uint32_t *) { return 3u; });
    world.parent.On(slot::kWinGetTop, 0, [](void *, const uint32_t *) { return 4u; });
    world.parent.On(slot::kWinMoveTo, 2, [](void *, const uint32_t *a) {
        Note("parent.MoveTo(" + std::to_string(int32_t(a[0])) + "," + std::to_string(int32_t(a[1])) + ")");
        return 0u;
    });
    world.winMgr.On(38, 1, [&](void *, const uint32_t *a) {
        Note("winMgr.SetFocus(" + world.Name(reinterpret_cast<void *>(a[0])) + ")");
        return 1u;
    });
    Window win(world);
    win.Child(0xa000, firstButton.fake);
    win.Child(0xa001, secondButton.fake);
    win.Child(1, edit);
    ControlSet script(world);
    script.window = &world.window;
    gControlSet = script.fake.get();

    // The foreign panel the dialog serves (each side's 0x254680 / 0x6e879a / 0x6e87b3 run over this block): its window at
    // +0xb8, an object at +0x88 told of a cancel, a flag at +0x90, and no caller at +0x118 (so naming adds no group).
    alignas(8) uint8_t ownerBlock[0x140];

    uiworld::RefTracker refs;
    for (Fake *f : {&firstButton.fake, &secondButton.fake, &editWin.fake, &edit, &objFake, &script.fake}) {
        refs.Track(*f);
    }
    win.refs = &refs;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        world.ResetRefs();
        refs.Reset();
        cc_test::cfx::gLog.clear();
        std::memset(ownerBlock, 0, sizeof ownerBlock);
        WriteU32(ownerBlock, 0xb8, U(world.parent.get()));
        WriteU32(ownerBlock, 0x88, U(objFake.get()));
        WriteU32(ownerBlock, 0x90, 1);
        void *dlg = Build<cTSWinProcGroupNameDialog>(ctx, side, 0x6e6709);
        if (!VtOk(ctx, dlg, side, cTSWinProcGroupNameDialog::kOriginalVTable, 0, "cTSWinProcGroupNameDialog")) return;
        gDialog = dlg;
        auto *wnd = static_cast<ifaces::cIGZWin *>(world.window.get());
        WindowMessage message{};
        cRZString name("group");
        const cIGZString *nameArg = &name;
        auto dump = [&] { return Dump(world, dlg, cTSWinProcGroupNameDialog::kSize); };
        auto ownerDump = [&] { return " flag=" + std::to_string(ReadU32(ownerBlock, 0x90)); };
        Note("ctor:" + dump());
        CallSlot<uint32_t>(dlg, 1); // a reference of the test's: the probes' Release never frees the object

        // Nothing loaded yet: every action is refused, Show and Detach with no window do nothing visible.
        Note("accept=" + B(CallSlot<bool>(dlg, 30)));
        Note("cancel=" + B(CallSlot<bool>(dlg, 31)));
        Note("showNoWindow=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        CallSlot<void>(dlg, 26);
        const uint32_t kControls[] = {0xa000, 0xa001, 0x77};
        DriveCommands<cTSWinProcGroupNameDialog>(dlg, wnd, kControls, 3, cTSWinProcGroupNameDialog::kCommandControl);

        // Attach loads the script over the panel's window; Detach forgets the panel.
        CallSlot<void>(dlg, 27, static_cast<void *>(ownerBlock));
        Note("attached:" + dump());

        // The window arrives: the controls are found, then lost, then found again.
        Note("keep=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("kept:" + dump());
        Note("keepNull=" + B(CallSlot<bool>(dlg, 6, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        Note("keptNull:" + dump());
        Note("window=" + world.Name(CallSlot<void *>(dlg, 29)));
        Note("keepAgain=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));

        // Keys: Escape cancels (and hides); others are the base's.
        for (uint32_t id : {uint32_t(WindowMessage::kKeyDown), uint32_t(WindowMessage::kKeyUp), 0u}) {
            for (int32_t key : {0x1b, 0x41}) {
                message.id = id;
                message.param1 = key;
                message.param2 = 0;
                message.param3 = 0;
                Note("key(" + Fmt("", id, uint32_t(key)) + ")=" + B(CallSlot<bool>(dlg, 3, wnd, &message)) + ownerDump());
                WriteU32(ownerBlock, 0x90, 1);
            }
        }
        message = WindowMessage{};
        DriveCommands<cTSWinProcGroupNameDialog>(dlg, wnd, kControls, 3, cTSWinProcGroupNameDialog::kCommandControl);
        Note("afterCommands" + ownerDump());

        // Show: the name goes in, the dialog is centred in the panel's window and the edit gets the focus.
        Note("show=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        world.windowWidth = 500;
        world.windowHeight = 400;
        Note("showAgain=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        Note("accept=" + B(CallSlot<bool>(dlg, 30)));
        Note("cancel=" + B(CallSlot<bool>(dlg, 31)) + ownerDump());

        // Centring moves the window when either coordinate differs: one at a time, then the edit is gone.
        for (int variant = 0; variant < 2; ++variant) {
            world.windowWidth = variant == 0 ? 486 : 300; // x = 7: the window's own left
            win.height = variant == 0 ? 200 : 382;        // y = 9: the window's own top
            Note("centre" + std::to_string(variant) + "=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        }
        win.height = 200;
        win.children = 2; // the edit is gone from the window
        Note("keepNoEdit=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("showNoEdit=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        Note("acceptNoEdit=" + B(CallSlot<bool>(dlg, 30)) + ownerDump());
        win.children = 3;
        Note("keepEdit=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        world.windowWidth = 300;
        world.windowHeight = 200;

        // Without a panel: the same actions skip the panel's side.
        CallSlot<void>(dlg, 26);
        Note("detached:" + dump());
        Note("showNoOwner=" + B(CallSlot<bool>(dlg, 28, nameArg)));
        Note("acceptNoOwner=" + B(CallSlot<bool>(dlg, 30)));
        Note("cancelNoOwner=" + B(CallSlot<bool>(dlg, 31)));

        Note("lose=" + B(CallSlot<bool>(dlg, 7, wnd, &message)));
        Note("lost:" + dump());
        CallSlot<bool>(dlg, 6, wnd, &message);
        CallSlot<void *>(dlg, 5, 1u);
        logs[side] = cc_test::cfx::gLog;
    }
    SameLogs(ctx, "cTSWinProcGroupNameDialog", logs[0], logs[1]);
}

DIFF_TEST(TSWinProcTutorialDialog_SlotsAndShow, 0x7ca0c8)
{
    // Also covers: 0x7ca112, 0x7ca19a, 0x7ca25c, 0x7ca2a1, 0x7ca7a4, 0x7ca8d4, 0x7ca9ce, 0x7caa01, 0x7caa46.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn endStand(0xb41750, &ServiceCallWithHeld, &StandServiceCall);
    shape::StandIn loadStand(0xb41b50, &LoadUIScript, &StandLoadUIScript);
    shape::StandIn buildList(0x7dacab, const_cast<uint8_t *>(&cTSWinProcTutorialEpisodeCatalog_Constructor), &StandBuildList);
    shape::StandIn showEpisode(0x7ca2b3, &cTSWinProcTutorialDialog::ShowEpisode, &StandShowEpisode);
    uiworld::World world(ctx);
    gWorld = &world;
    Fake host("host"), catalog("catalog"), episode("episode"), listHost("listHost");
    MakeHost(host);
    uiworld::CountRefs(catalog);
    uiworld::CountRefs(episode);
    uiworld::CountRefs(listHost);
    uiworld::RefTracker refs;
    catalog.On(slot::kQueryInterface, 2, [&](void *, const uint32_t *a) {
        Note("catalog.QueryInterface(" + Fmt("", a[0]) + ")");
        refs.Bump(host);
        void *self = host.get();
        std::memcpy(reinterpret_cast<void *>(a[1]), &self, sizeof self);
        return 1u;
    });
    catalog.On(3, 1, [](void *, const uint32_t *a) {
        Note("catalog.SelectEntry(" + std::to_string(int32_t(a[0])) + ")");
        return 0u;
    });
    catalog.On(8, 2, [](void *, const uint32_t *a) {
        Note("catalog.Configure(" + std::to_string(int32_t(a[0])) + "," + std::to_string(int32_t(a[1])) + ")");
        return 0u;
    });
    catalog.On(9, 0, [&](void *, const uint32_t *) {
        Note("catalog.GetChosenEpisode");
        return U(episode.get());
    });
    for (Fake *f : {&host, &catalog, &episode, &listHost}) world.all.push_back(f);
    gListFake = catalog.get();
    world.parent.On(slot::kWinRemoveChild, 1, [](void *, const uint32_t *) {
        Note("parent.RemoveChild");
        return 1u;
    });
    Window win(world);
    win.Child(0xa008, listHost);
    win.hostFake = &listHost;
    listHost.On(7, 1, [](void *, const uint32_t *a) {
        Note("listHost.SetWinProc(" + Fmt("", a[0] != 0) + ")");
        return 1u;
    });
    ControlSet script(world);
    script.window = &world.window;
    gControlSet = script.fake.get();
    // The dialog is busy while its window is run and hidden: another Show then is refused.
    auto busy = [] { return " busy=" + std::to_string(static_cast<const uint8_t *>(gDialog)[0xc]); };
    world.window.On(slot::kWinHide, 0, [&](void *, const uint32_t *) {
        Note("window.Hide" + busy());
        win.visible = false;
        return 0u;
    });
    uint32_t modalResult = 0;
    world.winMgr.On(slot::kWinMgrDoModal, 1, [&](void *, const uint32_t *a) {
        Note("winMgr.DoModal(" + world.Name(reinterpret_cast<void *>(a[0])) + ")" + busy());
        return modalResult;
    });

    for (Fake *f : {&host, &catalog, &episode, &listHost, &script.fake}) {
        refs.Track(*f);
    }
    win.refs = &refs;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        world.ResetRefs();
        refs.Reset();
        cc_test::cfx::gLog.clear();
        void *dlg = Build<cTSWinProcTutorialDialog>(ctx, side, 0x7ca0c8);
        if (!VtOk(ctx, dlg, side, cTSWinProcTutorialDialog::kOriginalVTable, cTSWinProcTutorialDialog::kOriginalFaceVTable,
                  "cTSWinProcTutorialDialog"))
            return;
        gDialog = dlg;
        void *face = static_cast<uint8_t *>(dlg) + 8;
        win.visible = false;
        win.height = 200;
        win.parentOf = world.parent.get();
        win.children = 1;
        gLoadFails = false;
        auto *wnd = static_cast<ifaces::cIGZWin *>(world.window.get());
        WindowMessage message{};
        auto dump = [&] { return Dump(world, dlg, cTSWinProcTutorialDialog::kSize, 8, 0xc); };
        auto sync = [&] {
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x7ca2a1)(dlg);
            else static_cast<cTSWinProcTutorialDialog *>(static_cast<cRZWinProc4 *>(dlg))->SyncList();
        };
        Note("ctor:" + dump());
        CallSlot<uint32_t>(dlg, 1); // a reference of the test's: the probes' Release never frees the object
        DriveQueryInterface(dlg, dlg, {cITSWinProcTutorialDialog::kIID, 1u});
        DriveQueryInterface(dlg, face, {cITSWinProcTutorialDialog::kIID, 1u});

        // The selection (face slot 5) and the list's sync: nothing happens without a list.
        CallSlot<void>(face, 5, 7);
        Note("selected:" + dump());
        sync();
        const uint32_t kControls[] = {0xa007, 0xa009, 0xa008, 0x77};
        DriveCommands<cTSWinProcTutorialDialog>(dlg, wnd, kControls, 4, cTSWinProcTutorialDialog::kCommandControl);
        message.param1 = static_cast<int32_t>(cTSWinProcTutorialDialog::kSelectionChanged);
        Note("changedNoList=" + B(CallSlot<bool>(dlg, 13, wnd, &message)));

        // LoadWindow: the failed load, then the script's first window.
        gLoadFails = true;
        cIGZScriptableControlSet *set = nullptr;
        Note("loadFail=" + B(CallSlot<bool>(face, 3, &set)));
        gLoadFails = false;
        Note("loadOk=" + B(CallSlot<bool>(face, 3, &set)) + " set=" + (set == script.fake.get() ? "script" : "other"));

        // The window arrives: null refused; no list control; then the list is built and made the control's procedure.
        Note("keepNull=" + B(CallSlot<bool>(dlg, 6, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        win.children = 0;
        Note("keepNoList=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("noListDump:" + dump());
        win.children = 1;
        Note("keep=" + B(CallSlot<bool>(dlg, 6, wnd, &message)));
        Note("kept:" + dump());
        sync();
        DriveCommands<cTSWinProcTutorialDialog>(dlg, wnd, kControls, 4, cTSWinProcTutorialDialog::kCommandControl);
        message = WindowMessage{};
        message.param1 = static_cast<int32_t>(cTSWinProcTutorialDialog::kSelectionChanged);
        Note("changed=" + B(CallSlot<bool>(dlg, 13, wnd, &message)));

        // Show: the modal run answered zero with an episode, with none, and non-zero; and without an out slot.
        WriteU32(dlg, 0x18, U(episode.get()));
        void *chosen = nullptr;
        uint32_t result = 99;
        for (uint32_t answer : {0u, 2u}) {
            chosen = nullptr;
            modalResult = answer;
            const bool shown = CallSlot<bool>(face, 4, &chosen, &result); // before its results are read
            Note("show" + std::to_string(answer) + "=" + B(shown) + " result=" + std::to_string(result) +
                 " chosen=" + world.Name(chosen));
        }
        modalResult = 0;
        Note("showNoOut=" + B(CallSlot<bool>(face, 4, static_cast<void **>(nullptr), &result)));
        WriteU32(dlg, 0xc, 1);
        Note("showBusy=" + B(CallSlot<bool>(face, 4, &chosen, &result)));
        Note("shown:" + dump());
        WriteU32(dlg, 0x18, 0);
        Note("showNoEpisode=" + B(CallSlot<bool>(face, 4, &chosen, &result)));
        world.haveWinMgr = false;
        Note("showNoMgr=" + B(CallSlot<bool>(face, 4, &chosen, &result)));
        world.haveWinMgr = true;

        Note("lose=" + B(CallSlot<bool>(dlg, 7, wnd, &message)));
        Note("lost:" + dump());
        Note("showNoWindow=" + B(CallSlot<bool>(face, 4, &chosen, &result)));
        CallSlot<bool>(dlg, 6, wnd, &message);
        CallSlot<void *>(dlg, 5, 1u);
        logs[side] = cc_test::cfx::gLog;
    }
    SameLogs(ctx, "cTSWinProcTutorialDialog", logs[0], logs[1]);
}
