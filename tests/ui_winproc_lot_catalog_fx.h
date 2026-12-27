#pragma once
// The world of the lot catalog, its cells and its description popup (tests/ui_winproc_lot_catalog*.cpp): the family
// catalog's (tests/ui_winproc_family_catalog_fx.h) with a lot catalogue in it. A scenario runs on all three routes of
// tests/ui_vacation_dialogs_fx.h.
#include "ui_winproc_family_catalog_fx.h"

#include "ts/cTSUserToolPlaceLotFromInventory.h"
#include "ui/cTSWinProcLotCatalog.h"

namespace vacdlg {
inline const ClassFacts kLotCatalog{0x18c,
                                    0x5d90ca,
                                    0x5d926b,
                                    {{0, 0xddb290, 46},
                                     {8, 0xddb34c, 4},
                                     {0xc, 0xddb360, 4},
                                     {0x160, 0xddb374, 9},
                                     {0x164, 0xddb39c, 4}}};
inline const ClassFacts kLotDescription{
    0xa0, 0x5d915d, 0x5d92e2, {{0, 0xddb488, 31}, {8, 0xddb508, 21}, {0x90, 0xddb560, 5}}};
inline const ClassFacts kLotThumbnail{0x30, 0x5d91b1, 0x5d9348, {{0, 0xddb3dc, 25}, {8, 0xddb444, 10}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcLotCatalog>() { return kLotCatalog; }
template <> inline const ClassFacts &FactsOf<cTSWinProcLotDescription>() { return kLotDescription; }
template <> inline const ClassFacts &FactsOf<cTSWinProcLotThumbnail>() { return kLotThumbnail; }
} // namespace vacdlg

namespace lotfx {

using namespace hoodfx;
using catfx::CatFamily;
using catfx::CheckDeletingBody;
using catfx::CatStands;

// ScaleBuffer (0x7444d5) that fails, over the stand-in of the world.
inline bool __cdecl StandCannotScale(cIGZBuffer *, int32_t, int32_t, uint32_t, void **, uint32_t)
{
    Log("cannot scale");
    return false;
}
struct CannotScale {
    shape::StandIn scale{0x7444d5, &ui_image::ScaleBuffer, &StandCannotScale};
};
using catfx::CatWorld;
using catfx::Clicked;
using catfx::I;
using Catalog = cTSWinProcLotCatalog;
using Description = cTSWinProcLotDescription;
using LotCell = cTSWinProcLotThumbnail;

// fakes: cITSBaseLotInfo
struct BaseLot : Obj {
    uint32_t type;
    int32_t width = 3, depth = 4;
    cRZString about;
    BaseLot(const std::string &label, uint32_t itsType) : Obj(label), type(itsType), about("about " + label)
    {
        On<6, 2>([this](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = width;
            *reinterpret_cast<int32_t *>(a[1]) = depth;
            return 0u;
        });
        Get<8>(type);
        On<21, 0>([this](const uint32_t *) { return U(&about); });
    }
};

// fakes: cITSLotCatalogEntry
struct Lot : Obj {
    int32_t index, value;
    uint32_t rank = 1; // the high half of the answer's register is not the answer's
    BaseLot base;
    Buffer itsPicture, itsThumbnail;
    Obj *baseObj = &base, *family = nullptr, *picture = &itsPicture, *thumbnail = &itsThumbnail;
    cRZString title;

    Lot(int32_t itsIndex, uint32_t type)
        : Obj("lot" + N(itsIndex)), index(itsIndex), value(itsIndex * 7 + 100), base(name + ".base", type),
          itsPicture(name + ".picture", 40, 30), itsThumbnail(name + ".thumbnail", 20, 10), title("Lot " + N(itsIndex))
    {
        Get<10>(index);
        GetObj<11>(baseObj);
        GetObj<12>(family);
        GetObj<13>(picture);
        On<14, 0>([this](const uint32_t *) { return U(&title); });
        Get<15>(value);
        GetObj<16>(thumbnail);
        On<17, 0>([this](const uint32_t *) { return 0x5a5a0000u | rank; });
    }
};

struct LotWorld : CatWorld {
    Obj lotCatalog{"lotCatalog"}, toolHandler{"toolHandler"}, tool{"tool"};
    Obj *lotCatalogObj = &lotCatalog, *toolObj = &tool;
    uint32_t toolClass = 0;
    std::vector<Lot *> lots[2]; // the player's own, and the permanent ones
    // The neighbourhood's own lots (cITSLotInfo).
    std::vector<Obj *> standing;
    size_t nextStanding = 0;

    explicit LotWorld(difftest::Context &ctx) : CatWorld(ctx)
    {
        globals.GetObj<14>(lotCatalogObj);
        lotCatalog.On<5, 0>([](const uint32_t *) { return Log("lots.Scan"), 0u; });
        lotCatalog.On<8, 1>([this](const uint32_t *a) { return static_cast<uint32_t>(lots[a[0] & 0xff ? 1 : 0].size()); });
        lotCatalog.On<9, 2>([this](const uint32_t *a) {
            const auto &list = lots[a[0] & 0xff ? 1 : 0];
            return a[1] < list.size() ? U(list[a[1]]) : 0u;
        });
        lotCatalog.On<10, 1>([this](const uint32_t *a) {
            Log("lots.Remove(" + NameOf(a[0]) + ")");
            difftest::NotCounted quiet;
            for (auto &list : lots) std::erase(list, reinterpret_cast<Lot *>(a[0]));
            return 0u;
        });
        toolbar.On<36, 0>([this](const uint32_t *) { return U(&toolHandler); });
        toolHandler.GetObj<5>(toolObj);
        tool.Get<15>(toolClass);
        toolbar.On<75, 2>([](const uint32_t *a) {
            difftest::NotCounted quiet;
            cRZString text;
            reinterpret_cast<cIGZVariant *>(a[1])->GetValString(text, 0, ' ');
            Log("toolbar.SelectTool(" + X(a[0]) + ",'" + text.ToChar() + "')");
            return 0u;
        });
        neighborhood.On<54, 0>([this](const uint32_t *) { return Standing(nextStanding = 0); });
        neighborhood.On<55, 0>([this](const uint32_t *) { return Standing(++nextStanding); });
        messages.On<3, 1>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            Log("send " + X(message->GetType()) + (message->HasData1() ? " data " + X(message->GetData1()) : ""));
            return 1u;
        });
        Text_(nhood_ui::kStringGroup, 0x83, 0xf, "Remove the lot?");
        Text_(nhood_ui::kStringGroup, 0x83, 0x18, "Remove the lot of %s?");
        Text_(nhood_ui::kStringGroup, 0x81, 0x18, "%d by %d");
        for (Obj *object : {&lotCatalog, &toolHandler, &tool}) watched.push_back(object);
        gLog.clear();
    }
    uint32_t Standing(size_t index) const { return index < standing.size() ? U(standing[index]) : 0u; }
    Lot &AddLot(int list, uint32_t type, Obj *family = nullptr)
    {
        difftest::NotCounted quiet;
        Lot &lot = Make<Lot>(static_cast<int32_t>(lots[0].size() + lots[1].size()), type);
        lot.family = family;
        lots[list].push_back(&lot);
        for (Obj *object : std::initializer_list<Obj *>{&lot.base, &lot.itsPicture, &lot.itsThumbnail})
            watched.push_back(object);
        return lot;
    }
    void AddStanding(uint32_t type)
    {
        difftest::NotCounted quiet;
        Obj &lot = Make<Obj>("standing" + N(I(standing.size())));
        BaseLot &base = Make<BaseLot>(lot.name + ".base", type);
        base.faces[cTSBaseLotInfo::kInterfaceId] = &base;
        lot.On<4, 0>([&base](const uint32_t *) { return U(&base); });
        standing.push_back(&lot);
    }
};

} // namespace lotfx
