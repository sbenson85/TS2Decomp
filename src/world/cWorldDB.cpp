// nTSWorld::cWorldDB (RVAs 1.18.0.187): the class in the standalone shape (src/world/cWorldDB.h).
#include "rz/RZMessageServer.h"
#include "world/cWorldDB.h"
#include "world/cLotEdgeHelper.h"
#include "world/cPartitionManager.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"
#include "world/WorldHeights.h"
#include "world/WorldMessageData.h"
#include "world/WorldTileMath.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSNHoodOccupantManager.h"
#include "ifaces/cITSNHoodRoadOccupant.h"
#include "ifaces/cITSPersistSystem.h"
#include "misc/UtilitiesC.h"    // MessageIdSet
#include "rz/MiscHelpersB.h"    // MessageIdSet
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZMessage2Standard.h"
#include "simantics/SimGeometry.h"
#include "ts/cCheatCommand.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSObjectFootprint.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#include <set>
#include <vector>
#include "ifaces/cRZMessage2Standard.h"

namespace nTSWorld {

namespace {

void *MessageServer() { return GetCachedMessageServer(); }

// The cheat system asked of the framework afresh for each command, the command added (uncounted: the system counts
// what it keeps), the system released.
void AddCheat(nGZCommandParser::cICommand *cheat)
{
    ScopedRef system{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid, &system.mObject);
    if (system.mObject) static_cast<cITSCheatSystem *>(system.mObject)->AddCommand(cheat);
    // Deliberate leak fix: without a cheat system the original leaks the command; ours frees it since nothing else holds it.
    else delete static_cast<cCheatCommand *>(cheat);
    system.ReleaseObject();
}
// 0x7dd9d0 (__cdecl): the tile of a point (x, y floored, the level kept).
void TileOf(WorldCell *out, const WorldPoint *point)
{
    const float pos[3] = {point->x, point->y, 0.0f};
    int32_t tile[3] = {};
    worldmath::PositionToTile(tile, pos); // 0x7dd9d0
    out->x = tile[0];
    out->y = tile[1];
    out->level = point->level;
}
void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }

constexpr uint32_t kSettingsClass = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x6bb22f38;
constexpr uint32_t kUnevenTilesSetting = 0x0c02efce;
constexpr uint32_t kMaxGradeSetting = 0x2c02eff6;
constexpr uint32_t kSimReadyMessage = 0xad;
constexpr uint32_t kSimReadyRepost = 0x6b4d074c;
constexpr uint32_t kMessageIid = 0x65297976;

// The pattern Load puts under a first-layer tile whose second layer is empty (slot 42).
constexpr char kUnderlayPattern[] = "156eb748";
// cITSBaseLotInfo's flag for lots whose terrain comes from their own save (Create, slot 12).
constexpr uint32_t kLotFromSegment = 0x80;

// The masks that clear one rotation nibble (0xebb30c).
constexpr uint16_t kRotationKeep[4] = {0xfff0, 0xff0f, 0xf0ff, 0x0fff};

// The settings service (the framework's 0x0ac1887e / 0x6bb22f38), a counted local.
ScopedRef Settings()
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(kSettingsClass, kSettingsIid, &settings.mObject);
    return settings;
}

// The settings service as the property manager whose watches cWorldDB adds and removes.
cIGZPropertyManagerString *Manager(const ScopedRef &settings)
{
    return static_cast<cIGZPropertyManagerString *>(settings.mObject);
}

// A new standard message (RZMemory), counted once when allocated.
cRZMessage2Standard *NewMessage(uint32_t id)
{
    auto *const message = new cRZMessage2Standard; // null when the allocation failed
    if (message) As<ifaces::cIGZMessage2Standard>(message)->AddRef();
    As<ifaces::cIGZMessage2Standard>(message)->SetType(id); // used unchecked, as the original does
    return message;
}
void ReleaseMessage(cRZMessage2Standard *message)
{
    if (message) As<ifaces::cIGZMessage2Standard>(message)->Release();
}
void Post(void *message) { As<ifaces::cIGZMessageServer>(MessageServer())->MessageSend(message); }

// The record handed to the message (slot 33), the message posted, the record released.
void PostWithRecord(cRZMessage2Standard *message, cWorldDBMessageData *record)
{
    record->AddRef();
    As<ifaces::cIGZMessage2Standard>(message)->SetObject(record);
    Post(message);
    record->Release();
}

// AddObjectRects' tile of a coordinate: matches the game's fast-floor (1.5 * 2^23 bias), because
// WorldDB_Run exercises subnormal and |v| >= 2^22 float bit patterns where std::floor differs.
int32_t FloorTile(float v)
{
    const float biased = v - 0.5f + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    const int32_t n = static_cast<int32_t>(bits + 0xb4c00000u);
    return static_cast<float>(n + 1) == v ? n + 1 : n;
}

// The neighbourhood's lot `lotId` (not released, as the original's lookups) by its base lot info's flags.
bool LotFlagged(int32_t lotId, uint32_t mask)
{
    auto *const lot = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->GetLot(lotId));
    return As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo())->HasFlags(mask) != 0;
}

bool SameName(const char *a, const char *b)
{
    if (!a) return !b;
    return b && _stricmp(a, b) == 0;
}

} // namespace

// ---- construction ----

// 0xd0b6c0 (506 B): the service base (id 0x4a037ee3, priority -1,000,001), the members (see the header) and the message it
// takes, 0xad.
cWorldDB::cWorldDB() : rz::cRZSystemService(kServiceId, kPriority) { mMessageIds.insert(kSimReadyMessage); }

// 0xd0b960 (614 B): the members in reverse order (the counted pointers released, the object cells, the name, the message
// ids), then the base.
cWorldDB::~cWorldDB() noexcept {}

cWorldDB *__fastcall cWorldDBAdapters::Construct(void *memory, void *) { return ::new (memory) cWorldDB; }

// ---- cIGZUnknown ----

// 0xd11360: cIWorldDB -> +0x1c, the class id -> this (both counted), else the service's; a null `out` fails.
bool cWorldDB::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kIid) {
        *out = static_cast<cIWorldDB *>(this);
        AddRef();
        return true;
    }
    if (riid == kClassId) {
        *out = this;
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

uint32_t cWorldDB::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cWorldDB::Release() { return rz::cRZSystemService::Release(); }

// ---- cIGZSystemService ----

// 0xd0e6b0 (2030 B): the message registered, the two settings watched (with their defaults), the static tables, then the
// grids, the framework's world objects, the object index and the pattern table made.
bool cWorldDB::Init()
{
    mMessageIds.AddNotifications(
        MessageTarget(), nullptr);
    ScopedRef settings = Settings();
    {
        GZServiceString key("unevenTilesFloorable");
        gz::AnyBoolean value{1};
        // ORIGINAL-BUG: the settings service is used without a null check (the original's watch calls).
        Manager(settings)->AddNotification(MessageTarget(), kUnevenTilesSetting, &key, &value);
    }
    {
        GZServiceString key("maxTerrainGrade");
        gz::AnyUint32 value{5};
        Manager(settings)->AddNotification(MessageTarget(), kMaxGradeSetting, &key, &value);
    }
    SetUpStatics();

    mPatterns.Assign(new PatternGrid());
    mRotations.Assign(new RotationGrid());
    mPatternsB.Assign(new PatternGrid());
    mRotationsB.Assign(new RotationGrid());
    mElevations.Assign(new FloatGrid());
    mVisibility.Assign(new VisibilityGrid());
    mBytes.Assign(new ByteGrid());

    // The framework's objects: the old one released, the new one made (the director's slot 3), then its slot 3 (Init).
    auto make = [](auto &member, uint32_t classId, uint32_t iid) {
        cIGZCOM *const director = GZCOM();
        director->GetClassObject(classId, iid, member.Out());
        if (member) member->Init();
    };
    make(mTerrain, 0x4b58975b, 0xeb589762);
    make(mRoofs, 0xab9406aa, 0xab9406b1);
    make(mPools, 0x0c900fdb, 0x2c900fe6);
    make(mCurvedPools, 0x916da14d, 0x916da151);
    make(mPartitions, 0x6ca2a642, 0x6ca2a64e);

    mObjects.Assign(new ObjectGrid());
    mObjectIndex.Assign(new cVertexLayer());
    mPatternTable.Assign(new cStringMap()); // its constructor leaves the table key unset; it is set here
    mPatternTable->mAllowZeroId = 0;        // id 0 is the empty pattern's, never handed out
    mPatternTable->mTableKey = 1;
    mDeckFoundations.Assign(new DeckGrid());
    mAwnings.Assign(new AwningGrid());
    make(mOutsideSupport, 0xb21f9b20, 0xb21f9b25);

    mInitialized = true;
    settings.ReleaseObject();
    return true;
}

// 0xd133c0 (829 B): the message unregistered, the settings unwatched, the grids released, the framework's objects shut down
// (slot 4) and released, the object cells cleared.
bool cWorldDB::Shutdown()
{
    mInitialized = false;
    mMessageIds.RemoveNotifications(
        MessageTarget(), nullptr);
    ScopedRef settings = Settings();
    if (settings.mObject) {
        {
            GZServiceString key("unevenTilesFloorable");
            Manager(settings)->RemoveNotification(MessageTarget(), kUnevenTilesSetting, &key);
        }
        GZServiceString key("maxTerrainGrade");
        Manager(settings)->RemoveNotification(MessageTarget(), kMaxGradeSetting, &key);
    }
    mPatterns.Clear();
    mRotations.Clear();
    mPatternsB.Clear();
    mRotationsB.Clear();
    mElevations.Clear();
    mVisibility.Clear();
    mBytes.Clear();
    auto shut = [](auto &member) {
        if (member) {
            member->Shutdown();
            member.Clear();
        }
    };
    shut(mTerrain);
    shut(mRoofs);
    shut(mPools);
    shut(mCurvedPools);
    shut(mPartitions);
    mObjects.Clear();
    mObjectIndex.Clear();
    mPatternTable.Clear();
    mDeckFoundations.Clear();
    mAwnings.Clear();
    shut(mOutsideSupport);
    mObjectCells.clear();
    settings.ReleaseObject();
    return true;
}

// ---- cIGZMessageTarget2 ----

// 0xd0db70 (392 B): the two settings' changes kept; 0xad (the sim is ready) re-posts the message once as 0x6b4d074c, then
// rebuilds the derived floor data. Anything that is not a standard message fails.
bool cWorldDB::DoMessage(void *message)
{
    if (!message) return false;
    void *standard = nullptr;
    if (!As<ifaces::cIGZMessage2Standard>(message)->QueryInterface(kMessageIid, &standard)) {
        if (standard) As<cIGZUnknown>(standard)->Release();
        return false;
    }
    switch (As<ifaces::cIGZMessage2Standard>(standard)->GetType()) {
    case kSimReadyMessage:
        if (!mReposted) {
            // ORIGINAL-BUG: a new message is made and counted, but the incoming one is what gets the new id and is posted;
            // the new one is released unused.
            auto *const unused = new cRZMessage2Standard; // null when the allocation failed
            if (unused) As<ifaces::cIGZMessage2Standard>(unused)->AddRef();
            As<ifaces::cIGZMessage2Standard>(message)->SetType(kSimReadyRepost);
            Post(message);
            mReposted = true;
            ReleaseMessage(unused);
        }
        RebuildDerived(this);
        break;
    case kUnevenTilesSetting:
        if (As<ifaces::cRZMessage2Standard>(standard)->HasValue1()) {
            if (auto *const value =
                    static_cast<const gz::AnyBoolean *>(static_cast<cIGZMessage2Standard *>(standard)->GetVoid2()))
                mUnevenTilesFloorable = value->mValue;
        }
        break;
    case kMaxGradeSetting:
        if (As<ifaces::cRZMessage2Standard>(standard)->HasValue1()) {
            if (auto *const value =
                    static_cast<const gz::AnyUint32 *>(static_cast<cIGZMessage2Standard *>(standard)->GetVoid2()))
                mMaxTerrainGrade = value->mValue;
        }
        break;
    default:
        break;
    }
    if (standard) As<cIGZUnknown>(standard)->Release();
    return true;
}

// ---- cIGZSerializable ----

// 0xd143e0 (362 B): the class id, version 7, "cWorldDB", the bounds and levels, whether it has a name, the name.
bool cWorldDB::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(7u);
    {
        WorldString tag("cWorldDB");
        stream->SetGZStr(&tag.s);
        stream->SetSint32(GetMinX());
        stream->SetSint32(GetMinY());
        stream->SetSint32(GetMinLevel());
        stream->SetSint32(GetMaxX());
        stream->SetSint32(GetMaxY());
        stream->SetSint32(GetMaxLevel());
        stream->SetSint32(mHasName ? 1u : 0u);
        if (mHasName) stream->SetGZStr(&mName.s);
    }
    return true;
}

// 0xd11ce0 (416 B): the class id must match and the version be 1..7. Version 1 has the sizes only (the origin 0); from 4 on,
// whether there is a name, and the name.
bool cWorldDB::Read(ifaces::cIGZIStream *stream)
{
    uint32_t clsid = 0; // stream locals start at 0 (uninitialised in the original): a silent stream fails the class id
    stream->GetUint32(&clsid);
    if (clsid != GetGZCLSID()) return false;
    uint32_t version = 0;
    stream->GetUint32(&version);
    if (version - 1 > 6) return false;
    WorldString tag;
    stream->GetGZStr(&tag.s);
    int32_t minX = 0, minY = 0, minLevel = 0, maxX = 0, maxY = 0, maxLevel = 0;
    if (version == 1) {
        int32_t sizeX = 0, sizeY = 0, levels = 0;
        stream->GetSint32(&sizeX);
        stream->GetSint32(&sizeY);
        stream->GetSint32(&levels);
        maxX = sizeX - 1;
        maxY = sizeY - 1;
        maxLevel = levels - 1;
    } else {
        stream->GetSint32(&minX);
        stream->GetSint32(&minY);
        stream->GetSint32(&minLevel);
        stream->GetSint32(&maxX);
        stream->GetSint32(&maxY);
        stream->GetSint32(&maxLevel);
    }
    mMinX = minX;
    mMinY = minY;
    mMinLevel = minLevel;
    mMaxX = maxX;
    mMaxY = maxY;
    mMaxLevel = maxLevel;
    if (version >= 4) {
        int32_t hasName = 0;
        stream->GetSint32(&hasName);
        mHasName = hasName == 1;
        if (mHasName) stream->GetGZStr(&mName.s);
    }
    return true;
}

uint32_t cWorldDB::GetGZCLSID() { return kClassId; } // 0xd0e2c0

// ---- cIWorldDB: bounds, levels, persistence ----

// 0xd13310: the bounds stored and handed to the partitions (slot 5), then the grids resized.
void cWorldDB::SetBounds(int32_t minX, int32_t minY, int32_t maxX, int32_t maxY)
{
    mMinX = minX;
    mMinY = minY;
    mMaxX = maxX;
    mMaxY = maxY;
    mPartitions->SetBounds(minX, minY, maxX, maxY);
    ResizeGrids();
}

// 0xd13180: the levels changed, then 0x2b4d1900 posted.
void cWorldDB::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    SetLevelsImpl(minLevel, maxLevel);
    cRZMessage2Standard *const message = NewMessage(0x2b4d1900);
    Post(message);
    ReleaseMessage(message);
}

// 0xd13230: the grids' contents shifted for a changed bottom (0xd0d040 with the levels gained below) and top, the levels
// stored and handed to the partitions (slot 6).
void cWorldDB::SetLevelsImpl(int32_t minLevel, int32_t maxLevel)
{
    // ORIGINAL-BUG: the levels are stored only after both shifts, so the top's shift fills from the old level count. A
    // bottom raised (grids shrunk) together with a top raised writes the new top levels past the grids' ends; the game's
    // callers move one end at a time (or start from 0..0).
    if (minLevel != mMinLevel) ShiftLevels(mMinLevel - minLevel, false);
    if (maxLevel != mMaxLevel) ShiftLevels(maxLevel - mMaxLevel, true);
    mMinLevel = minLevel;
    mMaxLevel = maxLevel;
    if (mPartitions) mPartitions->SetLevels(minLevel, maxLevel);
}

// 0xd0d040 (729 B): every grid and the partitions shifted by `delta` levels (at the top when `top`). Levels gained take
// the bytes of the old edge level (the top one, or the old bottom one) and elevations a level height (3.0) above the
// level below them (or below the level above). The level count is read before the levels change.
void cWorldDB::ShiftLevels(int32_t delta, bool top)
{
    mPatterns->ShiftLevels(delta, top);
    mRotations->ShiftLevels(delta, top);
    mPatternsB->ShiftLevels(delta, top);
    mRotationsB->ShiftLevels(delta, top);
    mElevations->ShiftLevels(delta, top);
    mVisibility->ShiftLevels(delta, top);
    mBytes->ShiftLevels(delta, top);
    mObjects->ShiftLevels(delta, top);
    mDeckFoundations->ShiftLevels(delta, top);
    mAwnings->ShiftLevels(delta, top);
    mPartitions->ShiftLevels(delta, top);
    if (delta <= 0) return;

    const int32_t levels = GetLevelCount();
    const int32_t width = GetWidth();
    const int32_t height = GetHeight();
    const int32_t first = top ? levels : 0; // the first new level
    const int32_t last = first + delta - 1;
    const int32_t edge = top ? first - 1 : last + 1; // the old level the new ones copy
    for (int32_t z = first; z <= last; ++z)
        for (int32_t x = 0; x < width; ++x)
            for (int32_t y = 0; y < height; ++y) mBytes->At(x, y, z) = mBytes->At(x, y, edge);

    constexpr float kLevelRise = 3.0f;
    FloatGrid &elevations = *mElevations.Get();
    for (int32_t x = 0; x <= width; ++x)
        for (int32_t y = 0; y <= height; ++y) {
            if (top)
                for (int32_t z = first; z <= last; ++z) elevations.At(x, y, z) = elevations.At(x, y, z - 1) + kLevelRise;
            else
                for (int32_t z = last; z >= first; --z) elevations.At(x, y, z) = elevations.At(x, y, z + 1) - kLevelRise;
        }
}

namespace {
// New elements take the tile type's default (the game's resizers 0xd12260, 0xd14650, 0x3c07f0, 0xd122e0, 0x81e070,
// 0xd14550, 0xd145e0, 0xd121e0 fill with it): patterns 0, rotations 0x1111, visibility 1 per segment, deck markers and
// awnings -1.
template <class T> void Resize(c3DArray<T> *grid, int32_t sizeX, int32_t sizeY, int32_t sizeZ, const T &fill = T())
{
    grid->mData.resize(static_cast<size_t>(static_cast<uint32_t>(sizeX * sizeY * sizeZ)), fill);
    grid->mSizeX = sizeX;
    grid->mSizeY = sizeY;
    grid->mSizeZ = sizeZ;
}
} // namespace

// 0xd11e80 (377 B): the terrain sized (slot 9) and every grid resized to the lot (the elevations one more each way, the
// deck markers one level fewer), then the partitions' slot 13.
void cWorldDB::ResizeGrids()
{
    const int32_t width = GetWidth();
    const int32_t height = GetHeight();
    const int32_t levels = GetLevelCount();
    mTerrain->SetSize(width, height);
    Resize(mPatterns.Get(), width, height, levels);
    constexpr FloorRotationTile kNoRotation = 0x1111;
    Resize(mRotations.Get(), width, height, levels, kNoRotation);
    Resize(mPatternsB.Get(), width, height, levels);
    Resize(mRotationsB.Get(), width, height, levels, kNoRotation);
    Resize(mElevations.Get(), width + 1, height + 1, levels);
    Resize(mVisibility.Get(), width, height, levels, FloorVisibilityTile{{1, 1, 1, 1}});
    Resize(mBytes.Get(), width, height, levels);
    Resize(mObjects.Get(), width, height, levels);
    Resize(mDeckFoundations.Get(), width, height, levels - 1, DeckFoundationTile{{~0u, ~0u, ~0u, ~0u}});
    Resize(mAwnings.Get(), width, height, levels, AwningTile{~0u, ~0u});
    mPartitions->Rebuild();
}

// 0xd12360 (452 B): the database and its grids saved through the persist system (slot 72: object, writer, type), the
// derived data rebuilt, the objects (unless skipped), the pattern table and the second layer, the framework's objects (slot
// 5, the partitions slot 7), the rotations, then a proxy manager made for the save (slots 3, 7, 5, 4) and released.
bool cWorldDB::Save(void *writer, bool skipObjects)
{
    void *const persist = PersistSystem();
    auto save = [&](const void *object, uint32_t type) { As<ifaces::cITSPersistSystem>(persist)->WriteResourceToFileRef(As<ifaces::cIGZSerializable>(object), writer, type); };
    save(static_cast<cIWorldDB *>(this), 0); // the database by its world face
    save(mPatterns.Get(), 0);
    save(mElevations.Get(), 1);
    save(mVisibility.Get(), 0x15);
    save(mBytes.Get(), 3);
    RebuildDerived(this);
    if (!skipObjects) {
        save(mObjects.Get(), 0xc);
        save(mObjectIndex.Get(), 0x10);
    }
    save(mPatternTable.Get(), 0xe);
    save(mPatternsB.Get(), 0x5d01);
    save(mDeckFoundations.Get(), 0x14);
    save(mAwnings.Get(), 0x1b);
    mTerrain->Write(writer);
    mRoofs->Write(writer);
    mPools->Write(writer);
    mCurvedPools->Write(writer);
    mPartitions->Write(writer);
    save(mRotations.Get(), 0x20);
    save(mRotationsB.Get(), 0x5d02);
    cIGZCOM *const director = GZCOM();
    director->GetClassObject(0x8ce45d10u, 0x8ce45d17u, mProxies.Out());
    if (mProxies) {
        mProxies->Init();
        mProxies->CollectFrom(this);
        mProxies->Write(writer);
        mProxies->Shutdown();
        mProxies.Clear();
    }
    return true;
}

// 0xd15080 (266 B): the world's two cheats added to the cheat system ("setHighestAllowedLevel", "roofSlopeAngle").
void cWorldDB::SetUpStatics()
{
    AddCheat(new cHighestAllowedLevelCheat());
    AddCheat(new cRoofSlopeFactorCheat());
}

namespace {

// An object of the lot's object table, counted while held (its slots 1 and 2 are cIGZUnknown's AddRef / Release).
class HeldObject {
public:
    explicit HeldObject(void *object) : mObject(static_cast<ifaces::cTSObject *>(object))
    {
        if (object) As<cIGZUnknown>(mObject)->AddRef();
    }
    HeldObject(const HeldObject &) = delete;
    HeldObject &operator=(const HeldObject &) = delete;
    ~HeldObject()
    {
        if (mObject) As<cIGZUnknown>(mObject)->Release();
    }
    ifaces::cTSObject *operator->() const { return mObject; }
    explicit operator bool() const { return mObject != nullptr; }

private:
    ifaces::cTSObject *mObject;
};

// Whether two rectangles (x0, y0, x1, y1) that are both non-empty overlap, edges not counting.
bool Overlaps(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1)
{
    return ax0 < ax1 && ay0 < ay1 && bx0 < bx1 && by0 < by1 && ax0 < bx1 && bx0 < ax1 && ay0 < by1 && by0 < ay1;
}

// The object's footprint where it stands now (its position, slot 42, turned by its facing notch, slot 43).
const FootprintCache *FootprintNow(ifaces::cTSObject *tsObject)
{
    WorldPoint position{};
    tsObject->GetDefinitionKey(&position);
    int32_t notch = tsObject->GetFacingNotch();
    return static_cast<const FootprintCache *>(tsObject->GetFootprintRects(&position, &notch));
}

// Whether the footprint covers some of the tile: its extent overlaps the tile's square, and one of its rectangles does.
bool FootprintCovers(const FootprintCache *footprint, const WorldTile &tile)
{
    const float x0 = float(tile.x), x1 = float(tile.x + 1);
    const float y0 = float(tile.y), y1 = float(tile.y + 1);
    if (!Overlaps(x0, y0, x1, y1, footprint->mMinX, footprint->mMinY, footprint->mMaxX, footprint->mMaxY)) return false;
    for (const float *rect = footprint->mBegin; rect != footprint->mEnd; rect += 4) {
        if (Overlaps(rect[0], rect[1], rect[2], rect[3], x0, y0, x1, y1)) return true;
    }
    return false;
}

void __stdcall MarkLotRoadSides(int32_t lotId); // 0xd13a60 (__stdcall), below with the lot edges

} // namespace

// 0xd17090 (1835 B): the object listing checked against the object table, tile by tile over every level. An entry whose
// object is gone is dropped, and the object's footprint too; an object hidden or linked to another keeps only its
// footprint (or loses it, slot 107); a whole object listed on a tile it no longer stands on moves to its own tile; a
// footprint that no longer covers its tile is laid again from the object's footprint where it stands.
void cWorldDB::RebuildDerived(cWorldDB *const db)
{
    cIWorldDB *const world = db; // null stays null
    constexpr uint16_t kUnlistedAttribute = 0x2a; // bit 13: the object keeps no tile entry of its own
    constexpr uint16_t kUnlistedBit = 0x2000;
    ifaces::GscObjectTable *const objectTable = TSGlobals()->GetObjectTable();
    std::set<int32_t> relaid;   // footprints laid again at the end
    std::set<int32_t> unlisted; // footprints taken off at the end
    worlditer::TileBoxIterator tiles{};
    tiles.ConstructAll(world);
    for (; !tiles.Done(); tiles.Next()) {
        worlditer::TileCoord coord{};
        tiles.Get(&coord);
        const WorldTile tile{coord.x, coord.y, coord.level, 0, {}};
        std::vector<int32_t> stale; // whole-object entries taken off this tile
        const int32_t count = world->CountObjects(&tile);
        for (int32_t i = 0; i < count; ++i) {
            const int32_t id = world->GetObjectAt(i, &tile, true);
            const HeldObject object{objectTable->FindObject(id)};
            if (!object) {
                unlisted.insert(id);
                stale.push_back(id);
            } else if (!object->IsAvailable() || object->GetLinkedObject() ||
                       (object->GetAttribute(kUnlistedAttribute) & kUnlistedBit)) {
                // Slot 107 (one implementation, 0x531160): true for an object that does not forward primitives (slot
                // 104) and either answers slot 309 or has its definition's field 0x4e set. Such an object is only taken
                // off the tiles, where another is forgotten as stale.
                if (object->UnidentifiedSlot107()) unlisted.insert(id);
                else stale.push_back(id);
            } else if (!object->UnidentifiedSlot107()) {
                WorldPoint position{};
                object->GetDefinitionKey(&position);
                WorldTile own{};
                worldmath::PositionToTile(&own.x, &position.x);
                if (own.x == tile.x && own.y == tile.y && own.level == tile.level) continue;
                stale.push_back(id);
                if (world->FindObject(id, &own, true) < 0) {
                    WorldPoint now{};
                    world->AddObjectAt(id, static_cast<const WorldPoint *>(object->GetDefinitionKey(&now)));
                }
            } else if (!FootprintCovers(FootprintNow(object.operator->()), tile)) {
                relaid.insert(id);
            }
        }
        WorldPoint centre{};
        simgeom::TileCentre(&centre.x, &tile.x);
        for (const int32_t id : stale) world->RemoveObjectAt(id, &centre);
    }
    for (const int32_t id : unlisted) world->RemoveObject(id);
    for (const int32_t id : relaid) {
        const HeldObject object{objectTable->FindObject(id)};
        if (!object) continue;
        const auto *const footprint = FootprintNow(object.operator->());
        world->AddObjectRects(id, &RectsOf(footprint), object->GetCategory() - 1); // slot 36: its level, counted from 1
    }
}

// 0xd0fb30 (4617 B): a saved lot read from its segment through the persist system (slot 73: object, segment, type; 0 on
// success). The database itself (its bounds and levels, passed on to the partitions), the floors, elevations, visibility
// (or the older byte form, type 2), the bytes, the object listing (each object's cells gathered again), the pattern table,
// the object index, deck markers, awnings, the framework's layers, the rotations and the proxies (a proxy manager made for
// the load). A grid that is missing keeps the defaults (messages 0x6b4d075f, 0x6b4d0760, 0x8b4d0768, 0x8b4d076c for the
// floors, elevations and bytes); bytes of the wrong size are rebuilt around the roads. Floors without a pattern id get the
// empty pattern, the two layers are made consistent, and the pattern table is rebuilt from the names in use. Posting is
// off throughout.
bool cWorldDB::Load(void *segment, cITSLotInfo *lot)
{
    mPostMessages = false;
    MessageServer(); // looked up, unused
    mReposted = false;
    auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
    auto failed = [&](cIGZSerializable *object, uint32_t type) {
        return persist->ReadResourceFromSegment(object, segment, type, 0) != 0;
    };
    auto post = [](uint32_t id) {
        cRZMessage2Standard *const message = NewMessage(id);
        Post(message);
        ReleaseMessage(message);
    };
    cIWorldDB *const world = World();

    if (failed(world, 0)) {
        SetLevelsImpl(0, 0);
    } else if (mPartitions) {
        const int32_t levels = mMaxLevel - mMinLevel;
        mPartitions->SetLevels(mMinLevel, mMaxLevel);
        world->SetBounds(mMinX, mMinY, mMaxX, mMaxY);
        mPartitions->SetLevelCount(levels);
    }
    mPatternTable->mUses.clear();
    mPatternTable->mNames.clear();
    if (failed(mPatterns.Get(), 0)) {
        mPatterns->Fill(FloorPatternTile{});
        post(0x6b4d075f);
    }
    if (failed(mPatternsB.Get(), 0x5d01)) {
        mPatternsB->Fill(FloorPatternTile{});
        post(0x6b4d0760);
    }
    if (failed(mElevations.Get(), 1)) post(0x8b4d0768);
    if (failed(mVisibility.Get(), 0x15)) {
        // An older save: visibility one byte per tile (type 2), the same for every segment.
        const int32_t levels = GetLevelCount();
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        mVisibility->Resize(width, height, levels);
        WorldRef<ByteGrid> bytes;
        bytes.Assign(new ByteGrid());
        if (!failed(bytes.Get(), 2)) VisibilityFromBytes(bytes.Get());
    }
    bool resizeBytes = false;
    if (failed(mBytes.Get(), 3)) {
        post(0x8b4d076c);
    } else {
        resizeBytes = mBytes->mSizeX != GetWidth() || mBytes->mSizeY != GetHeight() || mBytes->mSizeZ != GetLevelCount();
    }
    if (!failed(mObjects.Get(), 0xc)) {
        // A negative id is an object's footprint: its cells are listed again.
        for (int32_t x = 0; x < mObjects->mSizeX; ++x)
            for (int32_t y = 0; y < mObjects->mSizeY; ++y)
                for (int32_t z = 0; z < mObjects->mSizeZ; ++z)
                    for (const int32_t id : mObjects->At(x, y, z))
                        if (id < 0) mObjectCells[-id].insert(WorldCell{x, y, z});
        mReposted = true;
    }
    failed(mPatternTable.Get(), 0xe); // a missing table is rebuilt below

    // Floors left without an id take the empty pattern (counted in the table under the tile's name).
    const WorldName empty = GetEmptyPatternName();
    {
        worlditer::TileBoxIterator tiles{};
        tiles.ConstructAllQuadrants(world);
        for (; !tiles.Done(); tiles.NextQuadrant()) {
            worlditer::TileCoordQuadrant coord{};
            tiles.GetQuadrant(&coord);
            const WorldTile tile{coord.x, coord.y, coord.level, static_cast<int8_t>(coord.quadrant), {}};
            if (GetPatternId(&tile) != 0xffff) continue;
            const WorldName name = GetFloorPatternName(&tile);
            UsePatternName(&name, &empty, coord.quadrant);
            SetPatternId(PatternId(&empty), &tile);
        }
    }
    {
        worlditer::TileBoxIterator tiles{};
        tiles.ConstructAllQuadrants(world);
        for (; !tiles.Done(); tiles.NextQuadrant()) {
            worlditer::TileCoordQuadrant coord{};
            tiles.GetQuadrant(&coord);
            const WorldTile tile{coord.x, coord.y, coord.level, static_cast<int8_t>(coord.quadrant), {}};
            if (GetPatternIdB(&tile) != 0xffff) continue;
            const WorldName name = GetFloorPatternNameB(&tile);
            UsePatternName(&name, &empty, coord.quadrant);
            SetPatternIdB(PatternId(&empty), &tile);
        }
    }
    mPartitions->Read(segment);
    mObjectIndex->Clear();
    failed(mObjectIndex.Get(), 0x10);
    if (failed(mDeckFoundations.Get(), 0x14)) {
        const int32_t levels = GetLevelCount() - 1;
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        Resize(mDeckFoundations.Get(), width, height, levels, DeckFoundationTile{{~0u, ~0u, ~0u, ~0u}});
    }
    if (failed(mAwnings.Get(), 0x1b)) {
        const int32_t levels = GetLevelCount();
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        mAwnings->Resize(width, height, levels);
        mAwnings->Fill(AwningTile{~0u, ~0u});
    }
    mTerrain->Load(segment, lot);
    mRoofs->Load(segment);
    mPools->Load(segment);
    mCurvedPools->Load(segment);
    if (lot && !As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo())->HasFlags(1)) {
        const int32_t lotId = lot->GetLotNumber();
        if (lotId != 0) {
            mTerrain->PaintLotTerrain(lot);
            MarkLotRoadSides(lotId);
        }
    }
    constexpr FloorRotationTile kNoRotation = 0x1111;
    if (failed(mRotations.Get(), 0x20)) mRotations->Fill(kNoRotation);
    if (failed(mRotationsB.Get(), 0x5d02)) mRotationsB->Fill(kNoRotation);
    cIGZCOM *const director = GZCOM();
    director->GetClassObject(0x8ce45d10u, 0x8ce45d17u, mProxies.Out());
    if (mProxies) {
        mProxies->Init();
        mProxies->Read(segment);
        mProxies->ApplyTo(world);
        mProxies->Shutdown();
        mProxies.Clear();
    }
    if (resizeBytes) {
        // Bytes of another size: emptied, then 1 over the box around the lot's road tiles (on the ground).
        const int32_t levels = GetLevelCount();
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        mBytes->Resize(width, height, levels);
        mBytes->Fill(0);
        const int32_t x0 = GetMinX(), y0 = GetMinY(), x1 = GetMaxX(), y1 = GetMaxY();
        int32_t minX = 0x7fffffff, minY = 0x7fffffff, maxX = -1, maxY = -1;
        for (int32_t x = x0; x <= x1; ++x)
            for (int32_t y = y0; y <= y1; ++y) {
                const int32_t roadTile[3] = {x, y, 0};
                if (!worldheights::TerrainTypeIsRoad(roadTile)) continue;
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        for (int32_t x = minX; x <= maxX; ++x)
            for (int32_t y = minY; y <= maxY; ++y) {
                const WorldTile tile{x, y, 0, 0, {}};
                SetByteTileImpl(1, &tile);
            }
    }
    // ORIGINAL-BUG: the lot is used here without the null check above; every caller passes one.
    auto *const base = As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo());
    if (base->HasFlags(kLotFromSegment) && base->HasFlags(0x100)) {
        cLotEdgeHelper helper(world, lot->GetLotNumber());
        helper.BuildEdgeTerrain();
        base->ClearFlags(0x100);
    }
    GetUnderlayPatternName(); // looked up, unused

    // The second layer made to match the first: under a floor, the underlay; with no floor, none.
    {
        worlditer::TileBoxIterator tiles{};
        tiles.ConstructAllQuadrants(world);
        for (; !tiles.Done(); tiles.NextQuadrant()) {
            worlditer::TileCoordQuadrant coord{};
            tiles.GetQuadrant(&coord);
            const WorldTile tile{coord.x, coord.y, coord.level, static_cast<int8_t>(coord.quadrant), {}};
            const WorldName first = GetFloorPatternName(&tile);
            const WorldName second = GetFloorPatternNameB(&tile);
            if (!SameName(first.text, GetEmptyPatternName().text) && SameName(second.text, GetEmptyPatternName().text)) {
                const WorldName underlay = GetUnderlayPatternName();
                SetPatternByNameImplB(&underlay, &tile);
            } else if (SameName(first.text, GetEmptyPatternName().text) &&
                       !SameName(second.text, GetEmptyPatternName().text)) {
                const WorldName none = GetEmptyPatternName();
                SetPatternByNameImplB(&none, &tile);
            }
        }
    }

    // The pattern table rebuilt from the names in use (ids kept from the loaded table), one use per tile quadrant.
    WorldRef<PatternTable> table;
    table.Assign(new cStringMap());
    table->mAllowZeroId = 0;
    table->mTableKey = 1;
    {
        worlditer::TileBoxIterator tiles{};
        tiles.ConstructAllQuadrants(world);
        for (; !tiles.Done(); tiles.NextQuadrant()) {
            worlditer::TileCoordQuadrant coord{};
            tiles.GetQuadrant(&coord);
            const WorldTile tile{coord.x, coord.y, coord.level, static_cast<int8_t>(coord.quadrant), {}};
            const WorldName names[2] = {GetFloorPatternName(&tile), GetFloorPatternNameB(&tile)};
            for (const WorldName &name : names) {
                if (SameName(name.text, GetEmptyPatternName().text)) continue;
                const uint16_t id = mPatternTable->IdOf(name.text);
                if (!name.text) continue;
                const auto found = table->mUses.find(name.text);
                if (found != table->mUses.end()) {
                    ++found->second.count;
                } else {
                    PatternUse &use = table->mUses[name.text];
                    use.id = id;
                    use.count = 1;
                    table->mNames[id] = name.text;
                }
            }
        }
    }
    mPatternTable.Assign(table.Get());
    if (mOutsideSupport) mOutsideSupport->Clear();
    mPostMessages = true;
    return true;
}

namespace {

// `value` rounded to a whole number of `step`s (round to nearest even, matching the game's 1.5 * 2^23 bias):
// WorldDB_Run randomises mLevelHeight (step) with DrawFloat() including 0/-0/huge values where std::nearbyint/lrint differ.
float SnapToStep(float value, float step)
{
    const float biased = value / step + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &biased, sizeof bits);
    return static_cast<float>(static_cast<int32_t>(bits + 0xb4c00000u)) * step;
}

// 0xd155b0 / 0xd165f0 / 0xd16d20: a new lot's floor heights from the neighbourhood terrain under it. Every vertex of
// the lot gets the terrain height (relative to the lot's elevation) on level 0 and that plus a wall height per level
// above; inner vertices are snapped to the level height, the lot's edge keeps the terrain's own height.
class LotHeights {
public:
    explicit LotHeights(cIWorldDB *world)
    {
        mWorld.Assign(world);
        mLevelHeight = world->GetLevelHeight();
        mMinLevel = world->GetMinLevel();
        mMaxLevel = world->GetMaxLevel();
        mMinX = world->GetMinX();
        mEndX = world->GetMaxX() + 1;
        mMinY = world->GetMinY();
        mEndY = world->GetMaxY() + 1;
    }

    void Apply(int32_t lotId)
    {
        cITSGlobals *const globals = TSGlobals();
        cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
        cITSNHoodTerrain *const terrain = globals->GetNeighborhoodTerrain();
        const float cellSize = neighborhood->GetTerrainCellSize();
        WorldRef<cITSLotInfo> lot;
        lot.Assign(static_cast<cITSLotInfo *>(neighborhood->GetLot(lotId)));
        if (!lot) return;
        auto *const base = As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo());
        int32_t originX = 0, originY = 0;
        lot->GetOrigin(&originX, &originY);
        int32_t width = 0, depth = 0;
        base->GetSize(&width, &depth); // asked, unused
        const float elevation = lot->GetElevation();
        // The origin is in terrain cells, read as unsigned.
        const float baseX = static_cast<float>(static_cast<uint32_t>(originX)) * cellSize;
        const float baseY = static_cast<float>(static_cast<uint32_t>(originY)) * cellSize;
        const float wallHeight = mWorld->GetWallHeight();
        const float tileSize = mWorld->GetTileSize();
        for (int32_t y = mMinY; y <= mEndY; ++y) {
            const float terrainY = static_cast<float>(y) * tileSize + baseY;
            for (int32_t x = mMinX; x <= mEndX; ++x) {
                const float terrainHeight = terrain->GetInterpolatedHeight(static_cast<float>(x) * tileSize + baseX, terrainY);
                // The difference taken on the x87 stack, then stored as a float.
                const float ground = static_cast<float>(static_cast<double>(terrainHeight) - elevation);
                Set(WorldTile{x, y, 0, 0, {}}, ground);
                for (int32_t level = 1; level <= mMaxLevel; ++level)
                    Set(WorldTile{x, y, level, 0, {}}, static_cast<float>(level) * wallHeight + ground);
            }
        }
    }

private:
    void Set(const WorldTile &tile, float height)
    {
        const bool inner = tile.x != mMinX && tile.x != mEndX && tile.y != mMinY && tile.y != mEndY;
        mWorld->SetFloorElevationQuiet(inner ? SnapToStep(height, mLevelHeight) : height, &tile);
    }

    WorldRef<cIWorldDB> mWorld;
    int32_t mMinX = 0, mMinY = 0, mEndX = 0, mEndY = 0; // the vertex rectangle, ends inclusive
    int32_t mMinLevel = 0, mMaxLevel = 0;               // mMinLevel asked, unused
    float mLevelHeight = 0.0f;
};

// 0x108ade8: the 10-tile cross-section of a straight road (sidewalk, gap, sidelines, asphalt, whitelines x2, asphalt,
// sidelines, gap, sidewalk).
constexpr RoadStripTile kDefaultRoadStrip[10] = {
    {5, 0}, {0, 0}, {2, 3}, {1, 0}, {3, 3}, {3, 1}, {1, 0}, {2, 1}, {0, 0}, {5, 0},
};

// 0xebb940 / 0xebb950: step along each side 0..3.
constexpr int32_t kSideAlongX[4] = {0, 1, 0, -1};
constexpr int32_t kSideAlongY[4] = {1, 0, -1, 0};
// 0xebb960 / 0xebb970: step inward from each side 0..3.
constexpr int32_t kSideInwardX[4] = {1, 0, -1, 0};
constexpr int32_t kSideInwardY[4] = {0, -1, 0, 1};

// 0x1f1f70: vector of counted occupant pointers backed by GZServiceAllocator, releasing each element on destruction.
struct ScopedOccupantList {
    std::vector<cIGZUnknown *, GZServiceAllocator<cIGZUnknown *>> items;
    ~ScopedOccupantList()
    {
        for (cIGZUnknown *item : items) {
            if (item) item->Release();
        }
    }
};

} // namespace

LotEdges::LotEdges(int32_t lotId)
{
    cITSGlobals *const globals = TSGlobals();
    mCatalog.Assign(globals->GetCatalog());
    mNeighborhood.Assign(globals->GetNeighborhood());
    mObjectQuery.Assign(static_cast<cIGZUnknown *>(globals->GetOccupantManager()));
    mNeighborhoodWidth = mNeighborhood->GetWidth();
    mNeighborhoodHeight = mNeighborhood->GetHeight();
    mEuropean = SameName(mNeighborhood->GetNameText(), "european");
    mWorld.Assign(worldsvc::CachedWorldDB());
    mWorldMaxX = mWorld->GetMaxX();
    mWorldMaxY = mWorld->GetMaxY();
    mLot.Assign(static_cast<cITSLotInfo *>(mNeighborhood->GetLot(lotId)));
    mLot->GetBounds(mBounds);
    mRotation = mLot->GetRelativeRotation();
}

LotEdges::~LotEdges() = default;

void LotEdges::MarkRoadSides()
{
    mVisited.clear();
    mVisited.resize(static_cast<size_t>((mBounds[3] - mBounds[1]) * (mBounds[2] - mBounds[0])), false);
    auto *const base = As<ifaces::cITSBaseLotInfo>(mLot->GetBaseLotInfo());
    for (int32_t side = 0; side < 4; ++side)
        if (base->HasRoadOnSide(side)) MarkRoadSide(side);
}

// 0xd16a90
void LotEdges::MarkRoadSide(int32_t side)
{
    WorldCell worldStart{0, 0, 0};
    const int32_t boundsWidth = mBounds[2] - mBounds[0];
    const int32_t rotatedSide = (static_cast<int32_t>(mRotation) + side) % 4;
    int32_t nhoodStartX = 0, nhoodStartY = 0, length = 0;
    GetNeighborhoodSideStart(rotatedSide, &nhoodStartX, &nhoodStartY, &length);
    GetWorldSideStart(side, &worldStart.x, &worldStart.y);

    bool connections[4] = {};
    bool isIntersection = false;
    for (int32_t i = 0; i < length; ++i) {
        const int32_t nx = kSideAlongX[rotatedSide] * i + nhoodStartX;
        const int32_t ny = kSideAlongY[rotatedSide] * i + nhoodStartY;
        const size_t bitIdx = static_cast<size_t>((ny - mBounds[1]) * boundsWidth + (nx - mBounds[0]));
        if (mVisited[bitIdx]) {
            worldStart.x += kSideAlongX[side] * 10;
            worldStart.y += kSideAlongY[side] * 10;
            continue;
        }
        mVisited[bitIdx] = true;

        int32_t rect[4] = {nx, ny, nx + 1, ny + 1};
        ScopedOccupantList occupants;
        As<ifaces::cITSNHoodOccupantManager>(mObjectQuery.Get())->FindOccupantsInRect(rect, 2, &occupants.items);
        if (occupants.items.size() == 1)
            ReadRoadConnections(occupants.items[0], rotatedSide, connections, &isIntersection);
        // ORIGINAL-BUG: in 0xd16c17 isIntersection is not reset per iteration (and starts uninitialised on the stack),
        // so if occupants.items.size() != 1 (or QI fails) it carries over the previous iteration's value (false on i==0 here).
        for (int32_t row = 0; row < 10; ++row) {
            RoadStripTile strip[10];
            const RoadStripTile *activeStrip = kDefaultRoadStrip;
            if (isIntersection) {
                FillOuterStrip(strip, row, connections);
                FillMiddleStrip(strip, row, connections);
                FillInnerStrip(strip, row, connections);
                activeStrip = strip;
            }
            ApplyRoadStrip(activeStrip, 10, &worldStart, kSideInwardX[side], kSideInwardY[side], side);
            worldStart.x += kSideAlongX[side];
            worldStart.y += kSideAlongY[side];
        }
    }
}

// 0xd15ea0
void LotEdges::GetNeighborhoodSideStart(int32_t rotatedSide, int32_t *outX, int32_t *outY, int32_t *outLength) const
{
    switch (rotatedSide) {
    case 0:
        *outX = mBounds[0];
        *outY = mBounds[1];
        *outLength = mBounds[3] - mBounds[1];
        break;
    case 1:
        *outX = mBounds[0];
        *outY = mBounds[3] - 1;
        *outLength = mBounds[2] - mBounds[0];
        break;
    case 2:
        *outX = mBounds[2] - 1;
        *outY = mBounds[3] - 1;
        *outLength = mBounds[3] - mBounds[1];
        break;
    case 3:
        *outX = mBounds[2] - 1;
        *outY = mBounds[1];
        *outLength = mBounds[2] - mBounds[0];
        break;
    default: break;
    }
}

// 0xd16570
void LotEdges::GetWorldSideStart(int32_t side, int32_t *outX, int32_t *outY) const
{
    switch (side) {
    case 0:
        *outX = 0;
        *outY = 0;
        break;
    case 1:
        *outX = 0;
        *outY = mWorldMaxY;
        break;
    case 2:
        *outX = mWorldMaxX;
        *outY = mWorldMaxY;
        break;
    case 3:
        *outX = mWorldMaxX;
        *outY = 0;
        break;
    default: break;
    }
}

// 0xd15790
void LotEdges::ReadRoadConnections(cIGZUnknown *occupant, int32_t rotatedSide, bool *outConnections,
                                   bool *outIsIntersection)
{
    constexpr int32_t kOrder[4] = {3, 2, 1, 0};
    constexpr uint32_t kRoadOccupantIid = 0xabd4c3f4u;
    void *roadPtr = nullptr;
    if (occupant->QueryInterface(kRoadOccupantIid, &roadPtr)) {
        auto *const road = As<ifaces::cITSNHoodRoadOccupant>(roadPtr);
        for (int32_t i = 0; i < 4; ++i) {
            const uint32_t dir = static_cast<uint32_t>((kOrder[i] + rotatedSide) % 4);
            outConnections[i] = road->HasRoadConnection(dir);
        }
        *outIsIntersection = !((!outConnections[0] && !outConnections[2]) || (!outConnections[1] && !outConnections[3]));
    }
    if (roadPtr) static_cast<cIGZUnknown *>(roadPtr)->Release();
}

// 0xd158c0: fills strip[0..2] (inner curb/sidewalk edge).
void LotEdges::FillInnerStrip(RoadStripTile *strip, int32_t row, const bool *conn) const
{
    const bool along = row < 5 ? conn[0] : conn[2];
    switch (row) {
    case 0:
    case 9:
        strip[0] = {5, 0};
        strip[1] = {5, 0};
        strip[2] = {along ? 6 : 5, along ? 3 : 0};
        break;
    case 1:
    case 8:
        strip[0] = {5, 0};
        strip[1] = {0, 0};
        strip[2] = {along ? 2 : 0, along ? 3 : 0};
        break;
    case 2: {
        const int32_t a = conn[3] ? 2 : 0;
        strip[0] = {conn[3] ? 6 : 5, a};
        strip[1] = {a, a};
        if (along) strip[2] = {conn[3] ? 7 : 2, conn[3] ? 2 : 3};
        else if (conn[3]) strip[2] = {2, 2};
        else strip[2] = {8, 1};
        break;
    }
    case 7: {
        const int32_t a = conn[3] ? 2 : 0;
        strip[0] = {conn[3] ? 6 : 5, 0};
        strip[1] = {a, 0};
        if (along) strip[2] = {conn[3] ? 7 : 2, 3};
        else if (conn[3]) strip[2] = {2, 0};
        else strip[2] = {8, 2};
        break;
    }
    default:
        if (conn[3]) {
            strip[0] = {4, 0};
            strip[1] = {1, 0};
            strip[2] = {1, 0};
        } else {
            strip[0] = {5, 0};
            strip[1] = {0, 0};
            strip[2] = {2, 3};
        }
        break;
    }
}

// 0xd15b10: fills strip[3..6] (middle road lanes).
void LotEdges::FillMiddleStrip(RoadStripTile *strip, int32_t row, const bool *conn) const
{
    const bool along = row < 5 ? conn[0] : conn[2];
    int32_t kind = 1;
    int32_t rot = 0;
    switch (row) {
    case 0:
    case 9:
        kind = along ? 4 : 5;
        rot = along ? 1 : 0;
        break;
    case 1:
    case 8:
        kind = along ? 1 : 0;
        rot = 0;
        break;
    case 2:
    case 7:
        if (along) {
            kind = 1;
            rot = 0;
        } else {
            kind = 2;
            rot = row == 2 ? 2 : 0;
        }
        break;
    default:
        kind = 1;
        rot = 0;
        break;
    }
    for (int32_t i = 3; i <= 6; ++i) strip[i] = {kind, rot};
}

// 0xd15c60: fills strip[7..9] (outer curb/sidewalk edge).
void LotEdges::FillOuterStrip(RoadStripTile *strip, int32_t row, const bool *conn) const
{
    const bool along = row < 5 ? conn[0] : conn[2];
    switch (row) {
    case 0:
    case 9:
        strip[9] = {5, 0};
        strip[8] = {5, 0};
        strip[7] = {along ? 6 : 5, along ? 1 : 0};
        break;
    case 1:
    case 8:
        strip[9] = {5, 0};
        strip[8] = {0, 0};
        strip[7] = {along ? 2 : 0, along ? 1 : 0};
        break;
    case 2: {
        const int32_t a = conn[1] ? 2 : 0;
        strip[9] = {conn[1] ? 6 : 5, a};
        strip[8] = {a, a};
        if (along) strip[7] = {conn[1] ? 7 : 2, 1};
        else if (conn[1]) strip[7] = {2, 2};
        else strip[7] = {8, 0};
        break;
    }
    case 7: {
        const int32_t a = conn[1] ? 2 : 0;
        strip[9] = {conn[1] ? 6 : 5, 0};
        strip[8] = {a, 0};
        if (along) strip[7] = {conn[1] ? 7 : 2, conn[1] ? 0 : 1};
        else if (conn[1]) strip[7] = {2, 0};
        else strip[7] = {8, 3};
        break;
    }
    default:
        if (conn[1]) {
            strip[9] = {4, 0};
            strip[8] = {1, 0};
            strip[7] = {1, 0};
        } else {
            strip[9] = {5, 0};
            strip[8] = {0, 0};
            strip[7] = {2, 1};
        }
        break;
    }
}

// 0xd169a0
void LotEdges::ApplyRoadStrip(const RoadStripTile *strip, int32_t count, const WorldCell *start, int32_t stepX,
                              int32_t stepY, int32_t side)
{
    const WorldName empty = mWorld->GetEmptyPatternName();
    WorldTile tile{start->x, start->y, start->level, 0xf, {}};
    for (int32_t i = 0; i < count; ++i) {
        if (mWorld->IsInside(&tile)) {
            mWorld->SetFloorPatternQuiet(&empty, &tile);
            if (strip[i].kind != 0) {
                const uint32_t rot = static_cast<uint32_t>((strip[i].rot + side + 2) % 4);
                const WorldName pat{RoadPatternName(strip[i].kind, rot)};
                mWorld->SetFloorPatternQuiet(&pat, &tile);
            }
            mWorld->SetByteTile(1, &tile);
        }
        tile.x += stepX;
        tile.y += stepY;
    }
}

// 0xd15f60
const char *LotEdges::RoadPatternName(int32_t kind, uint32_t rotation)
{
    if (cIPatternProduct *const cached = mRoadProducts[kind][rotation]) return cached->PatternName();

    static constexpr const char *kDirs[4] = {"00", "01", "02", "03"};
    cRZString name;
    switch (kind) {
    case 1: name.mString = "road_asphalt"; break;
    case 2: name.mString = std::string("road_sidelines_") + kDirs[rotation]; break;
    case 3: name.mString = std::string("road_whitelines_") + kDirs[rotation]; break;
    case 4:
        name.mString = "road_crosswalk_";
        if (mEuropean) name.mString += "european_";
        name.mString += kDirs[rotation & 1u];
        break;
    case 5: name.mString = "sidewalk"; break;
    case 6:
        name.mString = "road_crosswalkend_";
        if (mEuropean) name.mString += "european_";
        name.mString += kDirs[rotation];
        break;
    case 7: name.mString = std::string("road_corner_") + kDirs[rotation]; break;
    case 8: name.mString = std::string("road_incorner_") + kDirs[rotation]; break;
    default: break;
    }
    auto *const product = static_cast<cIPatternProduct *>(mCatalog->FindPattern(1, name.ToChar(), true));
    mRoadProducts[kind][rotation] = product;
    return product ? product->PatternName() : nullptr;
}

namespace {

// 0xd13a60: the road sides of lot `lotId` marked out.
void __stdcall MarkLotRoadSides(int32_t lotId)
{
    LotEdges edges{lotId};
    edges.MarkRoadSides();
}

// 0xd15190 / 0xd16850 / 0xd16da0 / 0xd16e70 / 0xd16cd0 / 0xd15750: a new lot's level-0 heights smoothed. Vertices on the
// lot's edge or next to a road tile stay put; every other vertex is replaced, eight times over, by the Gaussian-weighted
// mean of the 5 x 5 vertices around it, snapped to the level height.
class Smoothing {
public:
    explicit Smoothing(cIWorldDB *world)
    {
        mWorld.Assign(world);
        mLevelHeight = world->GetLevelHeight();
        mWidth = world->GetWidth();
        mHeight = world->GetHeight();
        mMaxTileX = mWidth - 1;
        mMaxTileY = mHeight - 1;
        mStride = mWidth + 1;
        MarkFixed();
    }

    void Run()
    {
        constexpr int32_t kPasses = 8;
        constexpr int32_t kRadius = 2;
        float kernel[9]; // exp(-(dx^2 + dy^2) / 2) for dx, dy in 0..2, indexed dx + 3 * dy
        for (int32_t dy = 0; dy < 3; ++dy)
            for (int32_t dx = 0; dx < 3; ++dx) {
                const float n = static_cast<float>(dx * dx + dy * dy);
                kernel[dy * 3 + dx] = static_cast<float>(std::exp(static_cast<double>(n * -1.0f * 0.5f)));
            }
        for (int32_t pass = 0; pass < kPasses; ++pass)
            for (int32_t y = 0; y <= mHeight; ++y)
                for (int32_t x = 0; x <= mWidth; ++x)
                    if (!mFixed[static_cast<size_t>(mStride * y + x)]) Blur(x, y, kernel, kRadius);
    }

private:
    // 0xd16850: the vertices on the edge, and those whose surrounding tiles include a road.
    void MarkFixed()
    {
        mFixed.clear();
        mFixed.resize(static_cast<size_t>((mHeight + 1) * (mWidth + 1)), false);
        for (int32_t y = 0; y <= mHeight; ++y)
            for (int32_t x = 0; x <= mWidth; ++x)
                if (x == 0 || y == 0 || x == mWidth || y == mHeight || TouchesRoad(x, y))
                    mFixed[static_cast<size_t>(mStride * y + x)] = true;
    }

    // Whether one of the (up to four) tiles that share vertex (x, y) is a road.
    bool TouchesRoad(int32_t x, int32_t y) const
    {
        int32_t x0 = x - 1, y0 = y - 1, x1 = x, y1 = y;
        ClampToTiles(x0, y0);
        ClampToTiles(x1, y1);
        for (int32_t ty = y0; ty <= y1; ++ty)
            for (int32_t tx = x0; tx <= x1; ++tx) {
                const int32_t tile[3] = {tx, ty, 0};
                if (worldheights::TerrainTypeIsRoad(tile)) return true;
            }
        return false;
    }

    // 0xd15750
    void ClampToTiles(int32_t &x, int32_t &y) const
    {
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x > mMaxTileX) x = mMaxTileX;
        if (y > mMaxTileY) y = mMaxTileY;
    }

    // 0xd16e70: vertex (x, y) set to the weighted mean of the vertices within `radius` (clamped to the lot).
    void Blur(int32_t x, int32_t y, const float *kernel, int32_t radius)
    {
        const int32_t x0 = ClampToVertices(x - radius, mWidth), x1 = ClampToVertices(x + radius, mWidth);
        const int32_t y0 = ClampToVertices(y - radius, mHeight), y1 = ClampToVertices(y + radius, mHeight);
        float weights = 0.0f;
        float sum = 0.0f;
        for (int32_t vy = y0; vy <= y1; ++vy)
            for (int32_t vx = x0; vx <= x1; ++vx) {
                const float weight = kernel[std::abs(vx - x) + 3 * std::abs(vy - y)];
                const float height = mWorld->GetGroundElevation(vx, vy);
                weights += weight;
                // Accumulated on the x87 stack (double precision), stored as a float.
                sum = static_cast<float>(static_cast<double>(height) * weight + sum);
            }
        const WorldTile tile{x, y, 0, 0, {}};
        mWorld->SetFloorElevationQuiet(SnapToStep(sum / weights, mLevelHeight), &tile); // 0xd16cd0
    }

    static int32_t ClampToVertices(int32_t v, int32_t limit) { return v < 0 ? 0 : std::min(v, limit); }

    WorldRef<cIWorldDB> mWorld;
    int32_t mWidth = 0, mHeight = 0;       // in tiles; the vertices run 0..mWidth, 0..mHeight
    int32_t mMaxTileX = 0, mMaxTileY = 0;  // the last tile each way
    int32_t mStride = 0;                   // vertices per row
    std::vector<bool> mFixed;              // per vertex
    float mLevelHeight = 0.0f;
};

} // namespace

// 0xd0ef80 (1689 B): a new lot. The grids are emptied (patterns none, rotations 0x1111, objects none, bytes 0), the bytes
// read from the lot's segment (type 3) when there is one, turned by the lot's `rotation` (quarter turns); the floor
// heights come from the neighbourhood terrain (LotHeights), the road sides are marked (0xd13a60) and the ground smoothed;
// visibility all on, the object index emptied, deck markers and awnings all -1 (resized to the lot); the terrain made from
// the segment (lots flagged 0x80) or from the neighbourhood terrain, the layers and partitions emptied, and for a flagged
// lot the 0x81e800 helper run. Posting is off throughout.
bool cWorldDB::Create(int32_t lotId, void *segment, uint32_t rotation)
{
    mPostMessages = false;
    MessageServer(); // looked up, unused
    mReposted = false;
    SetLevelsImpl(0, 0);
    mPatternTable->mUses.clear();
    mPatternTable->mNames.clear();
    mPatterns->Fill(FloorPatternTile{});
    constexpr FloorRotationTile kNoRotation = 0x1111;
    mRotations->Fill(kNoRotation);
    mPatternsB->Fill(FloorPatternTile{});
    mRotationsB->Fill(kNoRotation);
    for (ObjectList &objects : mObjects->mData) objects.clear();
    mReposted = true; // cleared above, set again here: DoMessage's 0xad repost does not follow a Create
    mBytes->Fill(0);
    const int32_t lotSizeX = mObjects->mSizeX, lotSizeY = mObjects->mSizeY, lotSizeZ = mObjects->mSizeZ;
    if (segment) {
        auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
        WorldRef<ByteGrid> bytes;
        bytes.Assign(mBytes.Get());
        if (rotation != 0) {
            bytes.Assign(new ByteGrid()); // read aside, then turned into mBytes
            bytes->Fill(0);
        }
        const bool failed = persist->ReadResourceFromSegment(static_cast<cIGZSerializable *>(bytes.Get()), segment, 3, 0) != 0; // 0 on success
        if (!failed && rotation == 0 && (bytes->mSizeX != lotSizeX || bytes->mSizeY != lotSizeY)) {
            bytes->Resize(lotSizeX, lotSizeY, lotSizeZ);
        } else if (rotation != 0) {
            // ORIGINAL-BUG: a rotation above 3 reuses the previous tile's (or an uninitialised) destination; ours writes
            // nothing, leaving mBytes unchanged. Only 1-3 reach here in game. The destination is bounded in x and y only
            // (the levels are the lot's).
            const int32_t sizeX = bytes->mSizeX, sizeY = bytes->mSizeY, sizeZ = bytes->mSizeZ;
            for (int32_t z = 0; z < sizeZ; ++z)
                for (int32_t x = 0; x < sizeX; ++x)
                    for (int32_t y = 0; y < sizeY; ++y) {
                        int32_t toX = x, toY = y;
                        switch (rotation) {
                        case 1: toX = y; toY = sizeX - 1 - x; break;
                        case 2: toX = sizeX - 1 - x; toY = sizeY - 1 - y; break;
                        case 3: toX = sizeY - 1 - y; toY = x; break;
                        default: continue;
                        }
                        const uint8_t value = bytes->At(x, y, z);
                        if (static_cast<uint32_t>(toX) < static_cast<uint32_t>(lotSizeX) &&
                            static_cast<uint32_t>(toY) < static_cast<uint32_t>(lotSizeY))
                            mBytes->At(toX, toY, z) = value;
                    }
        }
    }
    cIWorldDB *const world = World();
    {
        LotHeights heights{world};
        heights.Apply(lotId);
        MarkLotRoadSides(lotId);
        Smoothing smoothing{world};
        smoothing.Run();
    }
    mVisibility->Fill(FloorVisibilityTile{{1, 1, 1, 1}});
    mObjectIndex->Clear();
    {
        const int32_t levels = GetLevelCount() - 1;
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        Resize(mDeckFoundations.Get(), width, height, levels);
        mDeckFoundations->Fill(DeckFoundationTile{{~0u, ~0u, ~0u, ~0u}});
    }
    {
        const int32_t levels = GetLevelCount();
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        mAwnings->Resize(width, height, levels);
        mAwnings->Fill(AwningTile{~0u, ~0u});
    }
    auto *const lot = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->GetLot(lotId)); // not released
    // ORIGINAL-BUG: the lot is used unchecked; a lot id the neighbourhood doesn't have crashes here. Every caller passes
    // one it has.
    auto *const base = As<ifaces::cITSBaseLotInfo>(lot->GetBaseLotInfo());
    if (base->HasFlags(kLotFromSegment)) mTerrain->CreateFromSegment(lotId, segment);
    else mTerrain->CreateForLot(lotId, segment);
    mRoofs->Reset();
    mPools->Reset();
    mCurvedPools->Reset();
    mPartitions->Reset();
    if (base->HasFlags(kLotFromSegment)) {
        cLotEdgeHelper helper(world, lotId);
        helper.BuildEdgeTerrain();
    }
    mPostMessages = true;
    return true;
}

// 0xd138b0: posting stopped, then shut down and initialised again.
bool cWorldDB::Reset()
{
    mPostMessages = false;
    Shutdown();
    Init();
    return true;
}

// 0xd0eea0 (140 B): when the lot has flag 0x80 (segment-based lot), runs cLotEdgeHelper::PlaceEdgeObjects (0x81ea20).
void cWorldDB::PlaceLotEdgeObjects(uint32_t lotId)
{
    if (!LotFlagged(static_cast<int32_t>(lotId), kLotFromSegment)) return;
    cLotEdgeHelper helper(this, static_cast<int32_t>(lotId));
    helper.PlaceEdgeObjects();
}

// ---- floors ----

namespace {
template <class T> T &CellOf(const cWorldDB *world, c3DArray<T> *grid, const WorldTile *tile)
{
    return grid->At(tile->x - world->mMinX, tile->y - world->mMinY, tile->level - world->mMinLevel);
}
} // namespace

// 0xd137b0 (246 B): an older save's visibility (one byte per tile) spread to the four segments, over the lot's tiles.
void cWorldDB::VisibilityFromBytes(ByteGrid *bytes)
{
    worlditer::TileBoxIterator tiles{};
    tiles.ConstructAll(World());
    for (; !tiles.Done(); tiles.Next()) {
        worlditer::TileCoord coord{};
        tiles.Get(&coord);
        const WorldTile tile{coord.x, coord.y, coord.level, 0, {}};
        const uint8_t visible = CellOf(this, bytes, &tile) != 0;
        CellOf(this, mVisibility.Get(), &tile) = FloorVisibilityTile{{visible, visible, visible, visible}};
    }
}

// 0xd12c70 (378 B): nothing for the same name; else 0x2b4cf327 (with the change) posted, the pattern set, 0xec2a657e posted.
void cWorldDB::SetFloorPattern(const WorldName *name, const WorldTile *tile)
{
    if (SameName(name->text, GetFloorPatternName(tile).text)) return;
    cRZMessage2Standard *message = nullptr;
    if (mPostMessages) {
        message = NewMessage(0x2b4cf327);
        PostWithRecord(message, new cFloorPatternChange(name->text, *tile));
    }
    SetPatternByNameImpl(name, tile);
    if (mPostMessages) {
        As<ifaces::cIGZMessage2Standard>(message)->SetType(0xec2a657eu);
        Post(message);
    }
    ReleaseMessage(message);
}

// 0xd12630 (378 B): the same for the second layer (0xd4c00c9b, 0xf4c00cd3).
void cWorldDB::SetFloorPatternB(const WorldName *name, const WorldTile *tile)
{
    if (SameName(name->text, GetFloorPatternNameB(tile).text)) return;
    cRZMessage2Standard *message = nullptr;
    if (mPostMessages) {
        message = NewMessage(0xd4c00c9b);
        PostWithRecord(message, new cFloorPatternChange(name->text, *tile));
    }
    SetPatternByNameImplB(name, tile);
    if (mPostMessages) {
        As<ifaces::cIGZMessage2Standard>(message)->SetType(0xf4c00cd3u);
        Post(message);
    }
    ReleaseMessage(message);
}

namespace {
// The rotation of the masked segments set (the value not masked: it may spill into the next nibbles, as in the original).
void SetRotation(uint16_t &cell, uint32_t rotation, int8_t segments)
{
    uint32_t value = cell;
    for (int i = 0; i < 4; ++i) {
        if (segments & (1 << i)) value = (value & kRotationKeep[i]) | (rotation << (4 * i));
    }
    cell = static_cast<uint16_t>(value);
}
// The masked segments' rotation: 1 when they differ, else theirs (1 for 0).
uint32_t RotationOf(uint16_t cell, int8_t segments)
{
    uint16_t found = 0;
    for (int i = 0; i < 4; ++i) {
        if (!(segments & (1 << i))) continue;
        const uint16_t value = static_cast<uint16_t>((static_cast<uint32_t>(~kRotationKeep[i] & 0xffff) & cell) >> (4 * i) & 0xf);
        if (found && found != value) return 1;
        found = value;
    }
    return found ? found : 1;
}
} // namespace

// 0xd12e80 (206 B)
void cWorldDB::SetFloorRotation(const uint16_t *rotation, const WorldTile *tile)
{
    const uint16_t value = *rotation;
    if (value == static_cast<uint16_t>(GetFloorRotation(tile))) return;
    SetRotation(CellOf(this, mRotations.Get(), tile), value, tile->segments);
}

// 0xd12830 (209 B)
void cWorldDB::SetFloorRotationB(const uint16_t *rotation, const WorldTile *tile)
{
    const uint16_t value = *rotation;
    if (value == static_cast<uint16_t>(GetFloorRotationB(tile))) return;
    SetRotation(CellOf(this, mRotationsB.Get(), tile), value, tile->segments);
}

// 0xd0ef50: the pattern set on a tile of the lot, without messages.
void cWorldDB::SetFloorPatternQuiet(const WorldName *name, const WorldTile *tile)
{
    if (IsInside(tile)) SetPatternByNameImpl(name, tile);
}

// 0xd12df0 (124 B): the name's uses counted (the old one's dropped) and its id stored in the masked segments.
void cWorldDB::SetPatternByNameImpl(const WorldName *name, const WorldTile *tile)
{
    if (SameName(name->text, GetFloorPatternName(tile).text)) return;
    const WorldName old = GetFloorPatternName(tile);
    UsePatternName(&old, name, static_cast<uint8_t>(tile->segments));
    SetPatternId(PatternId(name), tile);
}

// 0xd127b0 (124 B): the same for the second layer.
void cWorldDB::SetPatternByNameImplB(const WorldName *name, const WorldTile *tile)
{
    if (SameName(name->text, GetFloorPatternNameB(tile).text)) return;
    const WorldName old = GetFloorPatternNameB(tile);
    UsePatternName(&old, name, static_cast<uint8_t>(tile->segments));
    SetPatternIdB(PatternId(name), tile);
}

// 0xd12e70: jmp 0xd12df0.
void cWorldDB::SetPatternByName(const WorldName *name, const WorldTile *tile) { SetPatternByNameImpl(name, tile); }

// 0xd138d0 (390 B): once per masked segment, the new name counted (a new one gets the table's next id, slot 9) and the old
// one's count dropped (at zero it leaves both maps).
void cWorldDB::UsePatternName(const WorldName *oldName, const WorldName *newName, uint8_t segments)
{
    int32_t count = (segments & 1) + ((segments >> 1) & 1) + ((segments >> 2) & 1) + ((segments >> 3) & 1);
    for (; count > 0; --count) {
        if (const char *const text = newName->text) {
            PatternTable *const table = mPatternTable.Get();
            const auto found = table->mUses.find(text);
            if (found != table->mUses.end()) {
                ++found->second.count;
            } else {
                const uint16_t id = table->NextId();
                table->mUses[text].id = id;
                table->mUses[text].count = 1;
                table->mNames[id] = text;
            }
        }
        if (const char *const text = oldName->text) {
            PatternTable *const table = mPatternTable.Get();
            const auto found = table->mUses.find(text);
            if (found != table->mUses.end() && --found->second.count == 0) {
                const uint16_t id = found->second.id;
                // The original erases mNames' head when the id is missing (never: the maps are kept in step).
                const auto name = table->mNames.find(id);
                table->mUses.erase(found);
                if (name != table->mNames.end()) table->mNames.erase(name);
            }
        }
    }
}

// 0xd0df10: the table's name for the id (slot 8).
WorldName cWorldDB::PatternName(uint16_t id)
{
    return WorldName{mPatternTable->NameOf(&id)}; // slot 8 takes the id by address
}

// 0xd0e1d0: the table's id for the name (slot 7), 0 for none.
uint16_t cWorldDB::PatternId(const WorldName *name)
{
    const uint16_t id = mPatternTable->IdOf(name->text);
    return id == 0xffff ? 0 : id;
}

// Primary slots 13 / 17 (0xd12f50, 0xd12910): the id stored in the masked segments.
void cWorldDB::SetPatternId(uint16_t id, const WorldTile *tile)
{
    FloorPatternTile &cell = CellOf(this, mPatterns.Get(), tile);
    for (int i = 0; i < 4; ++i)
        if (tile->segments & (1 << i)) cell.segment[i] = id;
}
void cWorldDB::SetPatternIdB(uint16_t id, const WorldTile *tile)
{
    FloorPatternTile &cell = CellOf(this, mPatternsB.Get(), tile);
    for (int i = 0; i < 4; ++i)
        if (tile->segments & (1 << i)) cell.segment[i] = id;
}

namespace {
uint16_t PatternIdOf(const FloorPatternTile &cell, int8_t segments)
{
    uint16_t found = 0xffff;
    for (int i = 0; i < 4; ++i) {
        if (!(segments & (1 << i))) continue;
        if (found != 0xffff && found != cell.segment[i]) return 0xffff;
        found = cell.segment[i];
    }
    return found;
}
} // namespace

// Primary slots 18 / 19 (0xd0e130, 0xd0d9c0): the masked segments' id, 0xffff when they differ (or none is masked).
uint16_t cWorldDB::GetPatternId(const WorldTile *tile) { return PatternIdOf(CellOf(this, mPatterns.Get(), tile), tile->segments); }
uint16_t cWorldDB::GetPatternIdB(const WorldTile *tile)
{
    return PatternIdOf(CellOf(this, mPatternsB.Get(), tile), tile->segments);
}

// 0xd0dee0 / 0xd0d8c0: the name of the masked segments' id.
WorldName cWorldDB::GetFloorPatternName(const WorldTile *tile)
{
    return PatternName(GetPatternId(tile));
}
WorldName cWorldDB::GetFloorPatternNameB(const WorldTile *tile)
{
    return PatternName(GetPatternIdB(tile));
}

// 0xd0df30 / 0xd0d8f0 (200 B)
uint32_t cWorldDB::GetFloorRotation(const WorldTile *tile) { return RotationOf(CellOf(this, mRotations.Get(), tile), tile->segments); }
uint32_t cWorldDB::GetFloorRotationB(const WorldTile *tile)
{
    return RotationOf(CellOf(this, mRotationsB.Get(), tile), tile->segments);
}

// 0xd12a50 (383 B): on the lot's corners, 0x0b4cf016 (with the change) posted, the elevation stored, 0xab4cf0b5 sent and,
// on the ground level, the terrain change posted.
void cWorldDB::SetFloorElevation(float elevation, const WorldTile *tile)
{
    if (!IsInsideCorners(tile)) return;
    void *const server = MessageServer();
    cRZMessage2Standard *message = nullptr;
    if (mPostMessages) {
        message = NewMessage(0x0b4cf016);
        auto *const record = new cFloorElevationChange(elevation, tile->x, tile->y, tile->level);
        record->AddRef();
        As<ifaces::cIGZMessage2Standard>(message)->SetObject(record);
        As<ifaces::cIGZMessageServer>(server)->MessageSend(message);
        record->Release();
    }
    SetElevationImpl(elevation, tile);
    if (mPostMessages) {
        As<ifaces::cIGZMessage2Standard>(message)->SetType(0xab4cf0b5u);
        As<ifaces::cIGZMessageServer>(server)->MessagePost(message, 0u);
        if (tile->level == 0) PostTerrainElevation(elevation, tile);
    }
    ReleaseMessage(message);
}

// 0xd0ef30
void cWorldDB::SetFloorElevationQuiet(float elevation, const WorldTile *tile) { SetElevationImpl(elevation, tile); }

// 0xd12bd0 (125 B)
void cWorldDB::SetElevationImpl(float elevation, const WorldTile *tile)
{
    if (IsInsideCorners(tile)) CellOf(this, mElevations.Get(), tile) = elevation;
}

// Primary slot 15 (0xd12c50).
void cWorldDB::SetElevationRaw(float elevation, const WorldTile *tile) { SetElevationImpl(elevation, tile); }

// 0xd11150 (258 B): 0xcb6afc7c posted with the terrain change (x, y, elevation).
void cWorldDB::PostTerrainElevation(float elevation, const WorldTile *tile)
{
    cRZMessage2Standard *const message = NewMessage(0xcb6afc7c);
    PostWithRecord(message, new cTerrainElevationChange(tile->x, tile->y, elevation));
    ReleaseMessage(message);
}

// 0xd12fe0 (379 B): on the lot, the masked segments' visibility set, then 0x2b4cf334 (with the change) posted.
void cWorldDB::SetFloorVisibility(uint8_t visible, const WorldTile *tile)
{
    if (!IsInside(tile)) return;
    FloorVisibilityTile &cell = CellOf(this, mVisibility.Get(), tile);
    FloorVisibilityTile value = cell;
    for (int i = 0; i < 4; ++i)
        if (tile->segments & (1 << i)) value.segment[i] = visible;
    cell = value;
    if (!mPostMessages) return;
    cRZMessage2Standard *const message = NewMessage(0x2b4cf334);
    PostWithRecord(message, new cFloorVisibilityChange(*tile));
    ReleaseMessage(message);
}

// ---- objects on tiles ----

// 0xd0d3f0: jmp 0xd0d400.
void cWorldDB::AddObjectRects(int32_t id, const FootprintRects *rects, int32_t level)
{
    AddObjectRectsImpl(id, rects, level);
}

// 0xd0d400 (927 B): the object's old cells dropped, then every tile its rectangles cover on the level (clipped to the lot,
// one past the far edges) added to its cells, and the object (negated: a footprint) listed on each of its cells. IsInside
// gets the cell relative to the origin, as in the original.
void cWorldDB::AddObjectRectsImpl(int32_t id, const FootprintRects *rects, int32_t level)
{
    ObjectCellSet &cells = mObjectCells[id];
    if (!cells.empty()) RemoveObject(id);
    if (level < mMinLevel || level > mMaxLevel) return;
    for (const FootprintRect &rect : *rects) {
        const int32_t x0 = std::max(mMinX, FloorTile(rect.x1));
        const int32_t x1 = std::min(FloorTile(rect.x2), mMaxX + 1);
        const int32_t y0 = std::max(mMinY, FloorTile(rect.y1));
        const int32_t y1 = std::min(FloorTile(rect.y2), mMaxY + 1);
        for (int32_t y = y0; y <= y1; ++y) {
            for (int32_t x = x0; x <= x1; ++x) cells.insert(WorldCell{x - mMinX, y - mMinY, level - mMinLevel});
        }
    }
    for (const WorldCell &cell : cells) {
        // ORIGINAL-BUG: the cell is origin-relative but IsInside tests it against the absolute bounds; the two agree
        // while the origin is 0, as on the lots the game builds.
        if (IsInsideCell(cell)) mObjects->At(cell.x, cell.y, cell.level).push_back(-id);
    }
}

// IsInside (slot 71) for a cell: the original passes the cell's address as a tile (IsInside reads only x, y and level).
bool cWorldDB::IsInsideCell(const WorldCell &cell)
{
    const WorldTile tile{cell.x, cell.y, cell.level, 0, {}};
    return IsInside(&tile);
}

// 0xd0d320: jmp 0xd0d330.
void cWorldDB::AddObjectAt(int32_t id, const WorldPoint *point) { AddObjectAtImpl(id, point); }

// 0xd0d330 (152 B): the object listed on the point's tile.
void cWorldDB::AddObjectAtImpl(int32_t id, const WorldPoint *point)
{
    WorldCell cell;
    TileOf(&cell, point);
    if (!IsInsideCell(cell)) return;
    mObjects->At(cell.x - mMinX, cell.y - mMinY, cell.level - mMinLevel).push_back(id);
}

// 0xd120c0 (278 B): the object's footprint taken off each of its cells (the first entry), its cells cleared (the entry
// stays).
void cWorldDB::RemoveObject(int32_t id)
{
    ObjectCellSet &cells = mObjectCells[id];
    if (cells.empty()) return;
    for (const WorldCell &cell : cells) {
        if (!IsInsideCell(cell)) continue; // ORIGINAL-BUG: origin-relative cell, absolute bounds (as in AddObjectRects)
        ObjectList &list = mObjects->At(cell.x, cell.y, cell.level);
        const auto found = std::find(list.begin(), list.end(), -id);
        if (found != list.end()) list.erase(found);
    }
    cells.clear();
}

// 0xd0e2d0 (225 B): the object's cells copied out; whether there are any.
bool cWorldDB::GetObjectCells(int32_t id, WorldCellList *cells)
{
    cells->clear();
    const auto found = mObjectCells.find(id);
    if (found != mObjectCells.end()) {
        for (const WorldCell &cell : found->second) cells->push_back(cell);
    }
    return !cells->empty();
}

// 0xd12000 (157 B): the object taken off the point's tile (the first entry).
void cWorldDB::RemoveObjectAt(int32_t id, const WorldPoint *point)
{
    WorldCell cell;
    TileOf(&cell, point);
    if (!IsInsideCell(cell)) return;
    ObjectList &list = mObjects->At(cell.x - mMinX, cell.y - mMinY, cell.level - mMinLevel);
    const auto found = std::find(list.begin(), list.end(), id);
    if (found != list.end()) list.erase(found);
}

// 0xd0d3d0 / 0xd120a0: the object index's Add / Remove, the arguments swapped.
void cWorldDB::SetObjectVertex(int32_t id, const LayerVertex *vertex) { mObjectIndex->Add(*vertex, id); }
void cWorldDB::RemoveObjectVertex(int32_t id, const LayerVertex *vertex) { mObjectIndex->Remove(*vertex, id); }

// 0xd10fa0 (110 B)
int32_t cWorldDB::CountObjects(const WorldTile *tile)
{
    if (!IsInside(tile)) return 0;
    return static_cast<int32_t>(CellOf(this, mObjects.Get(), tile).size());
}

// 0xd0e620 (143 B): the object's index on the tile (footprints only when asked for), -1 when it is not there. No bounds
// check.
int32_t cWorldDB::FindObject(int32_t id, const WorldTile *tile, bool footprints)
{
    const ObjectList &list = CellOf(this, mObjects.Get(), tile);
    const int32_t count = static_cast<int32_t>(list.size());
    for (int32_t i = 0; i < count; ++i) {
        int32_t value = list[i];
        if (value < 0) {
            if (!footprints) continue;
            value = -value;
        }
        if (value == id) return i;
    }
    return -1;
}

// 0xd110a0 (127 B): the object at `index` (a footprint's id only when asked for), 0 out of range.
int32_t cWorldDB::GetObjectAt(int32_t index, const WorldTile *tile, bool footprints)
{
    if (index < 0 || index >= CountObjects(tile)) return 0;
    const int32_t value = CellOf(this, mObjects.Get(), tile)[index];
    if (value >= 0) return value;
    return footprints ? -value : 0;
}

// 0xd11120: the object index's Contains / ValueOf, -1 when the vertex has no id.
int32_t cWorldDB::ObjectAtVertex(const LayerVertex *vertex)
{
    if (!mObjectIndex->Contains(*vertex)) return -1;
    return mObjectIndex->ValueOf(*vertex);
}

// ---- other tile grids ----

// 0xd13280 (jmp 0xd13290) / primary slot 16 (0xd13300, jmp 0xd13290).
void cWorldDB::SetByteTile(uint8_t value, const WorldTile *tile) { SetByteTileImpl(value, tile); }
void cWorldDB::SetByteTileRaw(uint8_t value, const WorldTile *tile) { SetByteTileImpl(value, tile); }

// 0xd13290 (97 B)
void cWorldDB::SetByteTileImpl(uint8_t value, const WorldTile *tile)
{
    if (IsInside(tile)) CellOf(this, mBytes.Get(), tile) = value;
}

// 0xd0f7a0 (75 B): no bounds check.
bool cWorldDB::GetByteTile(const WorldTile *tile) { return CellOf(this, mBytes.Get(), tile) != 0; }

// 0xd129a0 (172 B): the masked segments' deck marker; no bounds check.
void cWorldDB::SetDeckFoundation(const uint32_t *value, const WorldTile *tile)
{
    DeckFoundationTile &cell = CellOf(this, mDeckFoundations.Get(), tile);
    DeckFoundationTile copy = cell;
    for (int i = 0; i < 4; ++i)
        if (tile->segments & (1 << i)) copy.segment[i] = *value;
    cell = copy;
}

// 0xd0da60 (178 B): below the top level and on the lot, the masked segments' marker (-1 when they differ).
uint32_t cWorldDB::GetDeckFoundation(const WorldTile *tile)
{
    if (tile->level >= GetMaxLevel() || !IsInside(tile)) return 0xffffffff;
    const DeckFoundationTile cell = CellOf(this, mDeckFoundations.Get(), tile);
    uint32_t found = 0xffffffff;
    for (int i = 0; i < 4; ++i) {
        if (!(tile->segments & (1 << i))) continue;
        if (found != 0xffffffff && found != cell.segment[i]) return 0xffffffff;
        found = cell.segment[i];
    }
    return found;
}

// 0xd12530 (119 B) / 0xd125b0 (118 B): the awning of a tile of the lot (the second word -1 for the first form).
void cWorldDB::SetAwning(const uint32_t *value, const WorldTile *tile)
{
    if (tile->level > GetMaxLevel() || !IsInside(tile)) return;
    CellOf(this, mAwnings.Get(), tile) = AwningTile{*value, 0xffffffff};
}
void cWorldDB::SetAwningPair(const AwningTile *value, const WorldTile *tile)
{
    if (tile->level > GetMaxLevel() || !IsInside(tile)) return;
    CellOf(this, mAwnings.Get(), tile) = *value;
}

// 0xd0d7a0 (122 B) / 0xd0d820 (149 B): -1 off the lot or above the grid.
uint32_t cWorldDB::GetAwning(const WorldTile *tile)
{
    if (tile->level > GetMaxLevel() || !IsInside(tile)) return 0xffffffff;
    const int32_t level = tile->level - mMinLevel;
    AwningGrid *const grid = mAwnings.Get();
    if (level >= grid->mSizeZ) return 0xffffffff;
    return grid->At(tile->x - mMinX, tile->y - mMinY, level).first;
}
WorldPair cWorldDB::GetAwningPair(const WorldTile *tile)
{
    if (tile->level > GetMaxLevel() || !IsInside(tile)) return WorldPair{0xffffffff, 0xffffffff};
    const int32_t level = tile->level - mMinLevel;
    AwningGrid *const grid = mAwnings.Get();
    if (level >= grid->mSizeZ) return WorldPair{0xffffffff, 0xffffffff};
    const AwningTile &cell = grid->At(tile->x - mMinX, tile->y - mMinY, level);
    return WorldPair{cell.first, cell.second};
}

// 0xd13160: at least 4.
void cWorldDB::SetMinGrade(int32_t value) { mMinGrade = std::max(value, 4); }

// 0xd13350 (99 B): a non-empty name; "clear" (slot 10) drops it.
void cWorldDB::SetName(cIGZString *name)
{
    if (name->Strlen() == 0) return;
    if (name->IsEqual("clear", false)) {
        mName.s.FromChar("");
        mHasName = false;
        return;
    }
    mName.s.FromChar(name->ToChar());
    mHasName = true;
}

bool cWorldDB::PostsMessages() { return mPostMessages; }
cIWorldTerrain *cWorldDB::GetTerrain() { return mTerrain.Get(); }
cIWorldLayer *cWorldDB::GetRoofs() { return mRoofs.Get(); }
cIWorldLayer *cWorldDB::GetPools() { return mPools.Get(); }
cIWorldLayer *cWorldDB::GetCurvedPools() { return mCurvedPools.Get(); }
cIPartitionManager *cWorldDB::GetPartitions() { return mPartitions.Get(); }
cIWorldOutsideSupport *cWorldDB::GetOutsideSupport() { return mOutsideSupport.Get(); }

// 0xd10f50: the name of id 0.
WorldName cWorldDB::GetEmptyPatternName()
{
    return PatternName(0);
}

// 0xd0db30 (59 B): the default floor's name (the cached singleton's slot 16, slot 43 for 1, slot 7), null without one.
WorldName cWorldDB::GetDefaultPatternName()
{
    auto *const product = static_cast<cIPatternProduct *>(TSGlobals()->GetCatalog()->GetDefaultPattern(1));
    return WorldName{product ? product->PatternName() : nullptr};
}

// 0xd0db20: "156eb748", the pattern Load gives a second-layer tile left empty under a first-layer one.
WorldName cWorldDB::GetUnderlayPatternName() { return WorldName{kUnderlayPattern}; }

// 0xd0e000 (289 B): every name the pattern table counts, added to `names`.
void cWorldDB::GetPatternNames(PatternNameSet *names)
{
    if (!names) return;
    for (const auto &use : mPatternTable->mUses) names->insert(use.first);
}

// 0xd0f630 (85 B)
bool cWorldDB::HasPattern(const WorldName *name)
{
    const PatternTable *const table = mPatternTable.Get();
    return table->mUses.find(name->text) != table->mUses.end();
}

// 0xd0e200 (188 B): bit i for each masked segment that is visible.
bool cWorldDB::GetFloorVisibility(const WorldTile *tile, uint8_t *visible)
{
    if (!IsInside(tile)) return false;
    const FloorVisibilityTile cell = CellOf(this, mVisibility.Get(), tile);
    uint8_t found = 0;
    for (int i = 0; i < 4; ++i)
        if ((tile->segments & (1 << i)) && cell.segment[i]) found |= static_cast<uint8_t>(1 << i);
    if (visible) *visible = found;
    return found != 0;
}

// 0xd0e4f0 (256 B): `want` = 1: every masked segment has a floor (and, when asked, is visible); 0: whether none has one
// (false as soon as one does).
bool cWorldDB::FloorSegments(const WorldTile *tile, int8_t mask, bool want, bool checkVisible)
{
    if (!IsInside(tile)) return false;
    const FloorPatternTile cell = CellOf(this, mPatterns.Get(), tile);
    for (int i = 0; i < 4; ++i) {
        if (!(mask & (1 << i))) continue;
        if (want) {
            if (cell.segment[i] == 0) return false;
        } else if (cell.segment[i] != 0) {
            return true;
        }
    }
    if (checkVisible) {
        const FloorVisibilityTile visible = CellOf(this, mVisibility.Get(), tile);
        for (int i = 0; i < 4; ++i)
            if ((mask & (1 << i)) && want && visible.segment[i] == 0) return false;
    }
    return want;
}

bool cWorldDB::HasFloor(const WorldTile *tile, int8_t mask, bool checkVisible) { return FloorSegments(tile, mask, true, checkVisible); }
bool cWorldDB::HasAnyFloor(const WorldTile *tile, int8_t mask, bool checkVisible)
{
    return FloorSegments(tile, mask, false, checkVisible);
}
bool cWorldDB::HasFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible)
{
    return tile->level == 0 || FloorSegments(tile, mask, true, checkVisible);
}
bool cWorldDB::HasAnyFloorOrGround(const WorldTile *tile, int8_t mask, bool checkVisible)
{
    return tile->level == 0 || FloorSegments(tile, mask, false, checkVisible);
}

// 0xd0e470 / 0xd0e3c0 (96 B): the same for the tile above.
bool cWorldDB::HasFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible)
{
    WorldTile above{};
    above.x = tile->x;
    above.y = tile->y;
    above.level = tile->level + 1;
    if (!IsInside(&above)) return false;
    return FloorSegments(&above, mask, true, checkVisible);
}
bool cWorldDB::HasAnyFloorAbove(const WorldTile *tile, int8_t mask, bool checkVisible)
{
    WorldTile above{};
    above.x = tile->x;
    above.y = tile->y;
    above.level = tile->level + 1;
    if (!IsInside(&above)) return false;
    return FloorSegments(&above, mask, false, checkVisible);
}

// 0xd0fae0 (79 B): the terrain's slot 13 for a ground corner of the lot.
bool cWorldDB::IsAboveGround(const WorldTile *tile)
{
    if (!IsInsideCorners(tile) || tile->level != 0 || !mTerrain) return false;
    return mTerrain->IsAboveGround(tile->x, tile->y);
}

// 0xd0fa60 (126 B): whether the masked segments' pattern is the empty one.
bool cWorldDB::IsFloorEmpty(const WorldTile *tile, int8_t mask)
{
    WorldTile local{};
    local.x = tile->x;
    local.y = tile->y;
    local.level = tile->level;
    local.segments = mask;
    const char *const name = GetFloorPatternName(&local).text;
    return SameName(name, GetEmptyPatternName().text);
}

// ---- heights ----

namespace {
int32_t Clamp(int32_t value, int32_t low, int32_t high) { return std::min(std::max(value, low), high); }
} // namespace

// 0xd0de50 (132 B): the elevation at the tile's corner; out of range, the corner is clamped against the absolute bounds
// (the original clamps the origin-relative values that way).
float cWorldDB::GetElevation(const WorldTile *tile)
{
    int32_t x = tile->x - mMinX;
    int32_t y = tile->y - mMinY;
    const int32_t level = tile->level - mMinLevel;
    // ORIGINAL-BUG: origin-relative x and y clamped against the absolute bounds; the same while the origin is 0.
    if (x < mMinX || y < mMinY || x > mMaxX + 1 || y > mMaxY + 1) {
        x = Clamp(x, mMinX, mMaxX + 1);
        y = Clamp(y, mMinY, mMaxY + 1);
    }
    if (!mElevations) return 0.0f;
    return mElevations->At(x, y, level);
}

// 0xd13ac0 (106 B): the terrain's height (slot 12) at the clamped corner.
float cWorldDB::GetTerrainHeight(int32_t x, int32_t y)
{
    if (x < mMinX || y < mMinY || x > mMaxX + 1 || y > mMaxY + 1) {
        x = Clamp(x, mMinX, mMaxX + 1);
        y = Clamp(y, mMinY, mMaxY + 1);
    }
    if (!mTerrain) return 0.0f;
    return mTerrain->GetHeight(x, y);
}

// 0xd13700 (121 B): the bottom level's elevation at the clamped corner (indexed as data[(x - sizeX * mMinLevel) * sizeY
// + y], the absolute corner, as in the original).
float cWorldDB::GetGroundElevation(int32_t x, int32_t y)
{
    if (x < mMinX || y < mMinY || x > mMaxX + 1 || y > mMaxY + 1) {
        x = Clamp(x, mMinX, mMaxX + 1);
        y = Clamp(y, mMinY, mMaxY + 1);
    }
    FloatGrid *const grid = mElevations.Get();
    if (!grid) return 0.0f;
    // ORIGINAL-BUG: the absolute corner, and the bottom level's offset subtracted from x: right only while the origin and
    // the bottom level are 0.
    return grid->mData.data()[(x - grid->mSizeX * mMinLevel) * grid->mSizeY + y];
}

// ---- bounds tests ----

// 0xd0f7f0 (88 B)
bool cWorldDB::IsInWorldPoint(const WorldPoint *point)
{
    if (!IsInWorld(point->x, point->y)) return false;
    if (point->level < GetMinLevel()) return false;
    return point->level <= GetMaxLevel();
}

// 0xd0f8f0 (162 B): a lot with area, the corner within it (one past the far edges) and the level in range.
bool cWorldDB::IsInsideCorners(const WorldTile *tile)
{
    if (GetMinX() >= GetMaxX()) return false;
    if (GetMinY() >= GetMaxY()) return false;
    if (tile->x < GetMinX() || tile->x > GetMaxX() + 1) return false;
    if (tile->y < GetMinY() || tile->y > GetMaxY() + 1) return false;
    if (tile->level < GetMinLevel()) return false;
    return tile->level <= GetMaxLevel();
}

// 0xd0f850 (160 B): the same for a tile.
bool cWorldDB::IsInside(const WorldTile *tile)
{
    if (GetMinX() >= GetMaxX()) return false;
    if (GetMinY() >= GetMaxY()) return false;
    if (tile->x < GetMinX() || tile->x > GetMaxX()) return false;
    if (tile->y < GetMinY() || tile->y > GetMaxY()) return false;
    if (tile->level < GetMinLevel()) return false;
    return tile->level <= GetMaxLevel();
}

// 0xd0f9a0 (191 B): a lot with area and the point within it (a NaN passes the comparisons).
bool cWorldDB::IsInWorld(float x, float y)
{
    if (GetMinX() >= GetMaxX()) return false;
    if (GetMinY() >= GetMaxY()) return false;
    if (GetMinXF() > x) return false;
    if (x > GetMaxXF()) return false;
    if (GetMinYF() > y) return false;
    return !(y > GetMaxYF());
}

// 0xd0f690 (107 B): strictly inside the edges, the level in range.
bool cWorldDB::IsInterior(const WorldTile *tile)
{
    if (tile->x <= GetMinX() || tile->x >= GetMaxX()) return false;
    if (tile->y <= GetMinY() || tile->y >= GetMaxY()) return false;
    if (tile->level < GetMinLevel()) return false;
    return tile->level <= GetMaxLevel();
}

// 0xd0f700 (147 B): at least a tile in from every edge (a NaN passes).
bool cWorldDB::IsInteriorPoint(float x, float y)
{
    if (GetMinXF() + 1.0f > x) return false;
    if (x > GetMaxXF() - 1.0f) return false;
    if (GetMinYF() + 1.0f > y) return false;
    return !(y > GetMaxYF() - 1.0f);
}

// ---- getters ----

float cWorldDB::GetMinXF() { return static_cast<float>(GetMinX()) * GetTileSize(); }
float cWorldDB::GetMinYF() { return static_cast<float>(GetMinY()) * GetTileSize(); }
float cWorldDB::GetMaxXF() { return (static_cast<float>(GetMaxX()) + 1.0f) * GetTileSize(); }
float cWorldDB::GetMaxYF() { return (static_cast<float>(GetMaxY()) + 1.0f) * GetTileSize(); }
float cWorldDB::GetWidthF()
{
    const float high = GetMaxXF();
    return high - GetMinXF();
}
float cWorldDB::GetHeightF()
{
    const float high = GetMaxYF();
    return high - GetMinYF();
}
int32_t cWorldDB::GetMinX() { return mMinX; }
int32_t cWorldDB::GetMinY() { return mMinY; }
int32_t cWorldDB::GetMaxX() { return mMaxX; }
int32_t cWorldDB::GetMaxY() { return mMaxY; }
int32_t cWorldDB::GetWidth()
{
    const int32_t low = 1 - GetMinX();
    return GetMaxX() + low;
}
int32_t cWorldDB::GetHeight()
{
    const int32_t low = 1 - GetMinY();
    return GetMaxY() + low;
}
float cWorldDB::GetTileSize() { return 1.0f; }
int32_t cWorldDB::GetMinLevel() { return mMinLevel; }
int32_t cWorldDB::GetMaxLevel() { return mMaxLevel; }
int32_t cWorldDB::GetLevelCount()
{
    const int32_t low = 1 - GetMinLevel();
    return GetMaxLevel() + low;
}
float cWorldDB::GetLevelTop() { return GetLevelHeight() * 150.0f; }
float cWorldDB::GetLevelBottom() { return GetLevelHeight() * -150.0f; }
float cWorldDB::GetMaxGradeHeight()
{
    const float height = GetLevelHeight();
    return static_cast<float>(static_cast<double>(mMaxTerrainGrade)) * height;
}
float cWorldDB::GetLevelHeight() { return mLevelHeight; }
float cWorldDB::GetWallHeight() { return 3.0f; }
float cWorldDB::GetFoundationHeight() { return 0.75f; }
uint8_t cWorldDB::UnevenTilesFloorable() { return mUnevenTilesFloorable; }
int32_t cWorldDB::GetMinGrade() { return mMinGrade; }

// 0xd10d40 (57 B): the name (the string's slots 7 and 5) into `out` (slot 4), when there is a non-empty one.
bool cWorldDB::GetName(cIGZString *out)
{
    if (!mHasName || mName.s.Strlen() == 0) return false;
    out->FromChar(mName.s.ToChar());
    return true;
}

} // namespace nTSWorld

// ---- world cheats ----

// 0xd14ed0 (121 B)
void cHighestAllowedLevelCheat::Execute(nGZCommandParser::cIArguments *args)
{
    const char *const *const arg = args->PositionalExactly(1);
    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
    const int32_t level = parser->EvalInt(*arg);
    worldsvc::CachedWorldDB()->SetMinGrade(level);
}

// 0xd15060 (6 B)
const char *cHighestAllowedLevelCheat::GetName() { return "setHighestAllowedLevel"; }

// 0xd14ec0 (6 B)
// DEVIATION(prose): 0xd14ec0 our wording
const char *cHighestAllowedLevelCheat::GetDescription() { return "[level] Caps how high building can go"; }

// 0xd14f50 (259 B)
void cRoofSlopeFactorCheat::Execute(nGZCommandParser::cIArguments *args)
{
    const char *const *const arg = args->PositionalExactly(1);
    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
    const float degrees = parser->EvalFloat(*arg);
    const float clamped = std::min(75.0f, std::max(15.0f, degrees));
    const float slope = static_cast<float>(std::tan(static_cast<double>(clamped * 0.017453292f)));
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world || !world->GetRoofs()) return;
    static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs())->SetPitch(slope * 0.5f);
    world->GetPartitions()->RepostWalls(2);
}

// 0xd15070 (6 B)
const char *cRoofSlopeFactorCheat::GetName() { return "roofSlopeAngle"; }

// shared_vf_774210 (6 B, folded with cIndividualRoofSlopeFactorCheat::GetDescription)
// DEVIATION(prose): 0x774210 our wording
const char *cRoofSlopeFactorCheat::GetDescription()
{
    return "Roof pitch in degrees [15 - 75] (default 45)";
}
