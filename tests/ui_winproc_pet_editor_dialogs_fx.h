#pragma once
// The world of the pet editor dialogs' tests (tests/ui_winproc_pet_editor_dialogs.cpp, lane 261226zi):
// tests/ui_sim_editor_fixture.h with what a dialog's window holds (a view of the Sim, the panels, the name's field), the
// object the dialog is about, the frame of the tree that opened it, the family manager and the toolbar's messages.
//
// A dialog is made by its COM factory, the original's or ours, and everything else is entered through its own vtables, so
// that a private helper runs as its callers run it.
// fakes: cITSUICASComponent, cITSUICASComponentOverlays, cITSWinProcRequiredText, cTSTreeStackElem

#include "ui_sim_editor_fixture.h"

#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/TopCallersA.h"  // SetWindowEnabled
#include "ts/cTSObject.h"
#include "ts/cTSString.h"
#include "ui/ClothingDialogShared.h"
#include "ui/PetEditorPanels.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSWinProcSimEditorDialog.h"

#include <array>

namespace simedit {

using Panel = nTSUICAS::cITSUICASComponent;
using Overlays = nTSUICAS::cITSUICASComponentOverlays;

constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kRequiredTextClass = 0xecc9de13;

// The faces every one of the dialogs has.
constexpr uint32_t kPrimary = 0, kEditor = 0x8, kDialog = 0x320, kObjectDialog = 0x32c, kOwnFace = 0x360;

struct DialogClass {
    uint32_t factory;
    const void *create; // our factory
    uint32_t size;
    struct Face {
        uint32_t offset, table;
    } faces[5];
};

struct PanelThing : Thing {
    Thing window;
    uint32_t id;
    bool open = false, hasSelection = false, hasOverlays = false;

    PanelThing(const std::string &name, uint32_t itsId, Thing &overlays) : Thing(name), window(name + ".window"), id(itsId)
    {
        window.Answer(&ifaces::cIGZWin::GetID, [this] { return id; });
        window.Says(&ifaces::cIGZWin::SetVisible, "SetVisible", "x");
        window.Says(&ifaces::cIGZWin::Hide, "Hide", "");
        Do(0, 2, [this, &overlays](const uint32_t *a) { // QueryInterface
            Log(Text("QueryInterface", "x", a));
            if (hasOverlays) overlays.HandOut(a[1]);
            return Al(hasOverlays);
        });
        Answer(&Panel::GetWindow, [this] { return U(window.get()); });
        Answer(&Panel::IsActive, [this] { return Al(open); });
        On(&Panel::Open, [this](const uint32_t *) { return Log(obj.label + ".Open()"), Al(open = true); });
        On(&Panel::Close, [this](const uint32_t *) { return Log(obj.label + ".Close()"), open = false, Al(true); });
        On(&Panel::GetSelectedKey, [this](const uint32_t *a) {
            Log(Text("GetSelectedKey", "k", a));
            return Al(hasSelection);
        });
        Says(&Panel::Init, "Init", "p", Al(true));
        Says(&Panel::Update, "Update", "x", Al(true));
        Says(&Panel::NotifyPanels, "NotifyPanels", "x");
    }
};

// The procedure of the name's field.
struct RequiredTextThing : Thing {
    Thing procedure{"name.procedure"};
    std::string text;
    bool hasText = true;

    RequiredTextThing() : Thing("name")
    {
        using Required = cITSWinProcRequiredText;
        Answer(&Required::HasText, [this] { return Al(hasText); });
        On(&Required::GetText, [this](const uint32_t *a) {
            Log("name.GetText()");
            SetText(a[0], text);
            return 1u;
        });
        Answer(&Required::AsWinProc, [this] { return U(procedure.get()); });
        Says(&Required::SetTarget, "SetTarget", "p");
        Do(2, 0, [this](const uint32_t *) { return Log("name let go"), --net, 1u; });
    }
};

struct PetScene : Scene {
    const DialogClass *made = nullptr;
    uint8_t *object = nullptr;
    Thing dialogWindow{"dialogWindow"}, view{"view"}, table{"objectTable"}, target{"target"}, frame{"frame"}, found{"found"},
        overlays{"overlays"}, families{"families"}, family{"family"}, toolbar{"toolbar"}, nameHost{"nameHost"};
    RequiredTextThing name;
    std::array<PanelThing, 6> panels{{{"breed", 0xfeedca02, overlays},
                                      {"head", 0xfeedca03, overlays},
                                      {"overlay", 0xfeedca04, overlays},
                                      {"feature", 0xfeedca05, overlays},
                                      {"panel6", 0xfeedca06, overlays},
                                      {"panel7", 0xfeedca07, overlays}}};
    uint32_t absentPanels = 0; // a bit for each one the script has not
    bool hasNameWindow = true, hasNameClass = true, takesProcedure = true, hasFamily = true;
    std::map<uint32_t, uint32_t> arguments{{0, 0x11}}; // the target's
    std::vector<uint32_t> locals;                       // the frame's
    clothing::DialogOperand operand{};

    PetScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&dialogWindow, &view, &table, &target, &frame, &found, &overlays, &families, &family, &toolbar, &nameHost,
                         static_cast<Thing *>(&name), &name.procedure})
            Know(*t);
        for (PanelThing &panel : panels) Know(panel), Know(panel.window);
        SetWindow();
        SetTree();
        SetFamily();
        cells.Set(kCellToolbar, toolbar.get());
        toolbar.Do(82, 5, [this](const uint32_t *a) { return Log(toolbar.Text("ShowDialog", "ssxxx", a)), 1u; });
        // The class factory makes the field's procedure beside the outfits.
        com.obj.handlers[3] = [this, makesOutfit = com.obj.handlers[3]](void *self, const uint32_t *a) {
            if (a[0] != kRequiredTextClass) return makesOutfit(self, a);
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (hasNameClass) name.HandOut(a[2]);
            return Al(hasNameClass);
        };
    }

    void SetWindow()
    {
        using Window = ifaces::cIGZWin;
        dialogWindow.Says(&Window::SetFlag, "SetFlag", "xx");
        dialogWindow.On(&Window::GetChildInterfaceRecursive, [this](const uint32_t *a) {
            Log("child asked for " + Hex(a[0]) + "," + Hex(a[1]));
            if (a[1] == cITSWinSimView::kIID) return view.HandOut(a[2]), Al(true);
            if (a[1] == cIGZWinProcHost::kIID && a[0] == 0x8c6b1eb9 && hasNameWindow) return nameHost.HandOut(a[2]), Al(true);
            if (a[1] != Panel::kIid) return Al(false); // the camera's buttons, which are not there
            for (size_t i = 0; i < panels.size(); ++i) {
                if (panels[i].id == a[0] && (absentPanels >> i & 1) == 0) return panels[i].HandOut(a[2]), Al(true);
            }
            return Al(false);
        });
        nameHost.On(&cIGZWinProcHost::SetWinProc, [this](const uint32_t *a) {
            return Log(nameHost.Text("SetWinProc", "p", a)), Al(takesProcedure);
        });
        view.Says(&cITSWinSimView::LoadProperties, "LoadProperties", "");
        view.Says(&cITSWinSimView::SetOutfit, "SetOutfit", "pxxb");
        view.Says(&cITSWinSimView::ApplySpeciesSettings, "ApplySpeciesSettings", "");
    }
    void SetTree()
    {
        globals.Answer(&cITSGlobals::GetObjectTable, [this] { return U(table.get()); });
        table.On(&ifaces::GscObjectTable::FindObject, [this](const uint32_t *a) {
            Log("FindObject(" + Hex(a[0]) + ")");
            return U(found.get());
        });
        frame.Answer(&cITSObjectHandle::GetObjectId, [] { return Ax(0x77); });
        frame.Answer(&ifaces::cTSTreeStackElem::GetLocalCount, [this] { return 0x7e57ab00u | uint32_t(locals.size()); });
        frame.On(&ifaces::cTSTreeStackElem::GetLocal, [this](const uint32_t *a) {
            Log("frame.GetLocal(" + Hex(a[0]) + ")");
            return Ax(a[0] < locals.size() ? locals[a[0]] : 0xbad);
        });
        target.On(&cTSObject::GetArgument, [this](const uint32_t *a) { return Ax(arguments[a[0]]); });
        target.On(&cTSObject::SetArgument, [this](const uint32_t *a) {
            Log(target.Text("SetArgument", "xx", a));
            arguments[a[0]] = a[1];
            return 1u;
        });
    }
    void SetFamily()
    {
        globals.Answer(&cITSGlobals::GetFamilyManager, [this] { return U(families.get()); });
        families.On(&ifaces::cITSFamilyManager::GetFamily, [this](const uint32_t *a) {
            Log("families.GetFamily(" + Hex(a[0]) + ")");
            return hasFamily ? U(family.get()) : 0u;
        });
        overlays.Says(&Overlays::SetHousehold, "SetHousehold", "p");
    }

    SimEditorData &Sim() { return *reinterpret_cast<SimEditorData *>(object + 0x38); }
    template <class T> T &At(uint32_t offset) { return *reinterpret_cast<T *>(object + offset); }

    template <class R, class... Args> R Virtual(uint32_t face, unsigned slot, Args... args)
    {
        const auto fn = reinterpret_cast<R(__thiscall *)(void *, Args...)>(shape::VTableAt(object, face)[slot]);
        return Counted([&] { return fn(object + face, args...); });
    }

    // A dialog of the class, from its factory.
    void Make(const DialogClass &which)
    {
        made = &which;
        using Fn = void *(__cdecl *)();
        const Fn create = side == 0 ? ctx.Original<Fn>(which.factory) : reinterpret_cast<Fn>(const_cast<void *>(which.create));
        auto *const face = static_cast<uint8_t *>(Counted([&] { return create(); }));
        object = face - kOwnFace;
        Sim().mAllCategories = false; // 0x5eb16c leaves it as the block had it (tests/ui_sim_editor_lite.cpp)
        for (const DialogClass::Face &each : which.faces) {
            Log("table " + Hex(each.offset) + " " +
                N(vtpair::IsTableOf(vtpair::WordAt(object, each.offset), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                    each.table)));
        }
        Virtual<void>(kObjectDialog, 5, target.get()); // SetTarget
    }
    void Bind(uint32_t firstLocal = 0)
    {
        operand.mFirstLocal = static_cast<uint8_t>(firstLocal);
        Virtual<void>(kObjectDialog, 6, frame.get(), static_cast<const void *>(&operand));
    }
    bool Attach(bool hasWindow = true)
    {
        WindowMessage message{};
        return Virtual<bool>(kDialog, 6, hasWindow ? dialogWindow.get() : nullptr, &message);
    }
    bool Detach()
    {
        WindowMessage message{};
        return Virtual<bool>(kDialog, 7, dialogWindow.get(), &message);
    }
    bool Command(uint32_t id) { return Virtual<bool>(kDialog, 26, id); }

    uint32_t Species() { return Virtual<uint32_t>(kEditor, 28); }
    PanelThing *OpenPanel()
    {
        for (PanelThing &panel : panels)
            if (panel.open) return &panel;
        return nullptr;
    }

    void Dump(const char *when)
    {
        const auto word = [this](uint32_t at) { return shape::Word(object, at); };
        const auto tag = [&](uint32_t at) { return Tag(reinterpret_cast<void *>(uintptr_t(word(at)))); };
        std::string list, open;
        {
            difftest::NotCounted notCounted;
            for (const auto &panel : At<CASComponentList>(0x340).mComponents) list += Tag(panel.Get()) + " ";
            for (const PanelThing &panel : panels)
                if (panel.open) open += panel.obj.label + " ";
        }
        Log(std::string(when) + ": counts=" + Hex(word(4)) + "," + Hex(word(0x324)) + " species=" + Hex(word(0x14)) +
            " changes=" + Hex(word(0x18)) + " features=" + Hex(word(0x1c)) + " window=" + tag(0x328) + " state=" +
            Hex(word(0x334)) + " target=" + tag(0x338) + " object=" + tag(0x33c) + " view=" + tag(0x350) + " neighbor=" +
            N(int32_t(word(0x358))) + " panels=" + list + "open=" + open);
        DumpSim(Sim(), when);
    }
    void Finish()
    {
        if (!object) return;
        Dump("end");
        Virtual<void *>(kPrimary, 3, 1u); // the deleting destructor
    }
};

// ---- stand-ins, both sides: what is asked of a window's child, the end of the dialog and the texts --------------------

inline uint8_t __cdecl StandChildButton(void *window, uint32_t id, uint32_t on)
{
    Log("button " + Tag(window) + "," + Hex(id) + " = " + Hex(on & 0xff));
    return 1;
}
inline uint8_t __cdecl StandChildEnabled(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    Log("enabled " + Tag(window) + "," + Hex(id) + " = " + Hex(enabled & 0xff));
    return 1;
}
inline void StandEndModal(const void *window, uint32_t result) { Log("EndModal(" + Tag(window) + "," + Hex(result) + ")"); }
inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                            uint32_t type)
{
    self->ConstructEmpty();
    // Longer than a string holds in itself, so that one that is not given back is noticed.
    self->mString.FromChar(("the text " + Hex(table & 0xffff) + "/" + Hex(entry & 0xffff) + "/" + Hex(group) + "/" + Hex(type)).c_str());
    return self;
}

struct PetStands : Stands {
    shape::StandIn childButton{0x9351fd, &FindChildAndSetEnabled, &StandChildButton};
    shape::StandIn childEnabled{0x93526f, &SetWindowEnabled, &StandChildEnabled};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandEndModal};
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                 &cTSString::Construct),
                             &StandTableText};
};

// Runs `body` on both sides, through the dialog's vtables.
inline void EachSide(difftest::Context &ctx, const std::string &what, const std::function<void(PetScene &)> &body)
{
    Both<PetScene>(ctx, what, body, true);
}

} // namespace simedit
