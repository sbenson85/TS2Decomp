#pragma once
// What the object tool's undo records ask for besides the tool's own world (tests/user_tool_object_fx.h): the toolbar, the
// active family, the selected Sim with an inventory and aspiration points, and the lot's business.
//
// A test holds RecordServices for its whole length and calls Reset at the start of each run.
#include "user_tool_object_fx.h"
#include "vt_pairs.h"

#include "sg/SGUtilities.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSBusinessInfo.h"

namespace recordfx {

using namespace toolfx;

// A cell of the game's for a scope.
class Cell {
public:
    Cell(uint32_t rva, const void *value) : mCell(GameAddress<const void *>(rva)), mOld(*mCell) { *mCell = value; }
    ~Cell() { *mCell = mOld; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;

private:
    const void **mCell;
    const void *mOld;
};

struct Services {
    Plain toolbar, family, wants, bridge, person, inventory, constants, business;
    int32_t seasonView, panelMode, zoom, discount;
    uint16_t patternRotation;
    bool constrains, unlocked; // the toolbar's floor elevation and lock settings
    bool noWants, noBridge, noPerson, noInventory, noConstants;
    bool agrees; // the inventory takes what it is asked
    int business_; // 0: there is one, 1: the lookup fails, 2: it finds none
    BusinessSummary summary;
    uint32_t flaggedModels; // bit id: a node under the model has flag 2
};
inline Services gServices;
inline Services &S() { return gServices; }

struct ServiceTables {
    Table toolbar, family, wants, bridge, person, inventory, constants, business;
    ServiceTables()
    {
        toolbar.On(23, [](Plain *, void *) -> int32_t { return S().panelMode; })
            .On(31, [](Plain *, void *) -> uint16_t { return S().patternRotation; })
            .On(47, [](Plain *, void *) -> void * { return &W().undoManager; })
            .On(54, [](Plain *, void *) -> bool { return S().constrains; })
            .On(55, [](Plain *, void *) -> bool { return S().unlocked; })
            .On(64, [](Plain *, void *) -> int32_t { return S().seasonView; })
            .On(66, [](Plain *, void *) -> int32_t { return S().zoom; });
        family.On(74, [](Plain *, void *, int32_t amount) -> int32_t { return amount - amount / 4; });
        wants.On(31, [](Plain *, void *, const void *person, int32_t amount) -> void {
            Log("%s spends %d", Name(person).c_str(), amount);
        });
        bridge.On(9, [](Plain *, void *) -> void * { return S().noPerson ? nullptr : &S().person; });
        Refs(person).On(146, [](Plain *, void *) -> void * { return S().noInventory ? nullptr : &S().inventory; });
        inventory
            .On(33, [](Plain *, void *, uint32_t guid, uint32_t key, uint32_t flags, uint32_t count) -> bool {
                // The last three are 16-bit words (0x4e8af0).
                Log("inventory gets %u of %u: %d flags %#x", key & 0xffff, guid, int16_t(count), flags & 0xffff);
                return S().agrees;
            })
            .On(35, [](Plain *, void *, uint32_t guid, uint32_t key) -> bool {
                Log("inventory loses %u of %u", key & 0xffff, guid);
                return S().agrees;
            });
        Refs(constants).On(11, [](Plain *, void *, int32_t index) -> int16_t {
            if (index != 0) Die("constant", std::to_string(index).c_str());
            return int16_t(S().discount);
        });
        Refs(business).On(17, [](Plain *, void *) -> void * { return &S().summary; });

        T().globals.On(4, [](Plain *, void *) -> void * { return S().noWants ? nullptr : &S().wants; })
            .On(15, [](Plain *, void *) -> void * { return S().noBridge ? nullptr : &S().bridge; })
            .On(23, [](Plain *, void *) -> void * { return &W().controller; });
        T().simSystem.On(20, [](Plain *, void *) -> void { Log("simulation held"); })
            .On(21, [](Plain *, void *) -> void { Log("simulation let go"); })
            .On(72, [](Plain *, void *, const uint32_t *key, uint32_t iid, void **out) -> bool {
                Log("constants %s %#x", Words(key, 4).c_str(), iid);
                if (S().noConstants) return false;
                S().constants.count.Add();
                *out = &S().constants;
                return true;
            });
        T().worldDb.On(73, [](Plain *, void *, const nTSWorld::WorldTile *tile) -> bool {
            return Bit(W().inWorld, TileHash(tile));
        });
    }
};
inline ServiceTables &ServiceT()
{
    static ServiceTables tables;
    return tables;
}

inline bool __cdecl StandBusinessInfo(cITSBusinessInfo **out, uint32_t lotNumber)
{
    Log("business of lot %u", lotNumber);
    if (S().business_ == 0) {
        S().business.count.Add();
        *out = reinterpret_cast<cITSBusinessInfo *>(&S().business);
    }
    return S().business_ != 1;
}
inline bool __cdecl StandSubtreeHasFlag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t flag)
{
    Log("flag %u under %s", flag, Name(node).c_str());
    return Bit(S().flaggedModels, uint32_t(reinterpret_cast<FakeModel *>(node)->id));
}

struct RecordServices {
    Cell toolbar{0x10cc28c, &gServices.toolbar};
    shape::StandIn businessInfo{0x54c930, &GetLotBusinessInfo, &StandBusinessInfo};
    shape::StandIn subtreeHasFlag{0xaead10, &nGZSceneGraph::SubtreeHasFlag, &StandSubtreeHasFlag};

    // Fills the services and gives the world what the records look for in it.
    void Reset(Rng &rng)
    {
        Services &s = gServices;
        ServiceTables &t = ServiceT();
        Place(s.toolbar, t.toolbar, "toolbar");
        Place(s.family, t.family, "family");
        Place(s.wants, t.wants, "wants");
        Place(s.bridge, t.bridge, "bridge");
        Place(s.person, t.person, "person");
        Place(s.inventory, t.inventory, "inventory");
        Place(s.constants, t.constants, "constants");
        Place(s.business, t.business, "business");
        s.seasonView = rng.Chance(50) ? 2 : int32_t(rng.Below(5));
        s.panelMode = rng.Chance(60) ? 11 : int32_t(rng.Below(14));
        s.zoom = int32_t(rng.Below(6));
        s.discount = int32_t(rng.Below(60));
        s.patternRotation = uint16_t(rng.Below(4));
        s.constrains = rng.Chance(85);
        s.unlocked = rng.Chance(30);
        s.noWants = rng.Chance(8);
        s.noBridge = rng.Chance(8);
        s.noPerson = rng.Chance(10);
        s.noInventory = rng.Chance(10);
        s.noConstants = rng.Chance(15);
        s.agrees = rng.Chance(75);
        s.business_ = rng.Chance(70) ? 0 : 1 + int(rng.Below(2));
        std::memset(static_cast<void *>(&s.summary), 0, sizeof(s.summary));
        s.summary.mWholesaleMultiplier = float(rng.Below(300)) / 128.0f;
        s.flaggedModels = rng.Next() | rng.Next();

        World &w = gWorld;
        w.noObjectTable = false;
        w.controller.family = rng.Chance(75) ? &s.family : nullptr;
        w.controller.lot = &w.lot;
        for (int i = 0; i < kObjects; ++i) {
            FakeObject &o = w.object[i];
            w.master[i].definition = &w.definition[i];
            w.definition[i].functionSort = 0x3001 | (rng.Chance(35) ? 0x400 : 0) | (rng.Chance(35) ? 0x800 : 0);
            if (rng.Chance(40)) o.attribute[0x3b] = 0x76;
            o.attribute[8] = uint16_t(rng.Next());
            o.attribute[0x50] = uint16_t(int32_t(rng.Below(kObjects + 2)) - 1);
            o.attribute[0x51] = uint16_t(int32_t(rng.Below(kObjects + 2)) - 1);
            if (rng.Chance(40)) o.kind = 0x13;
        }
    }
};

// A record of an object, of the current side's; uncounted.
inline cTSUserToolUndoableObject *NewObjectRecord()
{
    if (gSide) return cTSUserToolUndoableObject::Create();
    return reinterpret_cast<cTSUserToolUndoableObject *(__cdecl *)()>(GameAddress<void>(0x6b5c93))();
}
// Has the undo manager make such records instead of the world's fakes. After RecordServices::Reset.
inline void MakeRealObjectRecords()
{
    static Table undoManager = [] {
        Table table = T().undoManager;
        table.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
            Log("new record %#x", classId);
            cTSUserToolUndoableObject *const made = NewObjectRecord();
            made->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&gWorld.worldDb); // as Init sets it
            made->AddRef();
            *out = made;
        });
        return table;
    }();
    gWorld.undoManager.vt = undoManager.Slots();
}

} // namespace recordfx
