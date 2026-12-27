// cTSSaveLotController and cTSSaveNeighborhoodController differential tests (lane 261222z):
//   - Lifecycle of both classes: constructors (0xc44e9b, 0xc485fe), destructors (0xc44f20, 0xc48675), deleting
//     destructors (0xc45062, 0xc486ee) and the folded slots.
//   - cTSSaveLotController: DoMessage, Shutdown, StartSave, Advance, every state of Step, PostValue,
//     SaveConnectedLots, ComputeLotValue, SaveDialogButtons and the lotsave functions.
//   - cTSSaveNeighborhoodController: DoMessage, GameStateController, IsSaving, StartSave, Advance, Step.
//
// Also registers both classes' vtable pairs.
//
// Every case runs the original, the class and its adapter in the same world of recording fakes: the world is drawn from
// the seed once, and each side starts from it afresh.
//
// Narrowings:
//   - Objects are built in zeroed memory on every side: the originals' constructors (0xc44e9b, 0xc485fe) leave some
//     scalars unwritten.
//   - Where an original uses a pointer without a null check, the fakes supply one:
//       lot: game state controller 0xc451cf, message IGZUnknown 0xc45489 / 0xc4548c, reply 0xc45b0e, settings
//       service 0xc46134, current lot 0xc46255 (state 0xc), base lot info 0xc462b3 / 0xc462b8 (state 0xe; absent only
//       in states 0xa and 0xf), neighbourhood 0xc464c9;
//       neighbourhood: completion 0xc48924, message IGZUnknown 0xc48965, neighbour manager 0xc48ba6, genetics table
//       0xc48be9, object at 0xc48c10, family manager 0xc48d05.
//   - SaveAllSims (called at 0xc48c5c) takes a byte: only the low byte of its argument word is compared.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZSerializable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrKindInfo.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/MessageIdSet.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSaveGameInfo.h"
#include "ts/cTSSaveLotController.h"
#include "ts/cTSSaveNeighborhoodController.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUIServiceManager.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSSaveLotController_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSSaveLotController_vftable=??_7cTSSaveLotController@@6B@")
extern "C" const uint8_t ts2_cTSSaveNeighborhoodController_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSSaveNeighborhoodController_vftable=" \
                        "??_7cTSSaveNeighborhoodController@@6B@")

namespace {

const vtpair::Entry kSaveControllerVtPairs[] = {
    {"cTSSaveLotController", cTSSaveLotController::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSSaveLotController_vftable); }},
    {"cTSSaveNeighborhoodController", cTSSaveNeighborhoodController::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSSaveNeighborhoodController_vftable); }},
};
REGISTER_VT_PAIRS(kSaveControllerVtPairs);

} // namespace

namespace savectl_test {

using Lot = cTSSaveLotController;
using LotA = cTSSaveLotControllerAdapters;
using Hood = cTSSaveNeighborhoodController;
using HoodA = cTSSaveNeighborhoodControllerAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr unsigned kLots = 4, kFamilies = 3, kObjects = 4, kMembers = 3, kSegments = 3;

// Every fake of the world.
enum : unsigned {
    xServer,
    xGlobals,
    xGsc,
    xHood,
    xFamilyMgr,
    xNeighborMgr,
    xSim,
    xObjectTable,
    xObjectDefTable,
    xWorldLot, // what cITSGlobals::GetLot gives
    xPersist,
    xDialogs,
    xPreview,
    xButtons,
    xWorldDB,
    xLotFile,
    xConnectedFile,
    xCom,
    xSaveInfo,
    xContext,
    xRecord,
    xStream,
    xLotData,
    xWants,
    xTerrain,
    xSettings,
    xScriptOwner,
    xParser,
    xHolder,
    xLua,
    xKindInfo,
    xLink,
    xOutfit,
    xSegment,
    xReply,
    xCompletion,
    xReplySource,
    xSeason,
    xHoodRecord,
    xExtra,
    xResourceManager,
    xHoodManager,
    xNamedInfo,
    xLoadedPersist,
    xNamedPersist,
    xCurrentInfo,
    xOccupants,
    xTypeAttributes,
    xTypePersist,
    xGenetics,
    xUnidentified84,
    xSgSystem,
    xGroupData,
    xRequest, // a message that refuses QueryInterface
    xLot,
    xBase = xLot + kLots,
    xFamily = xBase + kLots,
    xNeighbor = xFamily + kFamilies,
    xPersonData = xNeighbor + kMembers,
    xOwnerInfo = xPersonData + kMembers,
    xObject = xOwnerInfo + kMembers,
    xPerson = xObject + kObjects,
    xSegmentRef = xPerson + kMembers,
    kExtras = xSegmentRef + kSegments,
};
Obj gExtra[kExtras];
Obj &X(unsigned i) { return gExtra[i]; }

struct LuaEntry {
    int32_t keyType, valueType, key, value;
};
struct ObjectNode {
    ObjectNode *next, *prev;
    void *value;
};

// What the fakes answer, drawn once per seed.
struct World {
    bool canReset, casLot, community, deferStep, canSave, discarding, hasPreview, hasCurrentLot, hasResources,
        baseFlag10, hasBase, settingValue, hasArchitecture, hasContext, saveInfoOk, hasHood, hasFamily, hasActive,
        hasCurrentFamily, hasDeferred, hasTerrain, resourceOk, segmentOk, createRecordOk, hasExtra,
        hasRecord, hasFamilies, hasGenetics, geneticsModified, hasOther, otherModified, hasNeighbors, neighborsDirty,
        fileBusy;
    uint32_t modeId, dialogState, choice, replyType, familyId, memberCount, familyLotFound, unowned, lotNumber,
        lotType[kLots], baseType[kLots], lotClass[kLots], lotCount, connectionCount, lotGlobal, worth[kFamilies],
        members[kMembers], kind, group[kMembers], namedGroup, loadedGroup, segmentCount, keyCount;
    bool familyFound[kFamilies], neighborFound[kMembers], personFound[kMembers], linkFound[kMembers],
        lotFound[kLots], personPresent[kMembers];
    int32_t funds, familyIds[kFamilies], connections[kLots], originX[kLots], originY[kLots], width, depth;
    int16_t tuning[64];
    bool tuningFound[64];
    bool luaIsTable[2];
    std::vector<LuaEntry> lua[2];
    uint32_t objectCount, attribute[kObjects][2];
};
World *gW = nullptr;

World MakeWorld(uint32_t seed)
{
    std::mt19937 r(seed * 104729 + 11);
    const auto draw = [&r](uint32_t n) { return uint32_t(r() % n); };
    const auto chance = [&draw](uint32_t percent) { return draw(100) < percent; };
    World w{};
    w.canReset = chance(60);
    w.casLot = chance(20);
    w.community = chance(40);
    w.deferStep = chance(50);
    w.canSave = chance(70);
    w.discarding = chance(40);
    w.hasPreview = chance(60);
    w.hasCurrentLot = chance(85);
    w.hasResources = chance(50);
    w.baseFlag10 = chance(25);
    w.hasBase = true; // false only where the originals check for it (Step, states 0xa and 0xf)
    w.settingValue = chance(40);
    w.hasArchitecture = chance(50);
    w.hasContext = chance(70);
    w.saveInfoOk = chance(80);
    w.hasHood = true; // every original that asks for the neighbourhood uses it
    w.hasFamily = chance(70);
    w.hasActive = chance(70);
    w.hasCurrentFamily = chance(75);
    w.hasDeferred = chance(70);
    w.hasTerrain = chance(70);
    w.resourceOk = chance(70);
    w.segmentOk = chance(70);
    w.createRecordOk = chance(75);
    w.hasExtra = chance(75);
    w.hasRecord = chance(75);
    w.hasFamilies = chance(85);
    w.hasGenetics = chance(75);
    w.geneticsModified = chance(50);
    w.hasOther = chance(75);
    w.otherModified = chance(50);
    w.hasNeighbors = chance(75);
    w.neighborsDirty = chance(50);
    w.fileBusy = chance(20);

    const uint32_t modes[] = {0x0bea28c2, 0x0bea28c2, 0x0bea28c2, 0xcc181346, 0x2c1805b0, 7};
    w.modeId = modes[draw(6)];
    w.dialogState = draw(4);
    const uint32_t choices[] = {0x53018147, 0x5301814a, 0x5301814c, 0x5301814b, 1};
    w.choice = choices[draw(5)];
    w.replyType = chance(50) ? 0xf442da0f : 0x12345678;
    w.familyId = chance(15) ? 0 : 3 + draw(9);
    w.memberCount = draw(kMembers + 1);
    w.familyLotFound = chance(40);
    w.unowned = chance(60) ? 0 : draw(3);
    w.lotNumber = chance(12) ? 0 : 1 + draw(200);
    const uint32_t types[] = {0, 0, 1, 3, 8, 8, 9, 9};
    for (unsigned i = 0; i < kLots; ++i) {
        w.lotType[i] = types[draw(8)];
        w.baseType[i] = types[draw(8)];
        w.lotClass[i] = chance(20) ? 0 : draw(5000);
        w.lotFound[i] = chance(80);
        w.connections[i] = chance(20) ? 0 : int32_t(1 + draw(kLots - 1));
        w.originX[i] = int32_t(draw(12)) - 4;
        w.originY[i] = int32_t(draw(12)) - 4;
    }
    w.lotCount = draw(kLots + 1);
    w.connectionCount = draw(kLots);
    w.lotGlobal = chance(40) ? 3 : draw(10);
    for (unsigned i = 0; i < kFamilies; ++i) {
        w.worth[i] = draw(100000);
        w.familyFound[i] = chance(75);
        w.familyIds[i] = int32_t(10 + i);
    }
    for (unsigned i = 0; i < kMembers; ++i) {
        w.members[i] = 0x40 + i;
        w.group[i] = 0x900 + i * 7;
        w.neighborFound[i] = chance(80);
        w.personFound[i] = chance(80);
        w.linkFound[i] = chance(70);
        w.personPresent[i] = chance(75);
    }
    w.kind = draw(100);
    w.namedGroup = chance(50) ? 0x111 : 0x222;
    w.loadedGroup = 0x111;
    w.segmentCount = draw(kSegments + 1);
    w.keyCount = draw(3);
    w.funds = int32_t(r() % 100000) - 500;
    w.width = int32_t(draw(4));
    w.depth = int32_t(draw(4));
    for (unsigned i = 0; i < 64; ++i) {
        w.tuning[i] = int16_t(draw(60));
        w.tuningFound[i] = chance(85);
    }
    w.tuning[0xc] = int16_t(draw(120)); // the lot class range (squared distances)
    for (int t = 0; t < 2; ++t) {
        w.luaIsTable[t] = chance(85);
        const uint32_t count = draw(5);
        for (uint32_t i = 0; i < count; ++i) {
            LuaEntry e;
            e.keyType = chance(85) ? 3 : 4;
            e.valueType = chance(85) ? 3 : 4;
            e.key = int32_t(draw(6)) - 1;
            e.value = int32_t(draw(2000)) - 500;
            w.lua[t].push_back(e);
        }
    }
    w.objectCount = draw(kObjects + 1);
    for (unsigned i = 0; i < kObjects; ++i)
        for (uint32_t &a : w.attribute[i]) a = chance(10) ? 0x1ffff : draw(6) + (chance(20) ? 0x10000 : 0);
    return w;
}

// ---- Logging ----

template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

void LogChars(const char *text)
{
    if (!text) return Ev(0xffffffff);
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(text[i]));
}
void LogKey(uint32_t word)
{
    for (unsigned i = 0; i < 4; ++i) Ev(At<const uint32_t>(word)[i]);
}
bool IsFake(uint32_t word) { return word >= P(&gExtra[0]) && word < P(&gExtra[0] + kExtras); }
void LogMessage(uint32_t word)
{
    if (!word) return Ev(0);
    if (IsFake(word)) return Ev(svcfx::Norm(word));
    auto *message = At<cRZMessage2Standard>(word);
    Ev(message->GetType());
    Ev(message->mRefCount);
    Ev(message->mFlags);
    for (uint32_t data : message->mData) Ev(data && IsFake(data) ? svcfx::Norm(data) : data);
    if (message->HasIGZUnknown()) LogMessage(P(message->GetIGZUnknown()));
}
void FlushEvents(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

// A bool in al; the rest of eax is whatever the callee left there.
uint32_t Bool(bool value) { return 0x5a00u | uint32_t(value); }

uint32_t Supply(uint32_t out, Obj &object)
{
    ++object.refs;
    *At<void *>(out) = &object;
    return Bool(true);
}

// ---- Slots by member pointer ----

template <class M> unsigned SlotIndex(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return offset / 4;
}
// Sets the fake's slot of the virtual `member`; the letters are the kinds of its argument words.
template <class R, class C, class... A, size_t N>
void On(Obj &o, R (C::*member)(A...), const char (&kinds)[N], uint32_t result = 0, svcfx::Custom fn = nullptr,
        std::source_location where = std::source_location::current())
{
    if ((0u + ... + unsigned(std::is_reference_v<A> ? 1 : (sizeof(A) + 3) / 4)) != N - 1) {
        std::fprintf(stderr, "On: line %u: one kind per argument word\n", unsigned(where.line()));
        std::abort();
    }
    o.Set(SlotIndex(member), kinds, result, fn, where);
}
template <class R, class C, class... A, size_t N>
void On(Obj &o, R (C::*member)(A...) const, const char (&kinds)[N], uint32_t result = 0, svcfx::Custom fn = nullptr,
        std::source_location where = std::source_location::current())
{
    if ((0u + ... + unsigned(std::is_reference_v<A> ? 1 : (sizeof(A) + 3) / 4)) != N - 1) {
        std::fprintf(stderr, "On: line %u: one kind per argument word\n", unsigned(where.line()));
        std::abort();
    }
    o.Set(SlotIndex(member), kinds, result, fn, where);
}

// ---- The fakes' handlers ----

uint32_t Arg0(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t MessageArgument(Obj *, uint32_t *a) { return LogMessage(a[0]), Bool(true); }
uint32_t QueryReply(Obj *, uint32_t *a) { return LogChars(""), Ev(a[0]), Supply(a[1], X(xReply)); }

uint32_t LotOrigin(Obj *self, uint32_t *a)
{
    *At<int32_t>(a[0]) = int32_t(self->value[0]);
    *At<int32_t>(a[1]) = int32_t(self->value[1]);
    return 0;
}
uint32_t BaseSize(Obj *, uint32_t *a)
{
    *At<int32_t>(a[0]) = gW->width;
    *At<int32_t>(a[1]) = gW->depth;
    return 0;
}
uint32_t BaseHeights(Obj *, uint32_t *a)
{
    const auto &heights = *At<const LotHeightVector>(a[0]);
    Ev(uint32_t(heights.size()));
    for (float h : heights) {
        uint32_t word;
        std::memcpy(&word, &h, 4);
        Ev(word);
    }
    return Bool(true);
}
uint32_t SetClass(Obj *self, uint32_t *a)
{
    self->value[2] = a[0]; // GetLotClass answers it
    return 0;
}
uint32_t LotClass(Obj *self, uint32_t *) { return self->value[2]; }
uint32_t SetType(Obj *self, uint32_t *a)
{
    self->value[1] = a[0];
    return 0;
}
uint32_t BaseType(Obj *self, uint32_t *) { return self->value[1]; }
float __fastcall Elevation(Obj *, void *, int32_t x, int32_t y)
{
    Ev(0xe1e7);
    Ev(uint32_t(x));
    Ev(uint32_t(y));
    return float(x * 3 + y) * 0.5f;
}

uint32_t ConnectionLot(Obj *, uint32_t *a) { return 100 + a[0] % kLots; }
uint32_t ConnectionFamily(Obj *, uint32_t *a) { return a[0] % kFamilies; }
uint32_t Family(Obj *, uint32_t *a)
{
    const uint32_t i = a[0] % kFamilies;
    return gW->familyFound[i] ? P(&X(xFamily + i)) : 0;
}
uint32_t MemberId(Obj *, uint32_t *a) { return gW->members[a[0] % kMembers]; }
uint32_t Neighbor(Obj *, uint32_t *a)
{
    const uint32_t i = a[0] - 0x40;
    return i < kMembers && gW->neighborFound[i] ? P(&X(xNeighbor + i)) : 0;
}
uint32_t NextLot(Obj *self, uint32_t *)
{
    const uint32_t i = self->value[0]++;
    return i < gW->lotCount ? P(&X(xLot + i)) : 0;
}
uint32_t RewindLots(Obj *self, uint32_t *a) { return self->value[0] = 0, NextLot(self, a); }
uint32_t LotByNumber(Obj *, uint32_t *a)
{
    const uint32_t i = a[0] - 100;
    if (i < kLots) return gW->lotFound[i] ? P(&X(xLot + i)) : 0;
    return a[0] == 0x777 ? P(&X(xLot)) : 0;
}

uint32_t ClassObject(Obj *, uint32_t *a)
{
    if (a[0] == 0x0b54e37d) return Supply(a[2], X(xLotFile));
    return gW->saveInfoOk ? Supply(a[2], X(xSaveInfo)) : Bool(false);
}
uint32_t ListKeys(Obj *, uint32_t *a)
{
    using KeyVector = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
    auto *keys = At<KeyVector>(a[0]);
    Ev(a[1]);
    Ev(a[2]);
    Ev(uint32_t(keys->size()));
    for (uint32_t i = 0; i < gW->keyCount; ++i) keys->push_back(cGZPersistResourceKey{a[2], a[1], i + 1, i * 3});
    return gW->keyCount;
}
uint32_t KeyArgument(Obj *, uint32_t *a) { return LogKey(a[0]), Bool(true); }
uint32_t GetOutfit(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    Ev(a[1]);
    Ev(a[3]);
    Ev(a[4]);
    return gW->resourceOk ? (Supply(a[2], X(xOutfit)), Bool(true)) : Bool(false);
}
uint32_t FindSegment(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    Ev(a[1]);
    return gW->segmentOk ? Supply(a[2], X(xSegment)) : Bool(false);
}
uint32_t CreateRecord(Obj *, uint32_t *a)
{
    Ev(a[0]);
    return gW->createRecordOk ? Supply(a[1], X(xRecord)) : Bool(false);
}
uint32_t CommitRecord(Obj *, uint32_t *a)
{
    Ev(svcfx::Norm(a[0]));
    Ev(svcfx::Norm(a[1]));
    Ev(a[2]);
    Ev(a[3]);
    Ev(a[4]);
    return Bool(true);
}
uint32_t NoResource(Obj *, uint32_t *a) { return LogKey(a[0]), Ev(a[1]), Bool(false); }

uint32_t ExtraInfo(Obj *, uint32_t *a)
{
    Ev(a[1] & 0xff);
    return gW->hasExtra ? Supply(a[0], X(xExtra)) : Bool(false);
}
uint32_t SeasonRecord(Obj *, uint32_t *a) { return gW->hasRecord ? Supply(a[0], X(xHoodRecord)) : Bool(false); }
uint32_t SettingValue(Obj *, uint32_t *a)
{
    using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;
    LogChars(At<const ServiceString>(a[0])->c_str());
    auto *value = At<gz::AnyBoolean>(a[1]);
    Ev(value->mValue);
    value->mValue = gW->settingValue;
    return Bool(true);
}

// The script state: the two override tables, walked the way lua_next walks one.
struct LuaState {
    int table = 0;
    size_t next = 0;
    bool walking = false;
} gLua;
uint32_t LuaPushString(Obj *, uint32_t *a)
{
    const char *const name = At<const char>(a[0]);
    LogChars(name);
    gLua = {std::strstr(name, "Categories") ? 1 : 0, 0, false};
    return 0;
}
uint32_t LuaType(Obj *, uint32_t *a)
{
    if (!gLua.walking) return gW->luaIsTable[gLua.table] ? 5 : 0;
    const LuaEntry &e = gW->lua[gLua.table][gLua.next - 1];
    return uint32_t(a[0] == uint32_t(-1) ? e.valueType : e.keyType);
}
uint32_t LuaToInteger(Obj *, uint32_t *a)
{
    const LuaEntry &e = gW->lua[gLua.table][gLua.next - 1];
    return uint32_t(a[0] == uint32_t(-1) ? e.value : e.key);
}
uint32_t LuaNext(Obj *, uint32_t *)
{
    gLua.walking = true;
    if (gLua.next >= gW->lua[gLua.table].size()) return 0;
    ++gLua.next;
    return 1;
}
uint32_t ScriptInterface(Obj *, uint32_t *a) { return Ev(a[0]), Supply(a[1], X(xHolder)); }

ObjectNode gNodes[kObjects + 1];
ObjectNode *gObjectHead = nullptr;
uint32_t ObjectList(Obj *, uint32_t *) { return P(&gObjectHead); }
uint32_t Attribute(Obj *self, uint32_t *a) { return self->value[a[0] == 0x3b ? 0 : 1]; }

struct Persons {
    void **begin, **end;
};
void *gPersonSlots[kMembers];
Persons gPersons;

uint32_t HoodByName(Obj *, uint32_t *a) { return LogChars(At<const char>(a[0])), P(&X(xNamedInfo)); }
using SegmentVector = Hood::RefVector;
void LogSegments(const SegmentVector &segments)
{
    Ev(uint32_t(segments.size()));
    for (const auto &segment : segments) Ev(svcfx::Norm(P(segment.Get())));
}
uint32_t SegmentsForGroup(Obj *, uint32_t *a)
{
    Ev(a[0]);
    auto *segments = At<SegmentVector>(a[1]);
    LogSegments(*segments);
    for (uint32_t i = 0; i < gW->segmentCount; ++i)
        segments->push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&X(xSegmentRef + i))));
    return 0;
}
uint32_t SegmentList(Obj *, uint32_t *a)
{
    // FlushRollbackSegments and CommitSegmentsWithBackup take the vector itself.
    LogSegments(*At<const SegmentVector>(a[0]));
    return Bool(true);
}

cRZString gName("a lot package name that does not fit the small buffer");
cRZString gPrefix("N042");

// Puts every fake into the world's first state.
void ConfigureFakes(const World &world)
{
    gW = const_cast<World *>(&world);
    const World &w = world;
    gLua = {};
    svcfx::ResetAll();
    for (unsigned i = 0; i < kExtras; ++i) {
        X(i).Reset(1000 + i);
        svcfx::AddRange(&X(i), sizeof(Obj), 0x02000000 + i * 0x1000);
    }

    On(X(xServer), &cIGZMessageServer2::MessageSend, "x", Bool(true), &MessageArgument);
    On(X(xServer), &cIGZMessageServer2::MessagePost, "xd", Bool(true), &MessageArgument);

    Obj &g = X(xGlobals);
    On(g, &cITSGlobals::GetNeighborhood, "", w.hasHood ? P(&X(xHood)) : 0);
    On(g, &cITSGlobals::GetFamilyManager, "", w.hasFamilies ? P(&X(xFamilyMgr)) : 0);
    On(g, &cITSGlobals::GetNeighborManager, "", w.hasNeighbors ? P(&X(xNeighborMgr)) : 0);
    On(g, &cITSGlobals::GetNeighborhoodTerrain, "", w.hasTerrain ? P(&X(xTerrain)) : 0);
    On(g, &cITSGlobals::GetSimulator, "", P(&X(xSim)));
    On(g, &cITSGlobals::GetObjectTable, "", P(&X(xObjectTable)));
    On(g, &cITSGlobals::GetObjectDefTable, "", P(&X(xObjectDefTable)));
    On(g, &cITSGlobals::GetLot, "", P(&X(xWorldLot)));
    On(g, &cITSGlobals::GetWantFearService, "", P(&X(xWants)));
    On(g, &cITSGlobals::GetNeighborhoodManager, "", P(&X(xHoodManager)));
    On(g, &cITSGlobals::GetOccupantManager, "", P(&X(xOccupants)));
    On(g, &cITSGlobals::GetObjectTypeAttributes, "", P(&X(xTypeAttributes)));
    On(g, &cITSGlobals::GetNeighborGeneticDataTable, "", w.hasGenetics ? P(&X(xGenetics)) : 0);
    On(g, &cITSGlobals::GetUnidentified84, "", w.hasOther ? P(&X(xUnidentified84)) : 0);
    On(g, &cITSGlobals::GetGameStateController, "", P(&X(xGsc)));

    Obj &gsc = X(xGsc);
    using Gsc = cITSGameStateController;
    On(gsc, &Gsc::GetModeId, "", w.modeId);
    On(gsc, &Gsc::GetNeighborhoodInfo, "", P(&X(xCurrentInfo)));
    On(gsc, &Gsc::GetSeasonController, "", P(&X(xSeason)));
    On(gsc, &Gsc::CurrentLot, "", w.hasCurrentLot ? P(&X(xLot)) : 0);
    On(gsc, &Gsc::GetCurrentLotInfo, "", P(&X(xLot)));
    On(gsc, &Gsc::GetActiveFamily, "", w.hasActive ? P(&X(xFamily)) : 0);
    On(gsc, &Gsc::GetCurrentFamily, "", w.hasCurrentFamily ? P(&X(xFamily)) : 0);
    On(gsc, &Gsc::IsCommunityLot, "", Bool(w.community));
    On(gsc, &Gsc::IsCasLot, "", Bool(w.casLot));
    On(gsc, &Gsc::ShouldDeferLoadStep, "", Bool(w.deferStep));
    On(gsc, &Gsc::CanResetNeighborhood, "", Bool(w.canReset));
    On(gsc, &Gsc::GetPersistContext, "d", w.hasContext ? P(&X(xContext)) : 0);
    On(X(xContext), &cITSPersistContext::Save, "dd", Bool(true));

    for (unsigned i = 0; i < kLots; ++i) {
        Obj &lot = X(xLot + i);
        Obj &base = X(xBase + i);
        lot.value[0] = uint32_t(w.originX[i]);
        lot.value[1] = uint32_t(w.originY[i]);
        base.value[1] = w.baseType[i];
        base.value[2] = w.lotClass[i];
        On(lot, &cITSLotInfo::GetBaseLotInfo, "", i || w.hasBase ? P(&base) : 0);
        On(lot, &cITSLotInfo::GetName, "", P(&gName));
        On(lot, &cITSLotInfo::GetOrigin, "pp", 0, &LotOrigin);
        On(lot, &cITSLotInfo::GetLotNumber, "", i == 0 ? w.lotNumber : 100 + i);
        On(lot, &cITSLotInfo::HasLotResources, "", Bool(w.hasResources));
        On(lot, &cITSLotInfo::GetLotType, "", w.lotType[i]);
        On(lot, &cITSLotInfo::GetUnidentified4C, "", w.unowned);
        On(lot, &cITSLotInfo::GetOrCreateExtraInfo, "xd", 0, &ExtraInfo);
        On(lot, &cITSLotInfo::GetLotId, "", 0x777);
        On(lot, &cITSLotInfo::GetConnectionCount, "", uint32_t(w.connections[i]));
        On(lot, &cITSLotInfo::GetConnectionUnidentified0, "d", 0, &ConnectionLot);
        On(lot, &cITSLotInfo::GetConnectionUnidentified1, "d", 0, &ConnectionFamily);
        On(lot, &cITSLotInfo::GetDeferredLotInfo, "", w.hasDeferred ? P(&X(xLot + 1)) : 0);
        On(lot, &cITSLotInfo::AsSerializable, "", P(&X(xLotData)));

        using Base = cITSBaseLotInfo;
        On(base, &Base::GetSize, "pp", 0, &BaseSize);
        On(base, &Base::SetLotType, "d", 0, &SetType);
        On(base, &Base::GetLotType, "", 0, &BaseType);
        On(base, &Base::SetHeights, "x", 0, &BaseHeights);
        On(base, &Base::MarkChanged, "d");
        On(base, &Base::ClearFlags, "d");
        On(base, &Base::HasFlags, "d", Bool(w.baseFlag10));
        On(base, &Base::AsSerializable, "", P(&X(xLotData)));
        On(base, &Base::GetLotClass, "", 0, &LotClass);
        On(base, &Base::SetLotClass, "dd", 0, &SetClass);
    }

    for (unsigned i = 0; i < kFamilies; ++i) {
        Obj &family = X(xFamily + i);
        using Fam = cITSFamily;
        On(family, &Fam::CountMembers, "d", w.memberCount);
        On(family, &Fam::GetMemberId, "d", 0, &MemberId);
        On(family, &Fam::GetFamilyId, "", w.familyId);
        On(family, &Fam::SetHomeLot, "d");
        On(family, &Fam::SetFunds, "d");
        On(family, &Fam::SetField70, "d");
        On(family, &Fam::GetHomeLotWorth, "", w.worth[i]);
    }
    Obj &families = X(xFamilyMgr);
    On(families, &cITSFamilyManager::Save, "", 1);
    On(families, &cITSFamilyManager::FindFamilyByLot, "d", w.familyLotFound ? P(&X(xFamily)) : 0);
    On(families, &cITSFamilyManager::GetFamily, "d", 0, &Family);

    Obj &hood = X(xHood);
    using Nbh = cITSNeighborhood;
    On(hood, &Nbh::GetSecondOwner, "", P(&X(xGroupData)));
    On(hood, &Nbh::GetPersistResource, "", P(&X(xLoadedPersist)));
    On(hood, &Nbh::RemoveLotReferences, "d", 1);
    On(hood, &Nbh::SaveLot, "p", 1);
    On(hood, &Nbh::ValidateInventories, "");
    On(hood, &Nbh::RewindLots, "", 0, &RewindLots);
    On(hood, &Nbh::NextLot, "", 0, &NextLot);
    On(hood, &Nbh::GetLot, "d", 0, &LotByNumber);
    On(hood, &Nbh::CopyPersonToNeighbor, "p");

    Obj &neighbors = X(xNeighborMgr);
    On(neighbors, &cITSNeighborManager::Save, "d", 1);
    On(neighbors, &cITSNeighborManager::IsDirty, "", Bool(w.neighborsDirty));
    On(neighbors, &cITSNeighborManager::FindNeighborByKey, "d", 0, &Neighbor);
    for (unsigned i = 0; i < kMembers; ++i) {
        On(X(xNeighbor + i), &cITSNeighbor::GetPersonData, "", w.personFound[i] ? P(&X(xPersonData + i)) : 0);
        Obj &person = X(xPersonData + i);
        On(person, &ifaces::NbrPersonData::GetKindInfo, "", P(&X(xKindInfo)));
        On(person, &ifaces::NbrPersonData::GetOwnerInfo, "", P(&X(xOwnerInfo + i)));
        person.Set(54, "", w.linkFound[i] ? P(&X(xLink)) : 0);
        On(X(xOwnerInfo + i), &ifaces::NbrOwnerInfo::GetValue, "", w.group[i]);
        gPersonSlots[i] = w.personPresent[i] ? &X(xPerson + i) : nullptr;
    }
    gPersons = {gPersonSlots, gPersonSlots + kMembers};
    On(X(xKindInfo), &ifaces::NbrKindInfo::GetKind, "d", w.kind);
    X(xLink).Set(4, "pd");

    Obj &sim = X(xSim);
    On(sim, &cITSSimulator::GetGlobal, "d", w.lotGlobal);
    On(sim, &cITSSimulator::SetGlobal, "dd");
    On(sim, &cITSSimulator::GetFamilyFunds, "", uint32_t(w.funds));
    On(sim, &cITSSimulator::SetActiveFamilyFunds, "d");
    On(sim, &cITSSimulator::ResetSimulationState, "");

    Obj &table = X(xObjectTable);
    On(table, &ifaces::GscObjectTable::GetObjectList, "", 0, &ObjectList);
    On(table, &ifaces::GscObjectTable::RefreshEditorObjectsA, "ddddd");
    On(table, &ifaces::GscObjectTable::GetPersonsVector, "", P(&gPersons));
    table.Set(5, "p"); // SaveObjects
    ObjectNode *const head = &gNodes[kObjects];
    ObjectNode *last = head;
    for (uint32_t i = 0; i < w.objectCount; ++i) {
        Obj &object = X(xObject + i);
        object.value[0] = w.attribute[i][0];
        object.value[1] = w.attribute[i][1];
        On(object, &ifaces::cTSObject::GetAttribute, "d", 0, &Attribute);
        gNodes[i] = {head, last, &object};
        last->next = &gNodes[i];
        last = &gNodes[i];
    }
    last->next = head;
    gObjectHead = head;

    Obj &persist = X(xPersist);
    using Persist = cITSPersistSystem;
    On(persist, &Persist::GetResource, "xdxdd", 0, &GetOutfit);
    On(persist, &Persist::SaveResource, "pd", 1);
    On(persist, &Persist::DeleteResource, "x", 0, &KeyArgument);
    On(persist, &Persist::FindSegment, "xdx", 0, &FindSegment);
    On(persist, &Persist::ListKeys, "xdd", 0, &ListKeys);
    On(persist, &Persist::CreateRecord, "dx", 0, &CreateRecord);
    On(persist, &Persist::CommitRecordToFileRef, "xxxxx", 0, &CommitRecord);
    On(persist, &Persist::WriteResourceToFileRef, "ppd", 1);
    On(persist, &Persist::GetSegmentsForGroup, "dx", 0, &SegmentsForGroup);
    On(persist, &Persist::FlushRollbackSegments, "x", 0, &SegmentList);
    On(persist, &Persist::CommitSegmentsWithBackup, "xd", 0, &SegmentList);
    On(X(xSegment), &cIGZPersistDBSegment::DeleteRecord, "x", Bool(true), &KeyArgument);
    On(X(xSegment), &cIGZPersistDBSegment::Flush, "", 1);

    On(X(xRecord), &cITSPersistDBRecord::GetOStream, "", P(&X(xStream)));
    On(X(xLotData), &cIGZSerializable::Write, "p", Bool(true));

    for (unsigned i : {xLotFile, xConnectedFile}) {
        On(X(i), &cITSObjectFileRef::BindFile, "pd", w.fileBusy ? 5 : 0);
        On(X(i), &cITSObjectFileRef::GetGroup, "", 0x3000 + i);
    }
    On(X(xWorldDB), &nTSWorld::cIWorldDB::Save, "pd", Bool(true));
    X(xWorldDB).table[SlotIndex(&nTSWorld::cIWorldDB::GetGroundElevation)] = reinterpret_cast<void *>(&Elevation);

    On(X(xSaveInfo), &cITSSaveGameInfo::Fill, "");
    On(X(xSaveInfo), &cITSSaveGameInfo::Save, "dd", Bool(true));
    On(X(xCom), static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject), "ddx", 0, &ClassObject);
    // The flag is a byte: the rest of its stack word is whatever the caller had there.
    On(X(xWants), &cITSWantSimulator::SaveAllSims, "x", 1, [](Obj *, uint32_t *a) -> uint32_t { return Ev(a[0] & 0xff), 1; });
    On(X(xTerrain), &cITSNHoodTerrain::Save, "", 1);
    On(X(xTerrain), &cITSNHoodTerrain::ImportHeights, "p");
    On(X(xSeason), &cITSNeighborhoodInfo::GetRecord, "x", 0, &SeasonRecord);
    X(xHoodRecord).Set(16, "pd"); // AddLotExtraInfo
    On(X(xSettings), &ifaces::cIGZPropertySetString::GetPropertyValue, "xx", 0, &SettingValue);

    Obj &dialogs = X(xDialogs);
    dialogs.Set(5, "", Bool(w.canSave));
    dialogs.Set(6, "", Bool(w.discarding));
    dialogs.Set(7, "p");
    dialogs.Set(23, "", w.dialogState);
    dialogs.Set(45, "ddd", P(&X(xButtons)));
    dialogs.Set(47, "", w.hasPreview ? P(&X(xPreview)) : 0);
    dialogs.Set(82, "xp", 0, [](Obj *, uint32_t *a) {
        LogChars(At<const cIGZString>(a[0])->ToChar());
        return gW->choice;
    });
    X(xPreview).Set(7, "");
    On(X(xResourceManager), &cIGZPersistResourceManager::GetResource, "xdxdd", 0, &NoResource);
    On(X(xReply), &cIGZMessage2Standard::GetType, "", w.replyType);
    On(X(xReply), &cIGZMessage2Standard::SetData1, "d");
    On(X(xReply), &cIGZMessage2Standard::SetData2, "d");
    On(X(xCompletion), &cIGZMessage2Standard::SetData2, "d");
    X(xReplySource).Set(0, "dx", 0, &QueryReply);
    X(xRequest).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Ev(a[0]), Bool(false); });

    X(xScriptOwner).Set(67, "", P(&X(xParser)));
    X(xParser).Set(14, "dx", 0, &ScriptInterface);
    X(xHolder).Set(3, "", P(&X(xLua)));
    Obj &lua = X(xLua);
    lua.Set(14, "", 4);
    lua.Set(19, "d");
    lua.Set(24, "d", 0, &LuaType);
    lua.Set(41, "d", 0, &LuaToInteger);
    lua.Set(50, "");
    lua.Set(53, "x", 0, &LuaPushString);
    lua.Set(59, "d");
    lua.Set(82, "d", 0, &LuaNext);

    // The neighbourhood save.
    On(X(xHoodManager), &cITSNeighborhoodManager::GetByName, "x", 0, &HoodByName);
    On(X(xCurrentInfo), &cITSNeighborhoodInfo::GetFilePrefix, "", P(&gPrefix));
    On(X(xNamedInfo), &cITSNeighborhoodInfo::AsPersistResource, "", P(&X(xNamedPersist)));
    On(X(xNamedPersist), &cIGZPersistResource::GetGroup, "", w.namedGroup);
    On(X(xLoadedPersist), &cIGZPersistResource::GetGroup, "", w.loadedGroup);
    On(X(xGroupData), &cITSNeighborhoodGroupData::Flush, "");
    On(X(xOccupants), &cITSNHoodOccupantManager::Save, "", 1);
    On(X(xTypeAttributes), &cITSObjectTypeAttributeManager::Save, "", 1);
    On(X(xTypeAttributes), &cITSObjectTypeAttributeManager::GetPersistFace, "", P(&X(xTypePersist)));
    On(X(xTypePersist), &cIGZPersistResource::GetGroup, "", 0x9999);
    On(X(xSgSystem), &nTSSG::cITSSGSystem::SaveEntry, "dx", 0,
       [](Obj *, uint32_t *a) { return LogChars(At<const char>(a[1])), Bool(true); });
    On(X(xGenetics), &cITSNeighborGeneticDataTable::IsModified, "", Bool(w.geneticsModified));
    On(X(xGenetics), &cITSNeighborGeneticDataTable::Save, "", 1);
    X(xUnidentified84).Set(5, "", Bool(w.otherModified));
    X(xUnidentified84).Set(16, "");
}

void CaptureRefs(Blob &b)
{
    for (const Obj &o : gExtra) {
        b.push_back(uint32_t(o.refs));
        b.push_back(o.value[0] * 31 + o.value[1] * 7 + o.value[2]);
    }
}

// ---- Stand-ins for free functions of other groups ----

void *__cdecl StandMessageServer() { return &X(xServer); }
void *__cdecl StandGameState() { return &X(xGsc); }
void *__cdecl StandGlobals() { return &X(xGlobals); }
void *__cdecl StandCom() { return &X(xCom); }
void *__cdecl StandDialogs() { return &X(xDialogs); }
void *__cdecl StandScripts() { return &X(xScriptOwner); }
void *__cdecl StandSgState() { return &X(xSgSystem); }
void *__cdecl StandWorldDB() { return &X(xWorldDB); }
bool __cdecl StandHasArchitecture() { return Ev(0x7df930), gW->hasArchitecture; }
ScopedRef *__fastcall StandSettings(ScopedRef *ref)
{
    ++X(xSettings).refs;
    ref->mObject = reinterpret_cast<cIGZUnknown *>(&X(xSettings));
    return ref;
}
bool __cdecl StandBcon(uint32_t guid, uint32_t resourceId, int32_t index, int16_t *out)
{
    Ev(0xbc02);
    Ev(guid);
    Ev(resourceId);
    Ev(uint32_t(index));
    if (!gW->tuningFound[index & 63]) return false;
    *out = gW->tuning[index & 63];
    return true;
}
void LogNotifications(uint32_t which, const MessageIdSet &ids, cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    Ev(which);
    Ev(uint32_t(ids.size()));
    for (uint32_t id : ids) Ev(id);
    Ev(target != nullptr);
    Ev(server != nullptr);
}
void __fastcall StandAdd(MessageIdSet *ids, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    LogNotifications(0x1c0458, *ids, target, server);
}
void __fastcall StandRemove(MessageIdSet *ids, void *, cIGZMessageTarget2 *target, cIGZMessageServer2 *server)
{
    LogNotifications(0x1c081e, *ids, target, server);
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Everything outside the two classes, stood in for while a test runs.
struct Surroundings {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn messageServer{0x9c5a89, &GetCachedMessageServer, &StandMessageServer};
    shape::StandIn gameState{0x20dde0, &GetGameStateController, &StandGameState};
    shape::StandIn tsGlobals{0x20ddfb, &TSGlobals, &StandGlobals};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn dialogs{0x20de51, &GetCachedSingletonB, &StandDialogs};
    shape::StandIn scripts{0x20df6f, &GetCachedSingletonC, &StandScripts};
    shape::StandIn sgState{0x211da3, &nTSSG::GetCachedStateService, &StandSgState};
    shape::StandIn worldDB{0x212e61, &worldsvc::GetWorldDB, &StandWorldDB};
    shape::StandIn architecture{0x7df930, &worldlot::HasLotArchitecture, &StandHasArchitecture};
    shape::StandIn settings{0x1cbaf3, &AcquireSettingsService, &StandSettings};
    shape::StandIn bcon{0x54a290, &LookupObjectBconValue, &StandBcon};
    shape::CodePatch bconCopy{GameAddress<void>(0xc4933f), reinterpret_cast<const void *>(&StandBcon)};
    shape::StandIn addNotifications{0x1c0458, &MessageIdSet::AddNotifications, &StandAdd};
    shape::StandIn removeNotifications{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemove};

    Surroundings()
    {
        globals.Set(svcfx::kPersistCell, &X(xPersist));
        globals.Set(0x10f51a8, &X(xResourceManager));
    }
};

// ---- Running a case on the three sides ----

void CaptureState(Blob &b, const Lot &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    b.push_back(uint32_t(c.mState));
    b.push_back(c.mFlags);
    b.push_back(c.mStartMessage);
    b.push_back(c.mProceed);
    b.push_back(c.mSave);
    for (const void *member :
         {static_cast<const void *>(c.mReply.Get()), static_cast<const void *>(c.mFamilyManager.Get()),
          static_cast<const void *>(c.mSimulator.Get()), static_cast<const void *>(c.mObjectTable.Get()),
          static_cast<const void *>(c.mObjectDefTable.Get()), static_cast<const void *>(c.mLot.Get()),
          static_cast<const void *>(c.mGameStateController.Get()), static_cast<const void *>(c.mPersistSystem.Get()),
          static_cast<const void *>(c.mDialogs.Get()), static_cast<const void *>(c.mNeighborManager.Get()),
          static_cast<const void *>(c.mWorldDB.Get()), static_cast<const void *>(c.mLotFile.Get()),
          static_cast<const void *>(c.mConnectedLotFile.Get()), static_cast<const void *>(c.mUnidentified54.Get())})
        b.push_back(svcfx::Norm(P(member)));
}

void CaptureState(Blob &b, const Hood &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    b.push_back(uint32_t(c.mState));
    b.push_back(c.mSaveFlags);
    b.push_back(c.mSaveFamilies);
    b.push_back(c.mSaveHoodData);
    b.push_back(c.mSaveAnything);
    b.push_back(svcfx::Norm(P(c.mInfo.Get())));
    b.push_back(svcfx::Norm(P(c.mGameStateController.Get())));
    b.push_back(svcfx::Norm(P(c.mCompletion.Get())));
    b.push_back(uint32_t(c.mSegments.size()));
    for (const auto &segment : c.mSegments) b.push_back(svcfx::Norm(P(segment.Get())));
}

template <class T> void Hold(T &member, unsigned fake) { member = reinterpret_cast<decltype(member.Get())>(&X(fake)); }

// The members a running save holds.
void Populate(Lot &c)
{
    Hold(c.mReply, xReply);
    Hold(c.mFamilyManager, xFamilyMgr);
    Hold(c.mSimulator, xSim);
    Hold(c.mObjectTable, xObjectTable);
    Hold(c.mObjectDefTable, xObjectDefTable);
    Hold(c.mLot, xWorldLot);
    Hold(c.mGameStateController, xGsc);
    Hold(c.mPersistSystem, xPersist);
    // cITSSaveLotDialogs is the source file's own view: the holder is one pointer, counted by hand here.
    static_assert(sizeof(c.mDialogs) == sizeof(Obj *));
    Obj *const dialogs = &X(xDialogs);
    ++dialogs->refs;
    std::memcpy(static_cast<void *>(&c.mDialogs), &dialogs, sizeof(dialogs));
    Hold(c.mNeighborManager, xNeighborMgr);
    Hold(c.mWorldDB, xWorldDB);
    Hold(c.mLotFile, xLotFile);
    Hold(c.mConnectedLotFile, xConnectedFile);
}
void Populate(Hood &c)
{
    Hold(c.mInfo, xCurrentInfo);
    Hold(c.mGameStateController, xGsc);
    Hold(c.mCompletion, xCompletion);
}

template <class Ctrl> struct Traits;
template <> struct Traits<Lot> {
    static constexpr uint32_t kConstruct = 0xc44e9b, kDestruct = 0xc44f20, kDeleting = 0xc45062;
    using Adapters = LotA;
};
template <> struct Traits<Hood> {
    static constexpr uint32_t kConstruct = 0xc485fe, kDestruct = 0xc48675, kDeleting = 0xc486ee;
    using Adapters = HoodA;
};

template <class Ctrl> Ctrl *ConstructAt(difftest::Context &ctx, void *mem, int side)
{
    std::memset(mem, 0, sizeof(Ctrl));
    if (side == 0) return ctx.Original<Ctrl *(__thiscall *)(void *)>(Traits<Ctrl>::kConstruct)(mem);
    if (side == 1) return ::new (mem) Ctrl();
    return Traits<Ctrl>::Adapters::Construct(static_cast<Ctrl *>(mem), nullptr);
}
template <class Ctrl> void DestructAt(difftest::Context &ctx, Ctrl *c, int side)
{
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(Traits<Ctrl>::kDestruct)(c);
    else if (side == 1) c->~Ctrl();
    else Traits<Ctrl>::Adapters::Destruct(c, nullptr);
}

// Runs `action` (Ctrl &, side -> a word to compare) on a controller of each side in the same world.
template <class Ctrl, class Prepare, class Action>
void RunCase(difftest::Context &ctx, const char *name, uint32_t seed, const World &world, Prepare &&prepare,
             Action &&action)
{
    Blob blobs[3];
    for (int side = 0; side < 3; ++side) {
        ConfigureFakes(world);
        Blob &b = blobs[side];
        b.reserve(16384);
        alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
        difftest::AllocationCounter alloc;
        Ctrl *c = ConstructAt<Ctrl>(ctx, storage, side);
        prepare(*c);
        svcfx::gEv.clear();

        b.push_back(action(*c, side));
        CaptureState(b, *c);
        FlushEvents(b);
        CaptureRefs(b);
        DestructAt(ctx, c, side);
        alloc.Stop();
        b.push_back(uint32_t(alloc.Blocks()));
        FlushEvents(b);
        CaptureRefs(b);
    }
    svcfx::Same(ctx, blobs[0], blobs[1], (std::string(name) + "(class)").c_str(), seed);
    svcfx::Same(ctx, blobs[0], blobs[2], (std::string(name) + "(adapter)").c_str(), seed);
}

// Calls the original at `rva`, the member or its adapter.
template <class R, class C, class... Args>
R Invoke(difftest::Context &ctx, uint32_t rva, R (C::*member)(Args...), R(__fastcall *adapter)(C *, void *, Args...),
         C &c, int side, Args... args)
{
    if (side == 0) return ctx.Original<R(__thiscall *)(void *, Args...)>(rva)(&c, args...);
    if (side == 1) return (c.*member)(args...);
    return adapter(&c, nullptr, args...);
}

template <class Ctrl> void Lifecycle(difftest::Context &ctx, const char *name)
{
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 24; ++seed) {
        const World world = MakeWorld(seed);
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes(world);
            Blob &b = blobs[side];
            b.reserve(16384);
            difftest::AllocationCounter alloc;
            void *raw = ::operator new(sizeof(Ctrl));
            Ctrl *c = ConstructAt<Ctrl>(ctx, raw, side);
            if (!vtpair::IsTableOf(vtpair::WordAt(c, 0), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                   Ctrl::kOriginalVTable))
                ctx.Fail("%s: vtable pair mismatch", name);
            CaptureState(b, *c);

            void *const untouched = reinterpret_cast<void *>(uintptr_t(0x11111111));
            for (uint32_t iid : {1u, 0x452294aau, 0u, 0xdeadbeefu}) {
                void *out = untouched;
                const bool ok =
                    side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0xc3e271)(c, iid, &out)
                              : c->QueryInterface(iid, &out);
                b.push_back(ok);
                b.push_back(out == c ? 1 : out == untouched ? 2 : 3);
                b.push_back(c->mRefCount);
            }
            b.push_back(side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x148fb0)(c) : c->AddRef());
            b.push_back(side == 0 ? ctx.Original<bool(__thiscall *)(void *)>(0xc3de9a)(c) : c->Init());
            if constexpr (std::is_same_v<Ctrl, Lot>) {
                if (seed % 2) Populate(*c);
                b.push_back(side == 0   ? ctx.Original<bool(__thiscall *)(void *)>(0xc46a21)(c)
                            : side == 1 ? c->Shutdown()
                                        : LotA::Shutdown(c, nullptr));
                CaptureState(b, *c);
            } else {
                b.push_back(side == 0 ? ctx.Original<bool(__thiscall *)(void *)>(0xc3fcfc)(c) : c->Shutdown());
            }
            Populate(*c);
            if constexpr (std::is_same_v<Ctrl, Lot>) Hold(c->mUnidentified54, xExtra);
            else
                c->mSegments.push_back(
                    cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&X(xSegmentRef))));

            switch (seed % 3) {
            case 0:
                for (uint32_t refs = c->mRefCount; refs;) {
                    refs = side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x2c1150)(c) : c->Release();
                    b.push_back(refs);
                }
                break;
            case 1:
                if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(Traits<Ctrl>::kDeleting)(c, 1);
                else if (side == 1) delete c;
                else Traits<Ctrl>::Adapters::DeletingDestructor(c, nullptr, 1);
                break;
            default: {
                void *result = c;
                if (side == 0)
                    result = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(Traits<Ctrl>::kDeleting)(c, 0);
                else if (side == 1) c->~Ctrl();
                else result = Traits<Ctrl>::Adapters::DeletingDestructor(c, nullptr, 0);
                b.push_back(result == raw);
                if (seed % 2) { // the destructor body on its own
                    c = ConstructAt<Ctrl>(ctx, raw, side);
                    Populate(*c);
                    DestructAt(ctx, c, side);
                }
                ::operator delete(raw);
            }
            }
            alloc.Stop();
            b.push_back(uint32_t(alloc.Blocks()));
            FlushEvents(b);
            CaptureRefs(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], (std::string(name) + "(class)").c_str(), seed);
        svcfx::Same(ctx, blobs[0], blobs[2], (std::string(name) + "(adapter)").c_str(), seed);
    }
}

// A request message of the given type, with the data words and object the seed picks.
void FillRequest(cRZMessage2Standard &request, uint32_t type, uint32_t which, uint32_t flags, uint32_t data2,
                 void *object)
{
    request.SetType(type);
    if (which & 1) request.SetData1(flags);
    if (which & 2) request.SetData2(data2);
    if (which & 4) request.SetData4(P(&X(xCompletion)));
    if (which & 8) request.SetIGZUnknown(static_cast<cIGZUnknown *>(object));
}

} // namespace savectl_test

DIFF_TEST(SaveController_Lot_Lifecycle, 0xc44e9b)
{
    savectl_test::Lifecycle<cTSSaveLotController>(ctx, "Lot lifecycle");
}

DIFF_TEST(SaveController_Neighborhood_Lifecycle, 0xc485fe)
{
    savectl_test::Lifecycle<cTSSaveNeighborhoodController>(ctx, "Neighborhood lifecycle");
}

DIFF_TEST(SaveController_Lot_DoMessage, 0xc4539f)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 800; ++seed) {
        World world = MakeWorld(seed);
        std::mt19937 r(seed * 977 + 5);
        const uint32_t types[] = {Lot::kMsgSaveLot, Lot::kMsgSaveLot, Lot::kMsgSaveLot, Lot::kMsgSaveLotStep, 0x1234};
        const uint32_t type = types[r() % 5];
        const uint32_t which = r() % 3 ? 11 : r() % 16;
        const uint32_t flags = (r() % 2 ? Lot::kFlagAllowBusy : 0) | (r() % 16);
        const uint32_t data2 = r();
        const int32_t state = r() % 3 ? 0 : int32_t(r() % 24);
        RunCase<Lot>(
            ctx, "Lot DoMessage", seed, world,
            [&](Lot &c) {
                if (type == Lot::kMsgSaveLotStep) Populate(c);
                c.mState = state;
            },
            [&](Lot &c, int side) -> uint32_t {
                cRZMessage2Standard *const request = new cRZMessage2Standard;
                request->AddRef();
                FillRequest(*request, type, which, flags, data2, &X(xReplySource));
                void *message = static_cast<cIGZUnknown *>(request);
                if (seed % 31 == 0) message = nullptr;
                if (seed % 31 == 1) message = &X(xRequest);
                const bool result = Invoke(ctx, 0xc4539f, &Lot::DoMessage, &LotA::DoMessage, c, side, message);
                Ev(request->mRefCount);
                request->Release();
                return result;
            });
    }
}

DIFF_TEST(SaveController_Lot_StartSave, 0xc46aa2)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const World world = MakeWorld(seed);
        RunCase<Lot>(
            ctx, "Lot StartSave", seed, world,
            [&](Lot &c) {
                if (seed % 2) Populate(c);
                c.mState = 5;
                c.mProceed = c.mSave = true;
            },
            [&](Lot &c, int side) {
                auto *reply = reinterpret_cast<cIGZMessage2Standard *>(seed % 3 ? &X(xReply) : nullptr);
                Invoke(ctx, 0xc46aa2, &Lot::StartSave, &LotA::StartSave, c, side, seed * 7 + 1, seed * 11 + 3, reply);
                return 0u;
            });
    }
}

DIFF_TEST(SaveController_Lot_Step, 0xc45a3d)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (int32_t state = -1; state <= 0x17; ++state) {
        const uint32_t count = state == 0 || state == 0xf ? 600 : state == 5 || state == 0xa || state == 0x12 ? 300 : 80;
        for (uint32_t seed = 0; seed < count; ++seed) {
            World world = MakeWorld(seed * 29 + uint32_t(state + 1));
            if ((state == 0xa || state == 0xf) && seed % 7 == 3) world.hasBase = false;
            if (state == 0xc) world.hasCurrentLot = true; // 0xc46255 uses it unchecked
            std::mt19937 r(seed * 131 + uint32_t(state));
            const uint32_t flags = r() & 0x80f;
            const uint32_t startMessage = r() % 3 == 0 ? 0 : r() % 2 ? 0x4f5e7fde : 0x1111;
            const bool proceed = r() % 2 != 0, save = r() % 2 != 0, noLot = r() % 6 == 0;
            char name[40];
            std::snprintf(name, sizeof(name), "Lot Step state %d", state);
            RunCase<Lot>(
                ctx, name, seed, world,
                [&](Lot &c) {
                    Populate(c);
                    if (noLot) c.mLot = nullptr;
                    c.mState = state;
                    c.mFlags = flags;
                    c.mStartMessage = startMessage;
                    c.mProceed = proceed;
                    c.mSave = save;
                },
                [&](Lot &c, int side) -> uint32_t {
                    return Invoke(ctx, 0xc45a3d, &Lot::Step, &LotA::Step, c, side);
                });
        }
    }
}

DIFF_TEST(SaveController_Lot_Advance, 0xc45168)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        const World world = MakeWorld(seed);
        RunCase<Lot>(
            ctx, "Lot Advance", seed, world,
            [&](Lot &c) {
                Populate(c);
                if (seed % 5 == 0) c.mReply = nullptr;
                const int32_t states[] = {Lot::kStateFinish, 1, 4, 0x13, 7};
                c.mState = states[seed % 5 == 0 ? 0 : seed / 2 % 5];
                c.mFlags = seed * 3;
                c.mProceed = (seed & 8) != 0;
                c.mSave = (seed & 16) != 0;
            },
            [&](Lot &c, int side) { return Invoke(ctx, 0xc45168, &Lot::Advance, &LotA::Advance, c, side), 0u; });
    }
}

DIFF_TEST(SaveController_Lot_PostValue, 0xc45577)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 8; ++seed) {
        const World world = MakeWorld(seed);
        RunCase<Lot>(
            ctx, "Lot PostValue", seed, world, [](Lot &) {},
            [&](Lot &c, int side) {
                Invoke(ctx, 0xc45577, &Lot::PostValue, &LotA::PostValue, c, side, seed % 4 ? seed * 5 : 0u,
                       seed * 9 + 2);
                return 0u;
            });
    }
}

DIFF_TEST(SaveController_Lot_SaveConnectedLots, 0xc45081)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        World world = MakeWorld(seed);
        if (seed % 3) world.baseType[0] = 9;
        RunCase<Lot>(
            ctx, "Lot SaveConnectedLots", seed, world,
            [&](Lot &c) {
                Populate(c);
                if (seed % 2) c.mConnectedLotFile = nullptr;
            },
            [&](Lot &c, int side) {
                return Invoke(ctx, 0xc45081, &Lot::SaveConnectedLots, &LotA::SaveConnectedLots, c, side), 0u;
            });
    }
}

DIFF_TEST(SaveController_Lot_ComputeLotValue, 0xc45601)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const World world = MakeWorld(seed);
        RunCase<Lot>(
            ctx, "Lot ComputeLotValue", seed, world, [](Lot &c) { Populate(c); },
            [&](Lot &c, int side) -> uint32_t {
                auto *base = reinterpret_cast<cITSBaseLotInfo *>(&X(xBase));
                return uint32_t(Invoke(ctx, 0xc45601, &Lot::ComputeLotValue, &LotA::ComputeLotValue, c, side, base,
                                       int32_t(seed), int32_t(seed % 7 * 10), int32_t(seed % 5 * 10),
                                       int32_t(seed % 300) - 100, int32_t(seed % 90) - 20));
            });
    }
}

DIFF_TEST(SaveController_SaveDialogButtons, 0xc45a03)
{
    ++ctx.cases;
    const auto original = ctx.Original<uint32_t(__cdecl *)()>(0xc45a03);
    if (original() != cTSSaveLotControllerAdapters::SaveDialogButtons()) ctx.Fail("SaveDialogButtons differs");
}

DIFF_TEST(SaveController_LotGridDistance, 0xc49409)
{
    std::mt19937 r(4);
    const auto original = ctx.Original<float(__cdecl *)(int32_t, int32_t, int32_t, int32_t)>(0xc49409);
    for (uint32_t i = 0; i < 4000; ++i) {
        int32_t v[4];
        for (int32_t &x : v) x = i % 2 ? int32_t(r()) : int32_t(r() % 200) - 100;
        const float a = original(v[0], v[1], v[2], v[3]);
        const float b = lotsave::LotGridDistance(v[0], v[1], v[2], v[3]);
        ++ctx.cases;
        if (std::memcmp(&a, &b, 4) != 0) ctx.Fail("LotGridDistance(%d, %d, %d, %d)", v[0], v[1], v[2], v[3]);
    }
}

DIFF_TEST(SaveController_LotFunctions, 0xc4950e)
{
    using namespace savectl_test;
    Surroundings surroundings;
    const auto unowned = ctx.Original<bool(__cdecl *)(cITSLotInfo *)>(0xc494b9);
    const auto adjust = ctx.Original<uint32_t(__cdecl *)(uint32_t, int32_t, int32_t)>(0xc4950e);
    const auto flags = ctx.Original<void(__cdecl *)(cITSLotInfo *, uint32_t)>(0xc4969c);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        World world = MakeWorld(seed);
        std::mt19937 r(seed * 331 + 1);
        if (seed % 2) world.baseType[0] = r() % 2 ? 9 : 1;
        // The lot class limits are products of two tuning values: plant values on them.
        const int indexA = world.baseType[0] == 9 ? 0x13 : world.baseType[0] == 1 ? 0x1d : 4;
        const int indexB = world.baseType[0] == 9 ? 0x10 : world.baseType[0] == 1 ? 0x1a : 1;
        uint32_t value = r() % 4000;
        const uint32_t upper = uint32_t((world.tuningFound[indexA] ? world.tuning[indexA] : 1) *
                                        (world.tuningFound[indexB] ? world.tuning[indexB] : 0));
        const uint32_t lower = uint32_t((world.tuningFound[indexA - 1] ? world.tuning[indexA - 1] : 1) *
                                        (world.tuningFound[indexB - 1] ? world.tuning[indexB - 1] : 0));
        if (seed % 5 == 1) value = upper;
        if (seed % 5 == 2) value = lower;
        if (seed % 5 == 3) value = upper - 1;
        const int32_t x = int32_t(r() % 9) - 4, y = int32_t(r() % 9) - 4;
        // And a range on a lot's squared distance.
        if (world.lotCount && seed % 3 == 0) {
            const int32_t dx = x - world.originX[0], dy = y - world.originY[0];
            world.tuning[0xc] = int16_t(dx * dx + dy * dy + int32_t(seed % 2));
        }
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ConfigureFakes(world);
            Blob &b = blobs[side];
            auto *lot = reinterpret_cast<cITSLotInfo *>(seed % 17 ? &X(xLot) : nullptr);
            b.push_back(side == 0 ? unowned(lot) : lotsave::IsUnoccupiedUnownedLot(lot));
            b.push_back(side == 0 ? adjust(value, x, y) : lotsave::AdjustLotClassValue(value, x, y));
            if (world.hasBase) {
                auto *current = reinterpret_cast<cITSLotInfo *>(&X(xLot));
                if (side == 0) flags(current, value);
                else lotsave::UpdateLotClassFlags(current, value);
            }
            FlushEvents(b);
            CaptureRefs(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "lot functions", seed);
    }
}

DIFF_TEST(SaveController_Neighborhood_DoMessage, 0xc4885e)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        World world = MakeWorld(seed);
        world.hasFamilies = true; // 0xc48d05 calls through the family manager unchecked
        std::mt19937 r(seed * 613 + 9);
        const uint32_t types[] = {Hood::kMsgSaveNeighborhood, Hood::kMsgSaveNeighborhood,
                                  Hood::kMsgSaveNeighborhoodStep, 0x1234};
        const uint32_t type = types[r() % 4];
        const uint32_t which = r() % 2 ? 13 : r() % 16;
        const uint32_t flags = r() % 4;
        const int32_t state = r() % 2 ? int32_t(r() % 8) : r() % 2 ? 6 : 0;
        RunCase<Hood>(
            ctx, "Neighborhood DoMessage", seed, world,
            [&](Hood &c) {
                if (type == Hood::kMsgSaveNeighborhoodStep) Populate(c);
                c.mState = state;
                X(xCompletion).refs += 1; // the reference the request hands over
                X(xReplySource).Set(0, "dx", 0, [](Obj *, uint32_t *a) {
                    Ev(a[0]);
                    return Supply(a[1], X(xCurrentInfo));
                });
            },
            [&](Hood &c, int side) -> uint32_t {
                cRZMessage2Standard *const request = new cRZMessage2Standard;
                request->AddRef();
                FillRequest(*request, type, which, flags, 0, &X(xReplySource));
                void *message = static_cast<cIGZUnknown *>(request);
                if (seed % 31 == 0) message = nullptr;
                if (seed % 31 == 1) message = &X(xRequest);
                const bool result = Invoke(ctx, 0xc4885e, &Hood::DoMessage, &HoodA::DoMessage, c, side, message);
                Ev(request->mRefCount);
                request->Release();
                return result;
            });
    }
}

DIFF_TEST(SaveController_Neighborhood_Accessors, 0xc489bc)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (int32_t state = -1; state < 8; ++state) {
        const World world = MakeWorld(uint32_t(state + 1));
        RunCase<Hood>(
            ctx, "Neighborhood accessors", uint32_t(state + 1), world,
            [&](Hood &c) {
                if (state % 2) Hold(c.mGameStateController, xContext);
                c.mState = state;
            },
            [&](Hood &c, int side) -> uint32_t {
                const bool saving = Invoke(ctx, 0xc489d6, reinterpret_cast<bool (Hood::*)()>(&Hood::IsSaving),
                                           &HoodA::IsSaving, c, side);
                cITSGameStateController *const gsc = Invoke(ctx, 0xc489bc, &Hood::GameStateController,
                                                            &HoodA::GameStateController, c, side);
                Ev(svcfx::Norm(P(gsc)));
                return saving;
            });
    }
}

DIFF_TEST(SaveController_Neighborhood_StartSave, 0xc48dca)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 64; ++seed) {
        const World world = MakeWorld(seed);
        RunCase<Hood>(
            ctx, "Neighborhood StartSave", seed, world,
            [&](Hood &c) {
                if (seed & 4) Populate(c);
                c.mState = 3;
                c.mSaveAnything = c.mSaveFamilies = c.mSaveHoodData = (seed & 8) != 0;
            },
            [&](Hood &c, int side) {
                auto *info = reinterpret_cast<cITSNeighborhoodInfo *>(seed & 16 ? &X(xSeason) : nullptr);
                auto *completion = reinterpret_cast<cIGZMessage2Standard *>(seed & 32 ? &X(xCompletion) : nullptr);
                Invoke(ctx, 0xc48dca, &Hood::StartSave, &HoodA::StartSave, c, side, seed % 4 | (seed & 8), info,
                       completion);
                return 0u;
            });
    }
}

DIFF_TEST(SaveController_Neighborhood_Advance, 0xc4870d)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 120; ++seed) {
        World world = MakeWorld(seed);
        world.hasFamilies = true; // 0xc48d05 calls through the family manager unchecked
        RunCase<Hood>(
            ctx, "Neighborhood Advance", seed, world,
            [&](Hood &c) {
                Populate(c);
                if (seed % 5 == 0) c.mCompletion = nullptr;
                // State 0 does nothing and goes on; state 6 finishes; 2 goes on after its work.
                const int32_t states[] = {0, 6, 2, 7};
                c.mState = states[seed / 2 % 4];
            },
            [&](Hood &c, int side) {
                return Invoke(ctx, 0xc4870d, &Hood::Advance, &HoodA::Advance, c, side), 0u;
            });
    }
}

DIFF_TEST(SaveController_Neighborhood_Step, 0xc489e8)
{
    using namespace savectl_test;
    Surroundings surroundings;
    for (int32_t state = -1; state <= 7; ++state) {
        for (uint32_t seed = 0; seed < 250; ++seed) {
            World world = MakeWorld(seed * 13 + uint32_t(state + 1));
            world.hasHood = true;
            world.hasFamilies = true;
            world.hasTerrain = true;
            // The original calls these without a null check when families are saved.
            const bool families = (seed & 1) != 0;
            if (families) world.hasGenetics = world.hasOther = world.hasNeighbors = true;
            char name[40];
            std::snprintf(name, sizeof(name), "Neighborhood Step state %d", state);
            RunCase<Hood>(
                ctx, name, seed, world,
                [&](Hood &c) {
                    Populate(c);
                    c.mState = state;
                    c.mSaveFamilies = families;
                    c.mSaveHoodData = (seed & 2) != 0;
                    if (seed & 4)
                        c.mSegments.push_back(
                            cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&X(xSegment))));
                },
                [&](Hood &c, int side) -> uint32_t {
                    return Invoke(ctx, 0xc489e8, &Hood::Step, &HoodA::Step, c, side);
                });
        }
    }
}

// 0xc4933f, the second copy of LookupObjectBconValue (0x54a290): the object definition table's record, its tuning
// source's table (slot 29), the table's count (slot 9) and value (slot 11).
DIFF_TEST(SaveController_BconValueCopy, 0xc4933f)
{
    using namespace savectl_test;
    svcfx::Globals globals;
    shape::StandIn tsGlobals{0x20ddfb, &TSGlobals, &StandGlobals};
    const auto original = ctx.Original<uint8_t(__cdecl *)(uint32_t, uint32_t, int32_t, int16_t *)>(0xc4933f);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const World world = MakeWorld(seed);
        std::mt19937 r(seed * 71 + 3);
        const bool hasRecord = r() % 4 != 0, hasTable = r() % 4 != 0;
        const int32_t count = int32_t(r() % 5);
        const int32_t index = int32_t(r() % 9) - 2;
        const uint32_t guid = r(), resource = r() & 0xffff, value = r();
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ConfigureFakes(world);
            X(xObjectDefTable).Set(14, "d", hasRecord ? P(&X(xWorldLot)) : 0);
            X(xWorldLot).Set(18, "", P(&X(xExtra)));
            X(xExtra).value[0] = hasTable;
            X(xExtra).Set(29, "ddx", 0, [](Obj *self, uint32_t *a) {
                return self->value[0] ? Supply(a[2], X(xOutfit)) : Bool(false);
            });
            X(xOutfit).Set(9, "", uint32_t(count));
            X(xOutfit).Set(11, "d", value);
            Blob &b = blobs[side];
            int16_t out = 0x1234;
            const bool found = side == 0 ? original(guid, resource, index, &out) != 0
                                         : LookupObjectBconValue(guid, resource, index, &out);
            b.push_back(found);
            b.push_back(uint16_t(out));
            FlushEvents(b);
            CaptureRefs(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "BconValue copy", seed);
    }
}
