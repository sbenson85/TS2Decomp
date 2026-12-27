#pragma once
// What the tests of the neighbourhood view, its panel and the panel's three pages (lane 261225zy) add to
// tests/ui_nhood_lot_fx.h; tests/ui_sim_dialog_fx.h says how a case runs: the state controller, the neighbourhoods and the
// dialogs behind the game's globals, the toolbar's tools, and what a window's children are told.
//
// Narrowings:
//   - a child enabled or shown again as it already is is left out: 0x93526f and 0x9352d8 do nothing then (0x935296,
//     0x9352ff). The original repeats two such calls (0x5dc2a4, 0x74af46).
//   - getters are not logged, so neither their number nor their order is compared: they change nothing, and the original
//     asks some of them twice for one answer (0x5dc7be, 0x5dc7ca).

#include "ui_nhood_lot_fx.h"

#include "hook/hooks.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPanelParts.h"
#include "ui/SetRadioButton.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcLotInfoDialog.h"

#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nhoodpanel {

using namespace nhoodlot;

// The slot of a virtual member, from the compiler's thunk for it.
template <class Member> int Slot(Member member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return static_cast<int>(offset / 4);
}

constexpr uint32_t kCellUIServices = 0x10cc2a0; // GetUIServiceManager's cache

// A cRZVariant the toolbar gets as a tool's argument.
inline std::string VariantText(uint32_t address)
{
    if (address == 0) return "null";
    auto *const variant = reinterpret_cast<cRZVariant *>(address);
    return "variant " + N(variant->mType) + "/" + Hex(variant->mUint32);
}

struct PanelScene : LotScene {
    // fakes: cITSGameStateController, cITSNeighborhoodManager, cITSUIServiceManager, cITSUIDialogManager
    Thing controller{"controller"}, manager{"manager"}, uiServices{"uiServices"}, dialogs{"dialogs"};
    cRZString prefix, neighborhoodName;
    uint32_t kind = nhood_ui::kMainNeighborhood;
    bool isVacation = false, isLocked = false, hasManager = true, hasDialogs = true;
    std::map<std::pair<uint32_t, int32_t>, int32_t> neighborhoodCounts; // by kind and category
    std::map<std::string, bool> childStates; // which are enabled and shown, as far as told

    PanelScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        for (Thing *thing : {&controller, &manager, &uiServices, &dialogs}) Know(*thing);
        prefix.FromChar("N001");
        neighborhoodName.FromChar("Name");
        cells.Set(kCellStateController, controller.get());
        cells.Set(kCellUIServices, uiServices.get());
        services[{0x0bd09b0b, cITSUIServiceManager::kIid}] = &uiServices;
        services[{0x7a3e667d, 0x7a3e566d}] = &globals; // 0x20dc91 asks for them anew

        globals.Answer(Slot(&cITSGlobals::GetGameStateController), [this] { return U(controller.get()); });
        globals.Answer(Slot(&cITSGlobals::GetNeighborhoodManager), [this] { return hasManager ? U(manager.get()) : 0u; });
        controller.Answer(Slot(&cITSGameStateController::GetNeighborhoodInfo), [this] { return hasInfo ? U(info.get()) : 0u; });
        controller.Answer(Slot(&cITSGameStateController::IsLotFlagsLocked), [this] { return Al(isLocked); });
        DescribeNeighborhood(info, neighborhoodName, prefix, kind);
        info.Answer(Slot(&cITSNeighborhoodInfo::IsKind567), [this] { return Al(isVacation); });
        manager.Do(Slot(&cITSNeighborhoodManager::CountNamed), 3, [this](const uint32_t *a) {
            const char *const asked = reinterpret_cast<const char *>(a[0]);
            if (std::strcmp(asked, prefix.ToChar()) != 0) Log(std::string("counts those of ") + asked);
            const auto it = neighborhoodCounts.find({a[1], static_cast<int32_t>(a[2])});
            return static_cast<uint32_t>(it == neighborhoodCounts.end() ? 0 : it->second);
        });
        uiServices.Answer(Slot(&cITSUIServiceManager::GetService2), [this] { return hasDialogs ? U(dialogs.get()) : 0u; });
        toolbar.Do(Slot(&cITSMainToolbar::SelectTool), 2, [](const uint32_t *a) {
            Log("SelectTool(" + Hex(a[0]) + "," + VariantText(a[1]) + ")");
            return Al(true);
        });
    }
    static void DescribeNeighborhood(Thing &neighborhood, cRZString &name, cRZString &filePrefix, uint32_t &itsKind)
    {
        neighborhood.Answer(Slot(&cITSNeighborhoodInfo::GetName), [&name] { return U(static_cast<cIGZString *>(&name)); });
        neighborhood.Answer(Slot(&cITSNeighborhoodInfo::GetFilePrefix),
                            [&filePrefix] { return U(static_cast<cIGZString *>(&filePrefix)); });
        neighborhood.Answer(Slot(&cITSNeighborhoodInfo::GetKind), [&itsKind] { return itsKind; });
    }
    void TellChild(void *of, uint32_t id, const char *what, uint32_t value)
    {
        Log(Tag(of) + " " + Hex(id) + " " + what + ": " + N((value & 0xff) != 0));
    }
    // Enabled or shown: only a change is something.
    void ChangeChild(void *of, uint32_t id, const char *what, uint32_t value)
    {
        const bool now = (value & 0xff) != 0;
        const auto [state, isFirst] = childStates.try_emplace(Tag(of) + " " + Hex(id) + " " + what, now);
        if (!isFirst && state->second == now) return;
        state->second = now;
        TellChild(of, id, what, value);
    }
    // Changes the object between two calls, counting the heap blocks that go with what it lets go of.
    template <class Change> void Counted(Change change)
    {
        difftest::AllocationCounter counter;
        change();
        blocks += long(counter.Blocks());
    }
    // What a factory gives, with the heap blocks of it but its own, which Finish counts.
    template <class Create> auto *Created(Create create)
    {
        difftest::AllocationCounter counter;
        auto *const made = create();
        blocks += long(counter.Blocks()) - 1;
        return made;
    }
    // An object that was made without Build, by a factory.
    void Adopt(void *made, const char *name, std::initializer_list<int> faces)
    {
        object = made;
        names[object] = name;
        for (const int face : faces) names[Face(face)] = std::string(name) + "+" + N(face);
    }
    vtpair::Side Side() const { return side == 0 ? vtpair::Side::Original : vtpair::Side::Ours; }
    void DumpTables(std::initializer_list<std::pair<int, uint32_t>> tables)
    {
        for (const auto &[face, table] : tables)
            Log("table " + N(face) + " " + N(vtpair::IsTableOf(vtpair::WordAt(object, face), Side(), table)));
    }
    // AddRef and Release through a face.
    void CountThrough(int face)
    {
        for (const int slot : {1, 1, 2, 1, 2})
            Log("face " + N(face) + " counts " + N(int32_t(cc_test::CallSlot<uint32_t>(Face(face), slot))));
    }
};
inline PanelScene &ThePanelScene() { return static_cast<PanelScene &>(*gScene); }

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

inline uint8_t __cdecl StandSetButtonOn(void *window, uint32_t id, uint32_t on)
{
    difftest::NotCounted notCounted;
    ThePanelScene().TellChild(window, id, "on", on);
    return 1;
}
inline uint8_t __cdecl StandEnableChild(ifaces::cIGZWin *window, uint32_t id, uint32_t enabled)
{
    difftest::NotCounted notCounted;
    ThePanelScene().ChangeChild(window, id, "enabled", enabled);
    return 1;
}
inline bool __cdecl StandShowChild(ifaces::cIGZWin *window, uint32_t id, uint32_t shown, uint32_t notify)
{
    difftest::NotCounted notCounted;
    ThePanelScene().ChangeChild(window, id, (notify & 0xff) != 0 ? "shown, redrawn" : "shown", shown);
    return true;
}
inline void __stdcall StandSetRadioButton(ifaces::cIGZWin *window, uint32_t id, bool on)
{
    difftest::NotCounted notCounted;
    ThePanelScene().TellChild(window, id, "radio on", on);
}

struct PanelStands : Stands {
    shape::StandIn buttonOn{0x9351fd, &FindChildAndSetEnabled, &StandSetButtonOn};
    shape::StandIn childEnabled{0x93526f, &SetWindowEnabled, &StandEnableChild};
    shape::StandIn childShown{0x9352d8, &SetChildFlagNotify, &StandShowChild};
    shape::StandIn radioButton{0x5dc81a, &SetRadioButton, &StandSetRadioButton};
};

// ---- Objects the constructors make ------------------------------------------------------------------------------------

// What another class's constructor, stood in on both sides, makes in the memory it is given: `Face` at +kFace, that logs what
// it is told. It answers QueryInterface for cIGZWinProc, and with the id `mSecondId` too, with itself.
template <class Face> struct Made : Face {
    std::string *mName; // not of the object's own memory
    void *mBlock;
    uint32_t mCount = 0;

    Made(const char *name, void *block) : mBlock(block)
    {
        difftest::NotCounted notCounted;
        mName = new std::string(name);
        gScene->names[this] = name;
    }
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid != cIGZWinProc::kIid) return false;
        *ppv = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override
    {
        if (--mCount != 0) return mCount;
        Say("let go for good");
        {
            difftest::NotCounted notCounted;
            gScene->names.erase(this);
            delete mName;
        }
        std::free(mBlock);
        return 0;
    }
    void Say(const std::string &what) { Log(*mName + " " + what); }
};
template <class MadeFace, uint32_t kFace, uint32_t kSize> void *MakeAt(void *memory, const char *name)
{
    static_assert(kFace + sizeof(MadeFace) <= kSize);
    ::new (static_cast<char *>(memory) + kFace) MadeFace(name, memory);
    return memory;
}

// fakes: cIGZWinGen, a window that takes a procedure and does nothing with it
struct HostThing : Thing {
    explicit HostThing(const std::string &name) : Thing(name) { Say(Slot(&cIGZWinGen::SetWinProc), "SetWinProc", "p"); }
};

// ---- Cases every class has ----------------------------------------------------------------------------------------------

// QueryInterface with every id, through every face; and without a place for the answer.
template <class S>
void QueryInterfaceCases(difftest::Context &ctx, const Entry &entry, std::initializer_list<int> faces,
                         std::initializer_list<uint32_t> ids, bool asksWithoutPlace = true)
{
    for (const uint32_t iid : ids) {
        for (const int face : faces) {
            Both<S>(ctx, "iid " + Hex(iid) + " face " + N(face), [&](S &s) {
                s.Make();
                void *out = &s;
                const bool found = face == 0 ? s.template Call<bool>(entry, iid, &out)
                                             : cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
                if (asksWithoutPlace)
                    Log("no place " + N(s.template Call<bool>(entry, iid, static_cast<void **>(nullptr))));
            });
        }
    }
}

// The class factory: the face it gives, and the object it is of.
template <class S, class Make>
void CreateCases(difftest::Context &ctx, uint32_t rva, Make *ours, int face, const char *name,
                 std::initializer_list<int> faces)
{
    Both<S>(ctx, "created", [&](S &s) {
        const auto create = s.side == 0 ? ctx.Original<Make *>(rva) : ours;
        auto *const made = reinterpret_cast<uint8_t *>(s.Created(create));
        s.Adopt(made - face, name, faces);
        s.TakeObject();
        s.DumpClassTables();
    });
}

} // namespace nhoodpanel
