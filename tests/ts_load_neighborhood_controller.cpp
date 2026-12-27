// cTSLoadNeighborhoodController differential tests (lane 261216zh):
//   - Lifecycle: constructor (0xc46be5), destructor (0xc46c58), deleting destructor (0xc46d3b), and the folded slots
//     QueryInterface (0xc3e271), AddRef (0x148fb0), Release (0x2c1150), Init (0xc3de9a), Shutdown (0xc3fcfc).
//   - DoMessage (0xc4706d), StartLoad (0xc47efc), Step (0xc46ee9) and every state of StepStateMachine (0xc471da).
//   - ApplyNeighborhoodWeather (0xc49442), RemoveMissingExpansionContent (0xc46d5a), each expansion's own function and
//     their three helpers.
//
// Also registers the class's vtable pair (0xe9a05c at +0).
//
// Every case runs the original, the class and its adapter in the same world of fakes: the world is drawn from the seed
// once, and each side starts from it afresh. Our own methods are never stood in for, so a case covers what its method
// calls in the class too; only free functions of other groups are.
//
// Narrowings:
//   - 0xc46be5 (constructor) leaves +0x10..+0x18 and +0x20..+0x28 uninitialised; our class zeroes them. The tests
//     construct in zeroed memory on every side.
//   - 0xc471da (StepStateMachine) constructs and destroys a standard message it never uses, and 0xc46d5a
//     (RemoveMissingExpansionContent) ends by asking for option bit 0x20000 and ignores the answer. Neither can be
//     observed in the game; ours leaves both out. HasOptionBits' stand-in therefore does not log that bit.
//   - Where the original uses a pointer without a null check (the completion message and the info of a request, the
//     game state controller, resources and class objects of states 11, 13, 15 and 16, the settings service), the fakes
//     supply one.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "rz/DirectoryScan.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "sg/SgSystemService.h"
#include "simantics/ServiceRefVector.h"
#include "ts/PersistKey.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSLoadNeighborhoodController.h"
#include "ts/cTSNeighborManager.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSLoadNeighborhoodController_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSLoadNeighborhoodController_vftable=" \
                        "??_7cTSLoadNeighborhoodController@@6B@")

namespace {

const vtpair::Entry kLoadNeighborhoodVtPairs[] = {
    {"cTSLoadNeighborhoodController", cTSLoadNeighborhoodController::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSLoadNeighborhoodController_vftable); }},
};
REGISTER_VT_PAIRS(kLoadNeighborhoodVtPairs);

} // namespace

namespace loadhood_test {

using Ctrl = cTSLoadNeighborhoodController;
using A = cTSLoadNeighborhoodControllerAdapters;
using svcfx::AddRange;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Norm;
using svcfx::Obj;
using svcfx::P;

using FamilyIdVector = std::vector<int16_t, GZServiceAllocator<int16_t>>;
using KeyVector = std::vector<PersistKey, GZServiceAllocator<PersistKey>>;
using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;

// The fixture's fakes: one of each object a controller holds or asks for.
enum : unsigned {
    kMsgSrv = 0,
    kGlobals,       // TSGlobals()
    kMemberGlobals, // mGlobals: another object, to tell the two apart
    kHood,
    kObjDefs,
    kGsc,
    kPersist,
    kSim,
    kConstants,
    kNeighborMgr,
    kInfo,
    kCompletion,
    kGroupData,
    kCom,
    kHoodMgr,
    kFamilyMgr,
    kResource, // what the persist system or the class factory supplies
    kSettings,
    kWeather,
    kInMsg,
    kInUnk,
    kFramework,
    kAttributes,
    kTerrain,
    kSingles,
};
static_assert(kSingles <= svcfx::kFakes);

constexpr unsigned kFamilies = 5, kLots = 6, kInfos = 4, kSelectors = 6;

// Further fakes, registered as ranges.
enum : unsigned {
    xCmdLine = 0,
    xSgSystem,
    xScene,
    xWeatherTarget,
    xDelegate,
    xCatalog,
    xSegment,
    xInventory,
    xContext,
    xResourceMgr,
    xPersistFace, // a resource's own cIGZPersistResource
    xInfoPersist,
    xHoodPersist,
    xDelegatePersist,
    xCurrentInfo, // the game state controller's
    xFamily,
    xLot = xFamily + kFamilies,
    xBase = xLot + kLots,
    xAttached = xBase + kLots,
    xAttachedPersist = xAttached + kInfos,
    xSelector = xAttachedPersist + kInfos,
    xDefinition = xSelector + kSelectors,
    xNeighbor = xDefinition + kSelectors,
    kExtras = xNeighbor + kSelectors,
};
Obj gExtra[kExtras];
Obj &X(unsigned i) { return gExtra[i]; }

struct File {
    const char *name;
    uint32_t attributes;
};

// What the fakes answer, drawn once per seed.
struct World {
    // the neighbourhood
    cRZString prefix, name, baseName[kLots];
    uint32_t kind, isKind567, infoGroup, prefixGroup;
    // requests
    uint32_t msgType, msgFlags, msgData[2];
    bool msgOk, infoOk, deferStep;
    // the load's objects
    bool constantsLoaded, refreshOk, groupDataOk, resourceOk, hasTerrain, hasInventory, hasDelegate, hasCatalog,
        hasSegment, findOk, hasCurrentInfo, notRemembered, tsNull, hasNeighborMgr, hasFamilyMgr, hasContext, hasWeather,
        hasSgSystem, hasWeatherTarget;
    uint32_t accumulationType;
    // state 2
    bool settingFound, settingValue, cheats, hasSwitch;
    uint32_t segmentMask; // which files OpenSegment supplies a segment for
    std::vector<File> files;
    // expansions
    uint32_t presentOptions;
    uint32_t counts[8][20]; // CountNamed by kind and category
    uint32_t namedCount;
    bool namedNull[kInfos];
    uint32_t namedKind[kInfos], namedCategory[kInfos];
    // families, lots, sims
    uint32_t familyCount;
    int16_t familyIds[kFamilies];
    bool familyNull[kFamilies];
    uint32_t homeLot[kFamilies], businessLot[kFamilies], field0C[kFamilies];
    uint32_t lotType[kLots], baseType[kLots], lotCount;
    int32_t connections[kLots], buildingId[kLots];
    uint32_t selectorCount, selectorKind[kSelectors], selectorInstance[kSelectors];
    bool neighborKnown[kSelectors], resourceKnown[kSelectors], createOk[kSelectors];
    uint32_t keyCount;
};
World *gW = nullptr;
const Ctrl *gController = nullptr; // the side's controller, while its case runs
unsigned gLotCursor = 0, gGroupCursor = 0, gOpened = 0;

constexpr uint32_t kFirstLotId = 100;
constexpr uint32_t kMissingLotId = 999;
constexpr unsigned kBaselessLot = kLots - 1; // only met while iterating the group's lots

World MakeWorld(uint32_t seed)
{
    std::mt19937 r(seed * 7919 + 17);
    const auto draw = [&r](uint32_t n) { return uint32_t(r() % n); };
    const auto chance = [&draw](uint32_t percent) { return draw(100) < percent; };
    World w{};
    const char *const prefixes[] = {"N001", "N002", "G12", "E001"};
    w.prefix = prefixes[draw(4)];
    w.name = draw(2) ? "first name" : "second";
    w.kind = draw(8);
    w.isKind567 = draw(2);
    w.infoGroup = r();
    w.prefixGroup = r();

    const uint32_t types[] = {Ctrl::kMsgLoadNeighborhood, Ctrl::kMsgLoadNeighborhoodStep, 0x12345678};
    w.msgType = types[draw(5) < 3 ? 0 : 1 + draw(2)];
    w.msgFlags = chance(60) ? 15 : draw(16);
    for (uint32_t &data : w.msgData) data = r();
    w.msgOk = chance(90);
    w.infoOk = chance(85);
    w.deferStep = chance(50);

    w.constantsLoaded = chance(50);
    w.refreshOk = chance(60);
    w.groupDataOk = chance(80);
    w.resourceOk = chance(60);
    w.hasTerrain = chance(60);
    w.hasInventory = chance(70);
    w.hasDelegate = chance(50);
    w.hasCatalog = chance(80);
    w.hasSegment = chance(80);
    w.findOk = chance(75);
    w.hasCurrentInfo = chance(85);
    w.notRemembered = chance(30);
    w.hasNeighborMgr = w.hasFamilyMgr = true;
    w.hasContext = chance(85);
    w.hasWeather = chance(80);
    w.hasSgSystem = chance(80);
    w.hasWeatherTarget = chance(80);
    w.accumulationType = chance(70) ? 1 + draw(3) : 0;

    w.settingFound = chance(60);
    w.settingValue = chance(50);
    w.cheats = chance(50);
    w.hasSwitch = chance(50);
    w.segmentMask = r();
    const File all[] = {{".", 0x10}, {"..", 0x10}, {"one.package", 0x20}, {"sub.package", 0x10},
                        {"notes.txt", 0x20}, {"two.package", 0x20}, {"N001_Lot3.package", 0x20}};
    for (const File &file : all)
        if (chance(75)) w.files.push_back(file);

    w.presentOptions = seed % 5 == 0 ? 0 : r();
    for (auto &row : w.counts)
        for (uint32_t &count : row) count = chance(45) ? 1 + draw(3) : 0;
    w.namedCount = draw(kInfos + 1);
    const uint32_t pairs[][2] = {{2, 1}, {3, 2}, {4, 3}, {4, 6}, {4, 13}, {4, 16}, {5, 10}, {6, 10}, {7, 10}, {4, 1}};
    for (unsigned i = 0; i < kInfos; ++i) {
        const auto &pair = pairs[draw(10)];
        w.namedNull[i] = chance(10);
        w.namedKind[i] = pair[0];
        w.namedCategory[i] = pair[1];
    }

    w.familyCount = draw(kFamilies + 1);
    const auto lotId = [&] { return chance(85) ? kFirstLotId + draw(kBaselessLot) : kMissingLotId; };
    for (unsigned i = 0; i < kFamilies; ++i) {
        w.familyIds[i] = int16_t(i == 3 ? -7 : 10 + i);
        w.familyNull[i] = chance(15);
        w.homeLot[i] = lotId();
        w.businessLot[i] = lotId();
        w.field0C[i] = draw(4);
    }
    const uint32_t lotTypes[] = {0, 1, 8, 9, 9, 1};
    for (unsigned i = 0; i < kLots; ++i) {
        w.baseName[i] = i % 2 ? "Lot odd" : "Lot even";
        w.lotType[i] = lotTypes[draw(6)];
        w.baseType[i] = lotTypes[draw(6)];
        w.connections[i] = int32_t(draw(3));
        w.buildingId[i] = int32_t(lotId());
    }
    w.lotCount = draw(kLots + 1);

    w.selectorCount = draw(kSelectors + 1);
    for (unsigned i = 0; i < kSelectors; ++i) {
        w.selectorKind[i] = chance(75) ? 2 : draw(5);
        w.selectorInstance[i] = draw(2) ? 0x8000u + i : 0x41u + i;
        w.neighborKnown[i] = chance(30);
        w.resourceKnown[i] = chance(75);
        w.createOk[i] = chance(80);
    }
    w.keyCount = draw(4);
    return w;
}

// ---- Logging ----

void LogChars(const char *text)
{
    if (!text) return Ev(0xffffffff);
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(text[i]));
}
void LogText(const cIGZString *text) { LogChars(text ? text->ToChar() : nullptr); }
template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }
void LogText(uint32_t word) { LogText(At<const cIGZString>(word)); }
void LogKey(uint32_t word)
{
    for (unsigned i = 0; i < 4; ++i) Ev(At<const uint32_t>(word)[i]);
}

// A bool in al; the rest of eax is whatever the callee left there.
uint32_t Bool(bool value) { return 0x5a00u | uint32_t(value); }

// Hands a counted reference to `object` out through an out pointer.
uint32_t Supply(uint32_t out, Obj &object)
{
    ++object.refs;
    *At<void *>(out) = &object;
    return Bool(true);
}

void FlushEvents(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

// ---- The fakes' handlers ----

void LogMessage(uint32_t word)
{
    if (word == P(&F(kCompletion))) return Ev(0x444f4e45);
    auto *message = At<cRZMessage2Standard>(word);
    Ev(message->GetType());
    Ev(message->mRefCount);
    Ev(message->mFlags);
    for (uint32_t data : message->mData) Ev(data);
    if (message->HasString()) LogText(message->mString);
    if (message->HasIGZUnknown()) LogMessage(P(message->GetIGZUnknown()));
}
uint32_t MessageArgument(Obj *, uint32_t *a) { return LogMessage(a[0]), Bool(true); }

uint32_t InMsgQuery(Obj *self, uint32_t *a) { return gW->msgOk ? Supply(a[1], *self) : Bool(false); }
uint32_t InUnkQuery(Obj *, uint32_t *a) { return gW->infoOk ? Supply(a[1], F(kInfo)) : Bool(false); }

uint32_t SystemService(Obj *, uint32_t *a)
{
    if (a[0] == 0x0ac1887e) return Supply(a[2], F(kSettings));
    if (a[0] == 0x0c4f252f && gW->hasCatalog) return Supply(a[2], X(xCatalog));
    return Bool(false);
}
uint32_t ClassObject(Obj *, uint32_t *a)
{
    if (a[0] == 0xf05f6b60) return gW->groupDataOk ? Supply(a[2], F(kGroupData)) : Bool(false);
    if (a[0] == 0x2c1e46ae) return Supply(a[2], F(kFamilyMgr));
    return Supply(a[2], F(kResource));
}
uint32_t Resource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (At<const uint32_t>(a[0])[0] == 0xcc2a6a34) return Supply(a[2], F(kNeighborMgr));
    return gW->resourceOk ? Supply(a[2], F(kResource)) : Bool(false);
}
uint32_t KeyArgument(Obj *, uint32_t *a) { return LogKey(a[0]), Bool(true); }

// Calls the state machine makes just before it moves on: the state they meet is still the old one.
void LogState() { Ev(gController ? uint32_t(gController->mState) : 0xffffffffu); }
uint32_t StateSeen(Obj *, uint32_t *)
{
    LogState();
    return 0;
}
uint32_t KeyAndStateSeen(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    LogState();
    return Bool(true);
}
uint32_t OwnKey(Obj *self, uint32_t *a) // returned through the hidden pointer
{
    const uint32_t key[4] = {0x1000 + self->id, 0x2000 + self->id, 0x3000 + self->id, 0x4000 + self->id};
    std::memcpy(At<void>(a[0]), key, sizeof(key));
    return a[0];
}

uint32_t GroupForPath(Obj *, uint32_t *a) { return LogText(a[0]), gW->prefixGroup; }
uint32_t SettingValue(Obj *, uint32_t *a)
{
    LogChars(At<const ServiceString>(a[0])->c_str());
    auto *value = At<gz::AnyBoolean>(a[1]);
    Ev(value->mValue);
    value->mValue = gW->settingValue;
    return Bool(gW->settingFound);
}
uint32_t StoreSetting(Obj *, uint32_t *a)
{
    LogChars(At<const ServiceString>(a[0])->c_str());
    LogText(At<const gz::AnyString>(a[1])->mString);
    return Bool(true);
}
uint32_t SwitchPresent(Obj *, uint32_t *a) { return LogText(a[0]), Bool(gW->hasSwitch); }
uint32_t OpenSegment(Obj *, uint32_t *a)
{
    LogText(a[3]);
    LogText(a[4]);
    return (gW->segmentMask >> gOpened++ & 1) ? Supply(a[1], X(xSegment)) : Bool(false);
}
uint32_t FindSegment(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (gW->hasSegment) Supply(a[2], X(xSegment));
    return Bool(gW->findOk);
}
uint32_t ListKeys(Obj *, uint32_t *a)
{
    auto *keys = At<KeyVector>(a[0]);
    Ev(uint32_t(keys->size()));
    for (uint32_t i = 0; i < gW->keyCount; ++i) keys->push_back(PersistKey{{a[2], a[1], i + 1, i * 3}});
    return Bool(true);
}

uint32_t Selector(Obj *, uint32_t *a) { return a[0] < gW->selectorCount ? P(&X(xSelector + a[0])) : 0; }
uint32_t KnownNeighbor(Obj *, uint32_t *a)
{
    const uint32_t i = a[0] - 0x7000;
    return i < kSelectors && gW->neighborKnown[i] ? P(&X(xNeighbor + i)) : 0;
}
uint32_t TestForKey(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return Bool(gW->resourceKnown[At<const uint32_t>(a[0])[1] - 0x6000]);
}
uint32_t CreateNeighbor(Obj *, uint32_t *a)
{
    const auto i = unsigned(At<Obj>(a[0]) - &X(xSelector));
    return gW->createOk[i] ? P(&X(xNeighbor + i)) : 0;
}
uint32_t NeighborIds(Obj *, uint32_t *a)
{
    auto *ids = At<NeighborIdVector>(a[0]);
    Ev(uint32_t(ids->size()));
    for (uint32_t i = 0; i < gW->selectorCount; ++i) ids->push_back(0x7000 + i);
    return 0;
}

uint32_t Record(Obj *, uint32_t *a) { return gW->hasWeather ? Supply(a[0], F(kWeather)) : Bool(false); }
uint32_t CountNamed(Obj *, uint32_t *a)
{
    LogChars(At<const char>(a[0]));
    return gW->counts[a[1] & 7][a[2] == 0xffffffff ? 0 : a[2] % 20];
}
uint32_t NamedList(Obj *, uint32_t *a)
{
    LogChars(At<const char>(a[0]));
    auto *list = At<ServiceRefVector>(a[1]);
    Ev(list->Size());
    for (uint32_t i = 0; i < gW->namedCount; ++i) list->PushBack(gW->namedNull[i] ? nullptr : &X(xAttached + i));
    return Bool(true);
}

uint32_t FamilyIds(Obj *, uint32_t *a)
{
    auto *ids = At<FamilyIdVector>(a[0]);
    Ev(uint32_t(ids->size()));
    for (uint32_t i = 0; i < gW->familyCount; ++i) ids->push_back(gW->familyIds[i]);
    return 0;
}
uint32_t Family(Obj *, uint32_t *a)
{
    for (unsigned i = 0; i < kFamilies; ++i)
        if (int32_t(a[0]) == gW->familyIds[i]) return gW->familyNull[i] ? 0 : P(&X(xFamily + i));
    return 0;
}
uint32_t LotById(Obj *, uint32_t *a)
{
    const uint32_t i = a[0] - kFirstLotId;
    return i < kBaselessLot ? P(&X(xLot + i)) : 0;
}
// The neighbourhood lists its lots forwards, the group data backwards, so that the one without a base comes first.
uint32_t NextLot(Obj *, uint32_t *)
{
    const unsigned i = gLotCursor++;
    return i < gW->lotCount && i < kBaselessLot ? P(&X(xLot + i)) : 0;
}
uint32_t RewindLots(Obj *self, uint32_t *a) { return gLotCursor = 0, NextLot(self, a); }
uint32_t NextGroupLot(Obj *, uint32_t *)
{
    const unsigned i = gGroupCursor++;
    return i < gW->lotCount ? P(&X(xLot + kLots - 1 - i)) : 0;
}
uint32_t FirstGroupLot(Obj *self, uint32_t *a) { return gGroupCursor = 0, NextGroupLot(self, a); }

void ConfigureGlobals(Obj &g)
{
    const World &w = *gW;
    g.Set(7, "", &F(kGroupData));
    g.Set(8, "", &F(kHoodMgr));
    g.Set(9, "", w.hasFamilyMgr ? &F(kFamilyMgr) : nullptr);
    g.Set(10, "", w.hasNeighborMgr ? &F(kNeighborMgr) : nullptr);
    g.Set(11, "", w.hasTerrain ? &F(kTerrain) : nullptr);
    g.Set(24, "", &F(kObjDefs));
    g.Set(25, "", &F(kAttributes));
    g.Set(31, "", Bool(w.cheats));
    g.Set(33, "", w.hasWeather ? &F(kWeather) : nullptr);
    for (unsigned setter : {37u, 38u, 40u, 41u, 42u, 43u, 53u, 54u, 58u}) g.Set(setter, "p", 0, &StateSeen);
}

void ConfigureInfo(Obj &info, Obj &persist, uint32_t kind, uint32_t category, uint32_t group)
{
    info.Set(4, "", &gW->name);
    info.Set(8, "", &gW->prefix);
    info.Set(14, "d", Bool(gW->notRemembered));
    info.Set(18, "", kind);
    info.Set(22, "", category);
    info.Set(24, "", &persist);
    info.Set(28, "x", 0, &Record);
    info.Set(31, "", Bool(gW->isKind567 != 0));
    persist.Set(6, "", group);
}

// Puts every fake into the world's first state.
void ConfigureFakes(const World &world)
{
    gW = const_cast<World *>(&world);
    const World &w = world;
    gLotCursor = gGroupCursor = gOpened = 0;
    svcfx::ResetAll();
    for (unsigned i = 0; i < kExtras; ++i) {
        X(i).Reset(1000 + i);
        AddRange(&X(i), sizeof(Obj), 0x02000000 + i * 0x1000);
    }

    F(kMsgSrv).Set(3, "x", 0, &MessageArgument);
    F(kMsgSrv).Set(4, "xd", 0, &MessageArgument);
    ConfigureGlobals(F(kGlobals));
    ConfigureGlobals(F(kMemberGlobals));
    ConfigureInfo(F(kInfo), X(xInfoPersist), w.kind, 0, w.infoGroup);
    ConfigureInfo(X(xCurrentInfo), X(xInfoPersist), w.kind, 0, w.infoGroup);

    Obj &hood = F(kHood);
    hood.Set(11, "", w.hasDelegate ? &X(xDelegate) : nullptr);
    hood.Set(16, "", &X(xHoodPersist));
    hood.Set(18, "");
    hood.Set(35, "");
    hood.Set(36, "", w.hasInventory ? &X(xInventory) : nullptr);
    hood.Set(54, "", 0, &RewindLots);
    hood.Set(55, "", 0, &NextLot);
    hood.Set(57, "d", 0, &LotById);
    X(xDelegate).Set(16, "", &X(xDelegatePersist));
    X(xHoodPersist).Set(3, "x", 0, &OwnKey);
    X(xDelegatePersist).Set(3, "x", 0, &OwnKey);
    X(xInventory).Set(18, "dddd");

    F(kObjDefs).Set(13, "d", 0, &Selector);
    Obj &gsc = F(kGsc);
    gsc.Set(6, "", w.hasCurrentInfo ? &X(xCurrentInfo) : nullptr);
    gsc.Set(22, "", Bool(w.deferStep));
    gsc.Set(32, "p");
    gsc.Set(34, "d", w.hasContext ? &X(xContext) : nullptr);
    X(xContext).Set(6, "x", 0, &KeyArgument);

    Obj &persist = F(kPersist);
    persist.Set(3, "", &X(xResourceMgr));
    persist.Set(5, "xdxdd", 0, &Resource);
    persist.Set(11, "x", 0, &GroupForPath);
    persist.Set(22, "dxdxxdd", 0, &OpenSegment);
    persist.Set(26, "p", Bool(true));
    persist.Set(34, "xdx", 0, &FindSegment);
    persist.Set(36, "xdd", 0, &ListKeys);
    X(xResourceMgr).Set(15, "x", 0, &TestForKey);

    F(kSim).Set(64, "", &F(kConstants));
    F(kConstants).Set(2, "", Bool(w.constantsLoaded), [](Obj *self, uint32_t *) { return self->ret[2]; });
    F(kConstants).Set(3, "", Bool(true));

    Obj &neighbors = F(kNeighborMgr);
    neighbors.Set(6, "");
    neighbors.Set(8, "dd", 0, &StateSeen);
    neighbors.Set(16, "dd", 0, &KnownNeighbor);
    neighbors.Set(17, "d", 0, &KnownNeighbor);
    neighbors.Set(18, "xdd", 0, &NeighborIds);
    neighbors.Set(21, "p");
    neighbors.Set(25, "");
    neighbors.Set(29, "p", 0, &CreateNeighbor);

    F(kCompletion).Set(16, "d");
    Obj &groupData = F(kGroupData);
    groupData.Set(4, "p", Bool(w.refreshOk));
    groupData.Set(7, "", &F(kHood));
    groupData.Set(12, "d");
    groupData.Set(19, "", 0, &FirstGroupLot);
    groupData.Set(20, "", 0, &NextGroupLot);
    F(kCom).Set(3, "ddx", 0, &ClassObject);
    F(kHoodMgr).Set(12, "xx", 0, &NamedList);
    F(kHoodMgr).Set(13, "xdd", 0, &CountNamed);
    F(kHoodMgr).Set(19, "p", Bool(true));

    Obj &families = F(kFamilyMgr);
    families.Set(3, "");
    families.Set(5, "d");
    families.Set(11, "d", 0, &Family);
    families.Set(15, "");
    families.Set(18, "pp");
    families.Set(19, "x", 0, &FamilyIds);
    families.Set(20, "x", 0, &FamilyIds);

    F(kResource).Set(15, "", &X(xPersistFace)); // the relationships' resource face
    F(kResource).Set(21, "", &X(xPersistFace)); // the genetic table's
    F(kAttributes).Set(6, "", &X(xPersistFace));
    F(kAttributes).Set(9, "p");
    X(xPersistFace).Set(4, "x", 0, &KeyAndStateSeen);
    F(kTerrain).Set(19, "");

    F(kSettings).Set(3, "xx", 0, &StoreSetting);
    F(kSettings).Set(9, "xx", 0, &SettingValue);
    F(kWeather).Set(30, "dd");
    F(kWeather).Set(31, "", w.accumulationType);
    F(kWeather).Set(32, "dd");
    X(xSgSystem).Set(66, "", w.hasWeatherTarget ? &X(xWeatherTarget) : nullptr);
    X(xWeatherTarget).Set(9, "");
    X(xScene).Set(76, "dx", 0, [](Obj *, uint32_t *a) { return LogChars(At<const char>(a[1])), Bool(true); });
    X(xCatalog).Set(4, "pd");

    Obj &message = F(kInMsg);
    message.Set(0, "dx", 0, &InMsgQuery);
    message.Set(4, "", w.msgType);
    message.Set(8, "", Bool(w.msgFlags & 1));
    message.Set(9, "", w.msgData[0]);
    message.Set(13, "", Bool(w.msgFlags & 2));
    message.Set(14, "", w.msgData[1]);
    message.Set(23, "", Bool(w.msgFlags & 4));
    message.Set(25, "", &F(kCompletion));
    message.Set(31, "", Bool(w.msgFlags & 8));
    message.Set(32, "", &F(kInUnk));
    F(kInUnk).Set(0, "dx", 0, &InUnkQuery);

    F(kFramework).Set(5, "ddx", 0, &SystemService);
    F(kFramework).Set(21, "", &X(xCmdLine));
    X(xCmdLine).Set(9, "x", 0, &SwitchPresent);

    for (unsigned i = 0; i < kFamilies; ++i) {
        Obj &family = X(xFamily + i);
        family.Set(42, "", w.homeLot[i]);
        family.Set(44, "", w.businessLot[i]);
        family.Set(45, "d");
        family.Set(57, "", w.field0C[i]);
        family.Set(58, "d");
    }
    for (unsigned i = 0; i < kLots; ++i) {
        Obj &lot = X(xLot + i);
        lot.Set(4, "", i == kBaselessLot ? nullptr : &X(xBase + i));
        lot.Set(19, "", &w.baseName[i]);
        lot.Set(32, "", w.lotType[i]);
        lot.Set(34, "d");
        lot.Set(36, "", uint32_t(w.buildingId[i]));
        lot.Set(40, "d");
        lot.Set(42, "", uint32_t(w.connections[i]));
        X(xBase + i).Set(7, "d");
        X(xBase + i).Set(8, "", w.baseType[i]);
        X(xBase + i).Set(23, "d");
    }
    for (unsigned i = 0; i < kInfos; ++i)
        ConfigureInfo(X(xAttached + i), X(xAttachedPersist + i), w.namedKind[i], w.namedCategory[i], 0x5000 + i);
    for (unsigned i = 0; i < kSelectors; ++i) {
        Obj &selector = X(xSelector + i);
        selector.Set(4, "", &X(xDefinition + i));
        selector.Set(28, "", 0x7000 + i);
        selector.Set(45, "", w.selectorInstance[i]);
        selector.Set(66, "", 0x6000 + i);
        X(xDefinition + i).Set(3, "d", w.selectorKind[i]);
        X(xNeighbor + i).Set(17, "dd");
    }
}

void CaptureRefs(Blob &b)
{
    svcfx::CaptureFakes(b);
    for (const Obj &o : gExtra) b.push_back(uint32_t(o.refs));
}

// ---- Stand-ins for free functions of other groups ----

void *__cdecl StandMessageServer() { return &F(kMsgSrv); }
void *__cdecl StandGameState() { return &F(kGsc); }
void *__cdecl StandSimSystem() { return &F(kSim); }
void *__cdecl StandSgSystem() { return gW->hasSgSystem ? &X(xSgSystem) : nullptr; }
void *__cdecl StandStateService() { return &X(xScene); }
void *__cdecl StandGlobals() { return gW->tsNull ? nullptr : &F(kGlobals); }
void *__cdecl StandCom() { return &F(kCom); }

uint32_t __cdecl StandHasOptionBits(uint32_t bits)
{
    if (bits == 0x20000) return 0; // asked for and ignored by the original only (see the narrowings)
    Ev(0xb39490);
    Ev(bits);
    return Bool((gW->presentOptions & bits) != 0);
}
bool __cdecl StandAddAppOption(uint32_t group, uint32_t id, const char *text, uint32_t flag, int32_t length)
{
    Ev(0x1d0d10);
    Ev(group);
    Ev(id);
    LogChars(text);
    Ev(flag);
    Ev(uint32_t(length));
    return true;
}
bool __cdecl StandLotsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Ev(0xc0b232);
    LogText(name);
    LogText(out);
    Ev(userData);
    Ev(uint32_t(mask));
    *static_cast<cRZString *>(out) = "C:\\ts2test\\Lots\\";
    return true;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Ev(0x1c5031);
    LogText(path);
    return 1;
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

// The Win32 search the directory scan makes, over the world's files.
size_t gFindNext = 0;
std::string gFindSuffix;
bool FillNextFile(WIN32_FIND_DATAA *data)
{
    for (; gFindNext < gW->files.size(); ++gFindNext) {
        const File &file = gW->files[gFindNext];
        const std::string name = file.name;
        if (name.size() < gFindSuffix.size() ||
            name.compare(name.size() - gFindSuffix.size(), std::string::npos, gFindSuffix) != 0)
            continue;
        std::memset(data, 0, sizeof(*data));
        data->dwFileAttributes = file.attributes;
        std::memcpy(data->cFileName, file.name, name.size());
        ++gFindNext;
        return true;
    }
    return false;
}
HANDLE WINAPI FakeFindFirstA(const char *pattern, WIN32_FIND_DATAA *data)
{
    difftest::NotCounted bookkeeping;
    Ev(0xf19d);
    LogChars(pattern);
    const std::string text = pattern;
    const size_t star = text.rfind('*');
    gFindSuffix = star == std::string::npos ? text : text.substr(star + 1);
    if (gFindSuffix == ".*") gFindSuffix.clear();
    gFindNext = 0;
    return FillNextFile(data) ? reinterpret_cast<HANDLE>(uintptr_t(0x77)) : INVALID_HANDLE_VALUE;
}
BOOL WINAPI FakeFindNextA(HANDLE, WIN32_FIND_DATAA *data)
{
    difftest::NotCounted bookkeeping;
    return FillNextFile(data);
}
BOOL WINAPI FakeFindClose(HANDLE) { return Ev(0xc105e), TRUE; }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Everything outside the class, stood in for while a test runs.
struct Surroundings {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn messageServer{0x9c5a89, &GetCachedMessageServer, &StandMessageServer};
    shape::StandIn gameState{0x20dde0, &GetGameStateController, &StandGameState};
    shape::StandIn simSystem{0x20df6f, &GetCachedSingletonC, &StandSimSystem};
    shape::StandIn sgSystem{0x20defb, &nTSSG::GetCachedSgSystem, &StandSgSystem};
    shape::StandIn stateService{0x211da3, &nTSSG::GetCachedStateService, &StandStateService};
    shape::StandIn tsGlobals{0x20ddfb, &TSGlobals, &StandGlobals};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn optionBits{0xb39490, &appinit::HasOptionBits, &StandHasOptionBits};
    shape::StandIn appOption{0x1d0d10, &appinit::AddAppOption, &StandAddAppOption};
    shape::StandIn lotsPath{0xc0b232, &BuildNeighborhoodLotsPath, &StandLotsPath};
    shape::StandIn ensureDirectory{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    shape::StandIn addNotifications{0x1c0458, &MessageIdSet::AddNotifications, &StandAdd};
    shape::StandIn removeNotifications{0x1c081e, &MessageIdSet::RemoveNotifications, &StandRemove};

    Surroundings()
    {
        globals.Set(0x10c9378, &F(kFramework)); // RZFramework()
        globals.Set(svcfx::kPersistCell, &F(kPersist));
        globals.Set(0xd9a1f8, reinterpret_cast<void *>(&FakeFindFirstA));
        globals.Set(dscan::kIatFindNextFileA, reinterpret_cast<void *>(&FakeFindNextA));
        globals.Set(0xd9a1f4, reinterpret_cast<void *>(&FakeFindClose));
        globals.Set(0x10cb618, nullptr);
        globals.Set(dscan::kFindNextFileWPointer, nullptr);
    }
};

// ---- Controllers ----

Ctrl *ConstructAt(difftest::Context &ctx, void *mem, int side)
{
    std::memset(mem, 0, sizeof(Ctrl));
    if (side == 0) return ctx.Original<Ctrl *(__thiscall *)(void *)>(0xc46be5)(mem);
    if (side == 1) return ::new (mem) Ctrl();
    return A::Construct(static_cast<Ctrl *>(mem), nullptr);
}
void DestructAt(difftest::Context &ctx, Ctrl *c, int side)
{
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc46c58)(c);
    else if (side == 1) c->~Ctrl();
    else A::Destruct(c, nullptr);
}

// Fills the members a running load holds: all of them, or those whose bit is set in `members`.
void Populate(Ctrl &c, uint32_t members = ~0u)
{
    unsigned bit = 0;
    const auto hold = [&](auto &member, Obj &object) {
        using T = std::remove_reference_t<decltype(*member.Get())>;
        if (members >> bit++ & 1) member = reinterpret_cast<T *>(&object);
    };
    hold(c.mInfo, F(kInfo));
    hold(c.mGlobals, F(kMemberGlobals));
    hold(c.mNeighborhood, F(kHood));
    hold(c.mObjectDefTable, F(kObjDefs));
    hold(c.mGameStateController, F(kGsc));
    hold(c.mPersistSystem, F(kPersist));
    hold(c.mSimSystem, F(kSim));
    hold(c.mNeighborManager, F(kNeighborMgr));
    hold(c.mCompletionMessage, F(kCompletion));
}
constexpr uint32_t kWithoutInfo = ~1u;
constexpr uint32_t kWithoutNeighborManager = ~0x80u;
constexpr uint32_t kWithoutCompletion = ~0x100u;

void CaptureState(Blob &b, const Ctrl &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    for (uint32_t id : c.mMessageIds) b.push_back(id);
    b.push_back(uint32_t(c.mState));
    b.push_back(c.mRequestValue);
    b.push_back(c.mLoadFlags);
    b.push_back(c.mNeighborhoodGroup);
    b.push_back(c.mInfoGroup);
    b.push_back(c.mSucceeded);
    b.push_back(Norm(P(c.mInfo.Get())));
    b.push_back(Norm(P(c.mGlobals.Get())));
    b.push_back(Norm(P(c.mNeighborhood.Get())));
    b.push_back(Norm(P(c.mObjectDefTable.Get())));
    b.push_back(Norm(P(c.mGameStateController.Get())));
    b.push_back(Norm(P(c.mPersistSystem.Get())));
    b.push_back(Norm(P(c.mSimSystem.Get())));
    b.push_back(Norm(P(c.mNeighborManager.Get())));
    b.push_back(Norm(P(c.mCompletionMessage.Get())));
}

// Runs `action` (Ctrl &, side -> a word to compare) on a controller of each side in the same world. `prepare` sets the
// controller up after its scalars are drawn from the seed.
template <class Prepare, class Action>
void RunCase(difftest::Context &ctx, const char *name, uint32_t seed, const World &world, Prepare &&prepare,
             Action &&action)
{
    Blob blobs[3];
    for (int side = 0; side < 3; ++side) {
        ConfigureFakes(world);
        Blob &b = blobs[side];
        b.reserve(8192);
        std::mt19937 r(seed * 31 + 7);
        alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
        difftest::AllocationCounter alloc;
        Ctrl *c = ConstructAt(ctx, storage, side);
        c->mRequestValue = r();
        c->mLoadFlags = r() & 7;
        c->mNeighborhoodGroup = r();
        c->mInfoGroup = r();
        c->mSucceeded = (r() & 1) != 0;
        prepare(*c);
        svcfx::gEv.clear();

        gController = c;
        b.push_back(action(*c, side));
        gController = nullptr;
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
template <class R, class... Args>
R Invoke(difftest::Context &ctx, uint32_t rva, R (Ctrl::*member)(Args...),
         R(__fastcall *adapter)(Ctrl *, void *, Args...), Ctrl &c, int side, Args... args)
{
    if (side == 0) return ctx.Original<R(__thiscall *)(void *, Args...)>(rva)(&c, args...);
    if (side == 1) return (c.*member)(args...);
    return adapter(&c, nullptr, args...);
}

void RunVoid(difftest::Context &ctx, const char *name, uint32_t seed, uint32_t rva, void (Ctrl::*member)(),
             void(__fastcall *adapter)(Ctrl *, void *), const World &world)
{
    RunCase(
        ctx, name, seed, world, [](Ctrl &c) { Populate(c); },
        [&](Ctrl &c, int side) { return Invoke(ctx, rva, member, adapter, c, side), 0u; });
}

} // namespace loadhood_test

DIFF_TEST(LoadNeighborhoodController_Lifecycle, 0xc46be5)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const World world = MakeWorld(seed);
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes(world);
            Blob &b = blobs[side];
            b.reserve(8192);
            difftest::AllocationCounter alloc;
            void *raw = ::operator new(sizeof(Ctrl));
            Ctrl *c = ConstructAt(ctx, raw, side);
            if (!vtpair::IsTableOf(vtpair::WordAt(c, 0), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                   Ctrl::kOriginalVTable))
                ctx.Fail("LoadNeighborhoodController_Lifecycle: vtable pair mismatch");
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
            b.push_back(side == 0   ? ctx.Original<bool(__thiscall *)(void *)>(0xc3fcfc)(c)
                        : side == 1 ? c->Shutdown()
                                    : A::Shutdown(c, nullptr));
            Populate(*c, seed < 3 ? ~0u : seed * 0x9e3779b9u >> 16);

            switch (seed % 3) {
            case 0:
                for (uint32_t refs = c->mRefCount; refs;) {
                    refs = side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x2c1150)(c) : c->Release();
                    b.push_back(refs);
                }
                break;
            case 1:
                if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xc46d3b)(c, 1);
                else if (side == 1) delete c;
                else A::DeletingDestructor(c, nullptr, 1);
                break;
            default: {
                void *result = c;
                if (side == 0) result = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xc46d3b)(c, 0);
                else if (side == 1) c->~Ctrl();
                else result = A::DeletingDestructor(c, nullptr, 0);
                b.push_back(result == raw);
                ::operator delete(raw);
            }
            }
            alloc.Stop();
            b.push_back(uint32_t(alloc.Blocks()));
            FlushEvents(b);
            CaptureRefs(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "Lifecycle(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "Lifecycle(adapter)", seed);
    }
}

DIFF_TEST(LoadNeighborhoodController_DoMessage, 0xc4706d)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const World world = MakeWorld(seed);
        void *const message = seed % 16 == 0 ? nullptr : static_cast<void *>(&F(kInMsg));
        RunCase(
            ctx, "DoMessage", seed, world,
            [&](Ctrl &c) {
                // A load may be asked for while one is held; a step runs the state machine's first or its last state.
                if (seed % 3 || world.msgType == Ctrl::kMsgLoadNeighborhoodStep) Populate(c);
                c.mState = seed % 2 ? Ctrl::kStart : Ctrl::kFinish;
                F(kCompletion).refs += 1; // the reference the request hands over
            },
            [&](Ctrl &c, int side) -> uint32_t {
                return Invoke(ctx, 0xc4706d, &Ctrl::DoMessage, &A::DoMessage, c, side, message);
            });
    }
}

DIFF_TEST(LoadNeighborhoodController_StartLoad, 0xc47efc)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const World world = MakeWorld(seed);
        RunCase(
            ctx, "StartLoad", seed, world,
            [&](Ctrl &c) {
                Populate(c, seed * 0x9e3779b9u >> 12);
                c.mState = int32_t(seed % 21);
            },
            [&](Ctrl &c, int side) {
                auto *info = reinterpret_cast<cITSNeighborhoodInfo *>(seed % 4 ? &F(kInfo) : nullptr);
                auto *completion = reinterpret_cast<cIGZUnknown *>(seed % 5 ? &F(kCompletion) : nullptr);
                Invoke(ctx, 0xc47efc, &Ctrl::StartLoad, &A::StartLoad, c, side, seed * 3 + 1, seed & 3, info,
                       completion);
                return 0u;
            });
    }
}

DIFF_TEST(LoadNeighborhoodController_Step, 0xc46ee9)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const World world = MakeWorld(seed);
        RunCase(
            ctx, "Step", seed, world,
            [&](Ctrl &c) {
                c.mState = int32_t(seed % 21);
                uint32_t members = seed / 21 % 3 ? ~0u : kWithoutCompletion;
                if (c.mState == Ctrl::kStart && seed / 21 % 2) members &= kWithoutInfo;
                Populate(c, members);
            },
            [&](Ctrl &c, int side) { return Invoke(ctx, 0xc46ee9, &Ctrl::Step, &A::Step, c, side), 0u; });
    }
}

DIFF_TEST(LoadNeighborhoodController_StepStateMachine, 0xc471da)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    // Every state of the load, the one after it, and states no load reaches.
    for (int32_t state = -1; state <= Ctrl::kDone + 1; ++state) {
        for (uint32_t seed = 0; seed < 60; ++seed) {
            const World world = MakeWorld(seed * 23 + uint32_t(state + 1));
            char name[40];
            std::snprintf(name, sizeof(name), "StepStateMachine state %d", state);
            RunCase(
                ctx, name, seed, world,
                [&](Ctrl &c) {
                    c.mState = state;
                    uint32_t members = ~0u;
                    if (state == Ctrl::kStart && seed % 3 == 0) members &= kWithoutInfo;
                    if (state == Ctrl::kLoadNeighbors && seed % 2) members &= kWithoutNeighborManager;
                    Populate(c, members);
                },
                [&](Ctrl &c, int side) -> uint32_t {
                    return Invoke(ctx, 0xc471da, &Ctrl::StepStateMachine, &A::StepStateMachine, c, side);
                });
        }
    }
}

DIFF_TEST(LoadNeighborhoodController_ApplyNeighborhoodWeather, 0xc49442)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const World world = MakeWorld(seed);
        RunCase(
            ctx, "ApplyNeighborhoodWeather", seed, world, [](Ctrl &) {},
            [&](Ctrl &, int side) -> uint32_t {
                auto *info = reinterpret_cast<cITSNeighborhoodInfo *>(seed % 8 ? &F(kInfo) : nullptr);
                return side == 0 ? ctx.Original<bool(__cdecl *)(cITSNeighborhoodInfo *)>(0xc49442)(info)
                                 : Ctrl::ApplyNeighborhoodWeather(info);
            });
    }
}

DIFF_TEST(LoadNeighborhoodController_RemoveMissingExpansionContent, 0xc46d5a)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const World world = MakeWorld(seed);
        RunVoid(ctx, "RemoveMissingExpansionContent", seed, 0xc46d5a, &Ctrl::RemoveMissingExpansionContent,
                &A::RemoveMissingExpansionContent, world);
    }
}

DIFF_TEST(LoadNeighborhoodController_RemoveExpansionContent, 0xc480ec)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    struct Method {
        const char *name;
        uint32_t rva;
        void (Ctrl::*member)();
        void(__fastcall *adapter)(Ctrl *, void *);
    };
    const Method methods[] = {
        {"RemoveUniversityContent", 0xc480a8, &Ctrl::RemoveUniversityContent, &A::RemoveUniversityContent},
        {"RemoveNightlifeContent", 0xc480e2, &Ctrl::RemoveNightlifeContent, &A::RemoveNightlifeContent},
        {"RemoveOpenForBusinessContent", 0xc480ec, &Ctrl::RemoveOpenForBusinessContent,
         &A::RemoveOpenForBusinessContent},
        {"RemovePetsContent", 0xc48270, &Ctrl::RemovePetsContent, &A::RemovePetsContent},
        {"RemoveSeasonsContent", 0xc48339, &Ctrl::RemoveSeasonsContent, &A::RemoveSeasonsContent},
        {"RemoveBonVoyageContent", 0xc483ae, &Ctrl::RemoveBonVoyageContent, &A::RemoveBonVoyageContent},
        {"RemoveFreeTimeContent", 0xc483d2, &Ctrl::RemoveFreeTimeContent, &A::RemoveFreeTimeContent},
        {"RemoveApartmentLifeContent", 0xc483dc, &Ctrl::RemoveApartmentLifeContent, &A::RemoveApartmentLifeContent},
    };
    for (const Method &method : methods) {
        const bool checksManagers = method.rva == 0xc483dc;
        for (uint32_t seed = 0; seed < 200; ++seed) {
            World world = MakeWorld(seed + method.rva);
            if (checksManagers) { // the others use the globals and both managers unchecked
                world.tsNull = seed % 16 == 0;
                world.hasNeighborMgr = seed % 16 != 1;
                world.hasFamilyMgr = seed % 16 != 2;
            }
            RunVoid(ctx, method.name, seed, method.rva, method.member, method.adapter, world);
        }
    }
}

DIFF_TEST(LoadNeighborhoodController_Helpers, 0xc47fef)
{
    using namespace loadhood_test;
    Surroundings surroundings;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const World world = MakeWorld(seed + 5000);
        const auto populate = [](Ctrl &c) { Populate(c); };
        RunCase(ctx, "RemoveAttachedNeighborhoods", seed, world, populate, [&](Ctrl &c, int side) {
            Invoke(ctx, 0xc47fef, &Ctrl::RemoveAttachedNeighborhoods, &A::RemoveAttachedNeighborhoods, c, side,
                   world.namedKind[0], int32_t(world.namedCategory[seed % 2]));
            return 0u;
        });
        RunCase(ctx, "ReplaceHomelessFamilyField0C", seed, world, populate, [&](Ctrl &c, int side) {
            Invoke(ctx, 0xc47dae, &Ctrl::ReplaceHomelessFamilyField0C, &A::ReplaceHomelessFamilyField0C, c, side,
                   seed % 4, 0x77u);
            return 0u;
        });
        RunCase(ctx, "DeleteBusinessRecords", seed, world, populate, [&](Ctrl &c, int side) {
            auto *info = reinterpret_cast<cITSNeighborhoodInfo *>(seed % 8 ? &X(xAttached + seed % kInfos) : nullptr);
            Invoke(ctx, 0xc47e4e, &Ctrl::DeleteBusinessRecords, &A::DeleteBusinessRecords, c, side, info);
            return 0u;
        });
    }
}
