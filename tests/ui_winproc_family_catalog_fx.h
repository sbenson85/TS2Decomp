#pragma once
// The world of the family catalog, its thumbnails and its description popup (tests/ui_winproc_family_catalog.cpp,
// tests/ui_winproc_family_description.cpp): the neighbourhood chooser's (tests/ui_winproc_neighborhood_fx.h) with families
// in it. A scenario runs on all three routes of tests/ui_vacation_dialogs_fx.h.
#include "ui_winproc_family_tree_fx.h"
#include "ui_winproc_neighborhood_fx.h"

#include "gz/cGZMessageServer2.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZVariant.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSWinProcFamilyCatalog.h"
#include "ui/cTSWinProcFamilyDescription.h"
#include "ui/cTSWinProcFamilyThumbnail.h"
#include "ui/cTSWinSceneGraph.h"

namespace vacdlg {
inline const ClassFacts kFamilyCatalog{0x1a8,
                                       0x5d6d22,
                                       0x5d6f24,
                                       {{0, 0xddae7c, 46},
                                        {8, 0xddaf38, 4},
                                        {0xc, 0xddaf4c, 4},
                                        {0x160, 0xddaf60, 6},
                                        {0x164, 0xddaf7c, 8},
                                        {0x168, 0xddafa0, 4}}};
inline const ClassFacts kFamilyDescription{
    0xb0, 0x5d6e1c, 0x5d6fb0, {{0, 0xddb07c, 31}, {8, 0xddb0fc, 21}, {0x90, 0xddb154, 5}}};
inline const ClassFacts kFamilyThumbnail{0x30, 0x5d6e70, 0x5d7016, {{0, 0xddafd8, 25}, {8, 0xddb040, 8}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcFamilyCatalog>() { return kFamilyCatalog; }
template <> inline const ClassFacts &FactsOf<cTSWinProcFamilyDescription>() { return kFamilyDescription; }
template <> inline const ClassFacts &FactsOf<cTSWinProcFamilyThumbnail>() { return kFamilyThumbnail; }
} // namespace vacdlg

namespace catfx {

using namespace hoodfx;
using Catalog = cTSWinProcFamilyCatalog;
using Description = cTSWinProcFamilyDescription;
using FamilyCell = cTSWinProcFamilyThumbnail;

inline int32_t I(size_t value) { return static_cast<int32_t>(value); }

struct CatWorld;
inline CatWorld *gCat = nullptr;

struct CatFamily : Obj {
    uint32_t id, kind, related = 4;
    int32_t funds;
    std::vector<uint32_t> members;
    cRZString surname, story;

    CatFamily(int32_t itsId, uint32_t itsKind)
        : Obj("family" + N(itsId)), id(static_cast<uint32_t>(itsId)), kind(itsKind), funds(itsId * 1000),
          surname("the " + N(itsId) + "s"), story("story of " + N(itsId))
    {
        On<24, 1>([this](const uint32_t *a) { return a[0] == 3 ? static_cast<uint32_t>(members.size()) : 77u; });
        On<26, 1>([this](const uint32_t *a) { return U(&members.at(a[0])); });
        On<37, 0>([this](const uint32_t *) { return U(&surname); });
        On<39, 0>([this](const uint32_t *) { return U(&story); });
        On<40, 1>([this](const uint32_t *a) {
            Log(name + ".SetDescription(" + Quoted(a[0]) + ")");
            difftest::NotCounted quiet;
            story.mString = Text(a[0]);
            return 0u;
        });
        Get<41>(id);
        Get<53>(funds);
        Get<57>(kind);
        Get<61>(related);
    }
};

struct CatWorld : HoodWorld {
    std::vector<int16_t> homeless;
    int32_t removeAnswer = 0; // RemoveFamily's
    bool fitted = true;       // the thumbnail service has a picture
    Obj *focus = nullptr;
    // The popup of the description, stood in for the catalog's tests.
    bool popupLoads = true, popupShown = false;

    explicit CatWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        gCat = this;
        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] != cGZMessageServer2::kServiceId || a[1] != cIGZMessageServer2::kIid) return others(a);
            ++messages.refs;
            Put(a[2], &messages);
            return 1u;
        });
        families.On<14, 1>([this](const uint32_t *a) {
            Log("families.RemoveFamily(" + NameOf(a[0]) + ")");
            difftest::NotCounted quiet;
            const auto id = static_cast<int32_t>(reinterpret_cast<CatFamily *>(a[0])->id);
            familyById.erase(id);
            std::erase(homeless, static_cast<int16_t>(id));
            return static_cast<uint32_t>(removeAnswer);
        });
        families.On<18, 2>([](const uint32_t *a) {
            auto &family = *reinterpret_cast<CatFamily *>(a[1]);
            Log("families.RemoveNeighbor(" + NameOf(a[0]) + "," + family.name + ")");
            difftest::NotCounted quiet;
            std::erase(family.members, reinterpret_cast<Neighbor *>(a[0])->personDataId);
            return 0u;
        });
        families.On<20, 1>([this](const uint32_t *a) {
            auto &ids = *reinterpret_cast<ObjectIds *>(a[0]);
            Log("families.GetHomelessFamilyIds");
            for (int16_t id : homeless) ids.push_back(id);
            return 0u;
        });
        neighbors.On<17, 1>([this](const uint32_t *a) {
            for (const auto &[id, neighbor] : neighborById)
                if (static_cast<Neighbor *>(neighbor)->personDataId == a[0]) return U(neighbor);
            return 0u;
        });
        neighbors.On<22, 2>([](const uint32_t *a) {
            return Log("neighbors.Retire(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
        });
        toolbar.On<75, 2>([](const uint32_t *a) {
            int32_t value = -77;
            const bool isNumber = reinterpret_cast<cIGZVariant *>(a[1])->GetValSint32(&value);
            Log("toolbar.SelectTool(" + X(a[0]) + "," + N(isNumber) + " " + N(value) + ")");
            return 0u;
        });
        thumbnails.On<6, 5>([this](const uint32_t *a) {
            Log("family picture(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + "," +
                N(static_cast<int32_t>(a[2])) + ")");
            if (!fitted) return Put(a[4], nullptr), false;
            return Make<Buffer>("picture of " + N(static_cast<int32_t>(a[0])), a[1], a[2]).Query(a[3], a[4]);
        });
        winMgr.GetObj<37>(focus);
        AddHood(1, 1, "N001");
        current = hoods[0];
        dialogAnswer = cGZWinMsgBox::kButtonYes;
        Text_(nhood_ui::kStringGroup, 0x83, 0x11, "Remove %s?");
        Text_(nhood_ui::kStringGroup, 0xc9, 0xf, "Expel %s?");
        gLog.clear();
    }
    ~CatWorld() { gCat = nullptr; }

    // A family without a home, with as many members.
    CatFamily &AddFamily(int16_t id, uint32_t kind, int memberCount = 0)
    {
        difftest::NotCounted quiet;
        CatFamily &family = Make<CatFamily>(id, kind);
        familyById[id] = &family;
        homeless.push_back(id);
        for (int i = 0; i < memberCount; ++i) {
            const auto sim = static_cast<int16_t>(neighborById.size() + 1);
            family.members.push_back(AddNeighbor(sim, 0x700u + static_cast<uint32_t>(sim), "First", "Last").personDataId);
        }
        return family;
    }
    // What each window needs beside HoodWorld::Add.
    void AddWindow(Win &window)
    {
        Add(window);
        difftest::NotCounted quiet;
        window.On<84, 1>([&window](const uint32_t *a) {
            window.flags = (window.flags & ~1u) | (a[0] & 0xff ? 1u : 0u);
            return Log(window.name + ".SetVisible(" + N(a[0] & 0xff) + ")"), 0u;
        });
        window.On<85, 0>([&window](const uint32_t *) { return window.flags &= ~1u, Log(window.name + ".Hide"), 0u; });
        window.On<100, 0>([this, &window](const uint32_t *) { return Find(userData, static_cast<const Win *>(&window)); });
    }
    std::map<const Win *, uint32_t> userData; // the windows to tell
};

// ---- stand-ins for the callees with tests of their own ---------------------------------------------------------------

inline bool __cdecl StandSendValues(ifaces::cIGZWin *window, uint32_t id, int32_t a, int32_t b, uint32_t c)
{
    Log("send to " + NameOf(U(window)) + ": " + N(static_cast<int32_t>(id)) + "," + X(static_cast<uint32_t>(a)) + "," +
        X(static_cast<uint32_t>(b)) + "," + X(c));
    return true;
}
inline cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = "$" + N(amount);
    return &text;
}
struct CatStands : HoodStands {
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
    shape::StandIn send{0xb6e1f0, &SendWindowMessageValues, &StandSendValues};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

inline WindowMessage Clicked(uint32_t command, uint32_t param2 = 0, uint32_t param3 = 0)
{
    return Message(WindowMessage::kCommand, command, param2, param3);
}

// The deleting destructor at its RVA, on an object the side's constructor made there: the hook row's functions on ours.
template <class T>
void CheckDeletingBody(difftest::Context &ctx, uint32_t rva, const std::function<void(T &, World &)> &fill)
{
    for (uint32_t flags : {0u, 1u, 2u, 0xabcdef01u}) {
        std::vector<std::string> original;
        for (Route route : {Route::kOriginal, Route::kOurs}) {
            HoodWorld world(ctx);
            gLog.clear();
            void *const memory = ::operator new(FactsOf<T>().size);
            std::memset(memory, 0, FactsOf<T>().size);
            famtree::Body<void *(__thiscall *)(void *)>(ctx, route, FactsOf<T>().constructor)(memory);
            fill(*static_cast<T *>(memory), world);
            difftest::FreeRecorder frees;
            void *const result = famtree::Member<void *>(ctx, route, rva, memory, flags);
            frees.Stop();
            const bool freed = frees.Freed(memory);
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            world.LogReferences();
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, "deleting at " + X(rva), original, gLog);
        }
    }
}

} // namespace catfx
