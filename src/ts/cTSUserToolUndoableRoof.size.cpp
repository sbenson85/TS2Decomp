// Adding and removing roofs with undo (src/ts/cTSUserToolUndoableRoof.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableRoof.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // AcquireWorldDBRef
#include "rz/StaticGetters2.h"   // GetCachedSingletonB
#include "ts/ObjectParts.h"
#include "ts/ObjectSale.h"
#include "ts/UndoRecords.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ui/cTSMainToolbar.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/cBaseDiagonalRoof.h" // OrderRoofCorners
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>

using nTSWorld::cIWorldDB;
using nTSWorld::cIWorldRoof;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worlditer::TileCoord;

namespace {

using RoofsRef = cRZAutoRefCount<cIWorldRoof>;

constexpr int32_t kNoRoof = -1;

// The octagonal roof types: they reach one tile further than the walls they stand on.
constexpr int32_t kOctagonalType = 9;
constexpr int32_t kOctagonalType2 = 22;

bool IsOctagonal(int32_t type) { return type == kOctagonalType || type == kOctagonalType2; }

constexpr uint32_t kSurfaceAttribute = 0x52;
constexpr uint16_t kSurfaceHangs = 1u << 2;

constexpr uint32_t kRoofsChanged = 5; // PostWorldChangedMessage

// The world database, held for a call.
class WorldHold {
public:
    WorldHold() { AcquireWorldDBRef(&mRef); }
    ~WorldHold() { mRef.ReleaseObject(); }
    WorldHold(const WorldHold &) = delete;
    WorldHold &operator=(const WorldHold &) = delete;
    cIWorldDB *Get() const { return static_cast<cIWorldDB *>(mRef.mObject); }

private:
    ScopedRef mRef;
};

RoofsRef RoofsOf(cIWorldDB *world) { return RoofsRef(static_cast<cIWorldRoof *>(world->GetRoofs())); }

cITSUserToolUndoManager *UndoManager()
{
    return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->GetUndoManager();
}

int32_t TilesUnder(const cTSUserToolUndoableRoof::Corner &a, const cTSUserToolUndoableRoof::Corner &b)
{
    return static_cast<int32_t>(std::fabs(a.y - b.y) * std::fabs(a.x - b.x));
}

} // namespace

// 0x6bde45
cTSUserToolUndoableRoof::Roof::Roof(int32_t id, const Corner &corner0, const Corner &corner1, int32_t type,
                                    bool announced, float pitch, uint32_t unidentified2c)
    : mId(id),
      mCorner0(corner0),
      mCorner1(corner1),
      mType(type),
      mPitch(pitch),
      mAnnounced(announced),
      mUnidentified2c(unidentified2c)
{
}

// 0x6bde9b
cTSUserToolUndoableRoof::cTSUserToolUndoableRoof() : mState(kNoChange) {}

// 0x6bdec8
cTSUserToolUndoableRoof::~cTSUserToolUndoableRoof() = default;

// 0x6be237
cIGZUnknown *__cdecl cTSUserToolUndoableRoof::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableRoof);
}

// 0x6be347
uint32_t cTSUserToolUndoableRoof::UndoSelf()
{
    ReverseAll();
    return 0;
}

uint32_t cTSUserToolUndoableRoof::RedoSelf()
{
    ReverseAll();
    return 0;
}

// 0x6be34f
uint32_t cTSUserToolUndoableRoof::CommitSelf()
{
    ReverseAll();
    mRoofs.clear();
    mState = kNoChange;
    return 0;
}

// 0x6be4a7
bool cTSUserToolUndoableRoof::AddRoof(const Corner *corner0, const Corner *corner1, int32_t type, int32_t *outId,
                                      float pitch, uint32_t unidentified2c, bool announced)
{
    const WorldHold world;
    const RoofsRef roofs = RoofsOf(world.Get());
    const int32_t cost = TilesUnder(*corner0, *corner1) * PriceOf(type);
    const int32_t id = announced ? roofs->AddRoof(corner0, corner1, type, pitch, unidentified2c, kNoRoof)
                                 : roofs->AddRoofQuietly(corner0, corner1, type, unidentified2c, kNoRoof);
    *outId = id;
    if (id == kNoRoof) return false;

    const Roof roof(id, *corner0, *corner1, type, announced, pitch, unidentified2c);
    RehangObjects(&roof);
    mRoofs.push_back(roof);
    SetCost(UnidentifiedFlooredValue() + cost);
    mState = kOnLot;
    return true;
}

// 0x6be5f4
bool cTSUserToolUndoableRoof::RemoveRoof(int32_t id, bool announced)
{
    const WorldHold world;
    const RoofsRef roofs = RoofsOf(world.Get());
    const nTSWorld::tRoofObject *const removed = roofs->GetRoof(id);
    if (!removed) return false;

    Roof roof(static_cast<int32_t>(removed->mRoofId), removed->Corner0(), removed->Corner1(), removed->mType, announced,
              removed->mPitch, removed->mUnidentified2c);
    const float overhang = IsOctagonal(removed->mType) ? 1.0f : 0.0f;
    roof.mCorner0.x += overhang;
    roof.mCorner0.y += overhang;
    roof.mCorner1.x -= overhang;
    roof.mCorner1.y -= overhang;
    if (!(announced ? roofs->RemoveRoof(roof.mId) : roofs->DeleteRoof(roof.mId))) return false;

    RehangObjects(&roof);
    mRoofs.push_back(roof);
    const float valueScale = TSGlobals()->GetCatalog()->GetValueScale();
    const auto resalePrice = static_cast<int32_t>(static_cast<float>(PriceOf(roof.mType)) * valueScale);
    const int32_t refund = TilesUnder(roof.mCorner0, roof.mCorner1) * resalePrice;
    SetCost(UnidentifiedFlooredValue() - refund);
    mState = kOffLot;
    return true;
}

// 0x6be36a
void cTSUserToolUndoableRoof::ReverseAll()
{
    const RoofsRef roofs = RoofsOf(worldsvc::GetWorldDB());
    bool done = true;
    bool needsRefresh = false;
    for (const Roof &roof : mRoofs) {
        if (!roof.mAnnounced) needsRefresh = true;
        if (mState == kOnLot) {
            done &= roof.mAnnounced ? roofs->RemoveRoof(roof.mId) : roofs->DeleteRoof(roof.mId);
        } else {
            const int32_t id = roof.mAnnounced
                                   ? roofs->AddRoof(&roof.mCorner0, &roof.mCorner1, roof.mType, roof.mPitch,
                                                    roof.mUnidentified2c, roof.mId)
                                   : roofs->AddRoofQuietly(&roof.mCorner0, &roof.mCorner1, roof.mType,
                                                           roof.mUnidentified2c, roof.mId);
            done &= id != kNoRoof;
        }
    }
    if (!done) return;
    mState = mState == kOnLot ? kOffLot : kOnLot;
    if (needsRefresh) {
        roofs->PostRefresh();
        PostWorldChangedMessage(kRoofsChanged);
    }
}

// 0x6be303
int32_t __cdecl cTSUserToolUndoableRoof::PriceOf(int32_t type)
{
    auto *const product = static_cast<cITSProductRoof *>(TSGlobals()->GetCatalog()->FindRoof(CatalogIdOf(type)));
    return product ? static_cast<int32_t>(product->GetPrice()) : 0;
}

// 0x800340
uint32_t __cdecl cTSUserToolUndoableRoof::CatalogIdOf(int32_t type)
{
    static constexpr uint32_t kCatalogIds[] = {
        0,    1,    2,    3,    4,    5,    0xc,  0xd,  0xe,  0x12, 0x13,
        0x14, 0x15, 0x16, 0x17, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20,
    };
    static_assert(std::size(kCatalogIds) == 22);
    if (type < 1 || type > static_cast<int32_t>(std::size(kCatalogIds))) return ~0u;
    return kCatalogIds[type - 1];
}

// ---- what hangs from the ceiling ----

// 0x6be7c3
void cTSUserToolUndoableRoof::RehangObjects(const Roof *roof)
{
    const auto level = static_cast<int32_t>(roof->mCorner0.level);
    const auto rehangTile = [this](const TileCoord &at) {
        const WorldTile tile{at.x, at.y, at.level};
        RehangObjectsOnTile(&tile);
    };

    if (worldstructure::IsKindInSupportRange(static_cast<int32_t>(roof->mUnidentified2c))) {
        // Set diagonally: the diamond of the box, longer by two tiles along the longer side.
        float x0;
        float y0;
        float x1;
        float y1;
        nTSWorld::OrderRoofCorners(&roof->mCorner0.x, &roof->mCorner1.x, &x0, &y0, &x1, &y1);
        if (std::fabs(y1 - y0) > std::fabs(x1 - x0)) {
            y1 += 2.0f;
            x0 -= 1.0f;
            y0 -= 2.0f;
        } else {
            x1 += 2.0f;
            x0 -= 2.0f;
            y0 -= 1.0f;
        }
        const TileCoord first{static_cast<int32_t>(x0), static_cast<int32_t>(y0), level};
        const TileCoord last{static_cast<int32_t>(x1), static_cast<int32_t>(y1), level};
        worlditer::TileDiamondIterator diamond;
        for (diamond.Construct(&first, &last); !diamond.Done(); diamond.Next()) {
            TileCoord tile;
            rehangTile(*diamond.Get(&tile));
        }
        return;
    }

    const Corner &a = roof->mCorner0;
    const Corner &b = roof->mCorner1;
    const float lowX = std::max(std::min(a.x, b.x) - 1.0f, mWorldDB->GetMinXF());
    const float lowY = std::max(std::min(a.y, b.y) - 1.0f, mWorldDB->GetMinYF());
    const TileCoord first{static_cast<int32_t>(lowX), static_cast<int32_t>(lowY), level};
    const TileCoord last{static_cast<int32_t>(std::max(a.x, b.x)), static_cast<int32_t>(std::max(a.y, b.y)), level};
    worlditer::TileBoxIterator box;
    for (box.Construct(&first, &last); !box.Done(); box.Next()) {
        TileCoord tile;
        rehangTile(*box.Get(&tile));
    }
}

// 0x6bea55
void cTSUserToolUndoableRoof::RehangObjectsOnTile(const WorldTile *tile)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    auto *const roofs = static_cast<cIWorldRoof *>(world->GetRoofs());
    std::set<ifaces::cTSObject *> unsupported; // a multi-tile object may be on the tile with several parts

    const int32_t count = world->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        auto *object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(i, tile, 1));
        if (!object || !(object->GetAttribute(kSurfaceAttribute) & kSurfaceHangs)) continue;

        WorldPoint position;
        object->GetWorldPosition(&position.x);
        const WorldPoint above{position.x, position.y, position.level + 1};
        const auto ground = static_cast<float>(worldheights::GroundHeightAt(&position));
        const float storey = static_cast<float>(worldheights::GroundHeightAt(&above)) - ground;
        const float ceiling = roofs->RoofCeilingHeightAt(&position) - ground;
        if (object->GetStandingHeight() == ceiling) continue;

        if (ceiling == storey) { // no roof here: it would hang from nothing
            if (object->ForwardsPrimitives()) object = objectparts::LeadPart(object)->GetMainObject();
            unsupported.insert(object);
        } else {
            MoveObject(object, &position, ceiling);
        }
    }
    for (ifaces::cTSObject *const object : unsupported) SellObject(object);
}

// 0x6be26f
void cTSUserToolUndoableRoof::MoveObject(ifaces::cTSObject *object, const WorldPoint *position, float height)
{
    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    undorecords::Renew(record, UndoManager());
    const GroundCursorPos place{position->x, position->y, position->level};
    if (record->PickUpObject(object) && record->PlaceAt(&place, height)) {
        UserToolBuyBuildHelpers::AddPreChild(this, record.Get());
    } else {
        record->Shutdown();
    }
}

// 0x6bdf65
void cTSUserToolUndoableRoof::SellObject(ifaces::cTSObject *object)
{
    cITSUserToolUndoManager *const manager = UndoManager();
    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    undorecords::Renew(record, manager);
    ObjectPlacement::SnapState state;
    bool sold = objectsale::SellRoofObject(object, record.Get(), manager, &state);
    if (!sold) { // also when it may not be sold: it cannot stay
        undorecords::Renew(record, manager);
        sold = record->PickUpObject(object) && record->DeleteObject();
    }
    if (sold) {
        UserToolBuyBuildHelpers::AddPreChild(this, record.Get());
    } else { // not reached: only null is refused, and that has been looked into above
        record->Shutdown();
    }
}
