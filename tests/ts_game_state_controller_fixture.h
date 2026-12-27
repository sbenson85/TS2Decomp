#pragma once
// The fixture of the tests of cTSGameStateController's steps (ts_game_state_controller_slice2.cpp to _slice5.cpp): the
// world of recording fakes they run in, the stand-ins, the object under test and the runner. Slice 2's header comment says
// how a case runs and what is compared.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "ts_game_state_controller_vtables.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "cas/cTSBinCatalog.h"
#include "gz/GraphicServices.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/cCameraEffectsSupport.h"
#include "sg/cObjectModule.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistContext.h"
#include "ts/cITSStringPool.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSEnvironmentScoreManager.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLot.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSObjectTypeAttributeManager.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"

#include <cstddef>
#include <cstring>
#include <iterator>
#include <new>
#include <random>
#include <type_traits>

namespace gsc_steps_test {
namespace { // each test file has its own fakes

using svcfx::Blob;
using svcfx::Custom;
using svcfx::Ev;
using svcfx::Norm;
using svcfx::Obj;
using svcfx::P;
using Controller = cTSGameStateController;

// ---- The fakes: the fixture's 24, then more of our own (statics: logged as words of the runner's image) ----

enum Fake : unsigned {
    kFramework, // the framework and the COM
    kServer,
    kCmdLine,
    kSettings,
    kWindows,
    kToolbar,
    kWindowE0,
    kLot,
    kOtherLot,
    kDefaultLot,
    kBaseLot,
    kNbh,
    kOtherNbh,
    kSubNbh,
    kDefaultNbh,
    kGlobals,
    kPersist,
    kResources,
    kFace, // every object's persist resource face: it answers with the key of the object asked last
    kCatalog,
    kNbhManager,
    kNeighborhood,
    kFamilies,
    kFamily,
    kSimulator,
    kObjects,
    kDefinitions,
    kDefinition,
    kTerrain,
    kOccupants,
    kAttributes,
    kNeighbors,
    kGenetics,
    kRelations,
    kGroupData,
    kContext,
    kInventory,
    kToken,
    kPlayedLot,
    kLotCatalog,
    kRoutes,
    kAttraction,
    kScores,
    kCamera,
    kWants,
    kMemory,
    kConfiguration,
    kUIServices,
    kThumbnails,
    kThumbnail,
    kSpecification,
    kItemSpecification,
    kCommon,
    kStrings,
    kSegment0,
    kSegment1,
    kSegment2,
    kSegment3,
    kRecord,
    kStream,
    kProperties,
    kReflector,
    kView,
    kDevice,
    kUnidentified34,
    // Slice 3's.
    kApartment,
    kImportContext,
    kFamilyContext,
    kNeighborContext,
    kContainer,
    kOtherContainer,
    kPeople,
    kSourceNeighbor,
    kLiveNeighbor,
    kCharacter,
    kExisting,
    kLoaded0,
    kLoaded1,
    kNewFamily,
    kOldFamily,
    kObjectDefinition,
    kFileRef,
    kExistingFile,
    kSaveInfo,
    kTexts,
    kNewTexts,
    kCas,
    kPackage,
    kImporter,
    kScene,
    kUIService5,
    kMessage,
    // Slice 4's and 5's.
    kHood,
    kMainHood,
    kOtherFamilies,
    kOtherNeighbors,
    kObject0,
    kObject1,
    kObject2,
    kAudio,
    kSimSystem,
    kNewTerrain,
    kNewOccupants,
    kNewAttributes,
    kNewGenetics,
    kNewTies,
    kTranslation,
    kImages,
    kNewPackage,
    kConstants,
    kStray0,
    kStray1,
    kStray2,
    kRelatives,
    kCount,
};

Obj gMore[kCount - svcfx::kFakes];

Obj &F(unsigned i) { return i < svcfx::kFakes ? svcfx::gObjs[i] : gMore[i - svcfx::kFakes]; }
template <class T> T *FakeAs(unsigned fake) { return reinterpret_cast<T *>(&F(fake)); }
template <class T> T *Pointer(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

// ---- Logging by content ----

void LogChars(const char *text)
{
    if (!text) return Ev(0xffffffff);
    Ev(uint32_t(std::strlen(text)));
    for (; *text; ++text) Ev(uint8_t(*text));
}
void LogString(const cIGZString *text) { LogChars(text ? text->ToChar() : nullptr); }

// The messages whose fourth word is the message to post afterwards, and those whose object is another message.
bool HasCompletion(uint32_t type)
{
    return type == 0x8ca4ee32 || type == 0x8d0d021c || type == 0x8d0d022a || type == 0x0ca62e86 || type == 0x0d03d6e0 ||
           type == 0x4da3d8d9 || type == 0x8d0d69ca;
}
bool HoldsMessage(uint32_t type)
{
    return type == 0x8d03c06d || type == 0xacfd5984 || type == 0x2d0d20ad || type == 0xad0bad87 || type == 0xed51d9b3 ||
           type == 0xf442da0f || type == 0x6da2a629;
}

void LogMessage(const cIGZUnknown *pointer)
{
    if (!pointer) return Ev(0);
    const auto &m = *reinterpret_cast<const cRZMessage2Standard *>(pointer);
    Ev(m.mType);
    Ev(m.mRefCount);
    Ev(m.mFlags);
    for (int i = 0; i < 3; ++i) Ev(m.mData[i]);
    if (HasCompletion(m.mType)) LogMessage(Pointer<const cIGZUnknown>(m.mData[3]));
    else Ev(m.mData[3]);
    LogString(m.mString);
    if (HoldsMessage(m.mType)) LogMessage(m.mObject);
    else Ev(Norm(P(m.mObject)));
    Ev(m.mExtra != nullptr);
}

void LogValue(const cIGZAny *value)
{
    const uint32_t type = value->GetType();
    Ev(type);
    if (type == 0xcba908e1) Ev(static_cast<const gz::AnyBoolean *>(value)->mValue);
    else Ev(static_cast<const gz::AnyUint32 *>(value)->mValue);
}

void LogKey(const uint32_t *key)
{
    for (int i = 0; i < 4; ++i) Ev(key[i]);
}

void LogVector(const ServiceRefVector *vector)
{
    Ev(vector->Size());
    for (void **p = vector->mFirst; p != vector->mLast; ++p) Ev(Norm(P(*p)));
}

// One argument, by its declared type; `kind` says what the type does not: 's' a string object, 'k' a resource key, 'v' a
// vector of objects, 'a' a property value, 'p' an address, 'x' nothing (the handler logs it, or it is only an address).
template <class A> void LogArgument(uint32_t word, char kind)
{
    using T = std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>;
    switch (kind) {
    case 's': return LogString(Pointer<const cIGZString>(word));
    case 'k': return LogKey(Pointer<const uint32_t>(word));
    case 'v': return LogVector(Pointer<const ServiceRefVector>(word));
    case 'a': return LogValue(Pointer<const cIGZAny>(word));
    case 'p': return Ev(Norm(word));
    case 'x': return;
    }
    if constexpr (!std::is_pointer_v<A> && !std::is_reference_v<A>) {
        if constexpr (sizeof(A) == 1) Ev(word & 0xff);
        else if constexpr (sizeof(A) == 2) Ev(word & 0xffff);
        else Ev(word);
    } else if constexpr (std::is_same_v<T, char>) {
        LogChars(Pointer<const char>(word));
    } else if constexpr (std::is_same_v<T, GZServiceString>) {
        LogChars(Pointer<const GZServiceString>(word)->c_str());
    } else if constexpr (std::is_same_v<T, cGZPersistResourceKey>) {
        LogKey(Pointer<const uint32_t>(word));
    } else if constexpr (std::is_pointer_v<T> || std::is_arithmetic_v<T>) {
        Ev(word != 0); // an out-parameter
    } else if constexpr (std::is_same_v<T, cIGZString> || std::is_same_v<T, cRZString>) {
        LogString(Pointer<const cIGZString>(word));
    } else if constexpr (std::is_same_v<T, cIGZMessage2> || std::is_same_v<T, cIGZMessage2Standard>) {
        LogMessage(Pointer<const cIGZUnknown>(word));
    } else {
        Ev(Norm(word));
    }
}

template <class M> struct Method;
template <class R, class C, class... A> struct Method<R (C::*)(A...)> {
    static constexpr bool kHidden = std::is_class_v<R>; // returned through a hidden first argument
    static_assert(((std::is_reference_v<A> || sizeof(std::decay_t<A>) <= 4) && ...));
    static constexpr unsigned kWords = unsigned(sizeof...(A)) + kHidden;
    static void Log([[maybe_unused]] const uint32_t *args, [[maybe_unused]] const char *kinds)
    {
        if (kHidden) ++args;
        (LogArgument<A>(*args++, kinds && *kinds ? *kinds++ : '.'), ...);
    }
};
template <class R, class C, class... A> struct Method<R (C::*)(A...) const> : Method<R (C::*)(A...)> {};

// The answer to one interface method, on whichever fakes it is set. The slot and the argument count are the interface's
// (side 0 reaches it by the original's slot, so a wrong one fails there).
template <auto M> struct Answer {
    static inline Custom sCustom;
    static inline const char *sKinds;
    static inline unsigned sSlot;
    static uint32_t Call(Obj *self, uint32_t *args)
    {
        Method<decltype(M)>::Log(args, sKinds);
        return sCustom ? sCustom(self, args) : self->ret[sSlot];
    }
};
template <auto M> void On(unsigned fake, uint32_t result = 0, const char *kinds = nullptr, Custom custom = nullptr)
{
    uint32_t offset;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(M), &offset)) std::abort();
    Answer<M>::sCustom = custom;
    Answer<M>::sKinds = kinds;
    Answer<M>::sSlot = offset / 4;
    Obj &object = F(fake);
    object.Set(offset / 4, Method<decltype(M)>::kWords, result, &Answer<M>::Call);
    std::memset(object.kinds[offset / 4], 'x', sizeof(object.kinds[0])); // Answer logs them
}
template <auto M> void On(unsigned fake, Obj *result) { On<M>(fake, P(result)); }
template <auto M> void On(unsigned fake, Custom custom, const char *kinds = nullptr) { On<M>(fake, 0u, kinds, custom); }

// ---- What the fakes answer, drawn per case ----

constexpr uint32_t kModes[] = {
    Controller::kModeStartup,
    Controller::kModeNeighborhoodChooser,
    Controller::kModeInstallingTemplate,
    Controller::kModeNeighborhood,
    Controller::kModeNeighborhood,
    Controller::kModeLot,
    Controller::kModeLot,
    Controller::kModeLeavingLot,
    Controller::kModeShutDown,
    0,
};

struct World {
    void *globals[32]; // cITSGlobals' objects, by getter slot
    uint32_t dialogAnswer;
    uint32_t windowValue;
    bool isModal, isModified, isPaused;
    bool matchesTutorial;
    bool hasView;
    uint32_t switches;   // bit 0 templatedev, bit 1 nhdev
    uint32_t savedNames; // two bits each: the last neighbourhood, the starting one: 0, 1 missing, 2 empty, 3 there
    uint32_t kinds[4];   // the neighbourhoods' kinds, from kNbh
    uint32_t fieldAC;
    int32_t numbers[3]; // the lots' numbers, from kLot
    uint32_t lotTypes[3];
    uint32_t walk; // the lots of the neighbourhood: a bit each, from kLot
    uint32_t walked;
    uint32_t familyMask; // which lots have a family, by number
    int32_t funds, lotValue;
    bool hasLotValue;
    uint32_t portalMask; // which definitions are portals, by index
    int32_t definitionCount, allDefinitionCount;
    uint32_t memberCount;
    uint32_t segmentMask; // which segments are in the user's folder
    uint32_t segmentSalt;
    uint32_t namedCount;    // how many neighbourhoods GetNamedList adds
    uint32_t filteredCount; // how many templates FilterWith adds
    bool findsSegment, opensRecord, createsRecord, hasStream, hasPortals;
    bool findsPackage;
    bool hasNamedLot;
    bool hasInventory, hasToken;
    uint16_t properties[5];
    bool addsLot;
    bool hasThumbnails, hasThumbnail;
    bool sameRoots;
    bool hasDevice;
    bool hasStrings;
    bool hasContext, hasGroupData;
    bool quietManager; // the globals' getter of the neighbourhood manager is not logged
    bool quietLotType; // the lot's base-lot and type getters are not logged
    bool faults;       // the globals' object table can't be read
    Controller *controller; // the object under test
} gWorld;

// What another part of the game that is called now would find in the controller.
void LogMode()
{
    if (!gWorld.controller) return;
    Ev(gWorld.controller->mModeId);
    Ev(gWorld.controller->mRequestMode);
    Ev(uint32_t(gWorld.controller->mPendingSaveTransitionCount));
}

cRZString gHelpText("the toolbar's help text");
cRZString gLotNames[3];
cRZString gBaseNames[3];
cRZString gPrefixes[4];
cRZString gSavedNames[2];
void *gTokens[2];

void Give(uint32_t where, unsigned fake)
{
    ++F(fake).refs;
    *Pointer<void *>(where) = &F(fake);
}
uint32_t PointerIf(bool there, unsigned fake) { return there ? P(&F(fake)) : 0; }
unsigned IndexFrom(const Obj *self, unsigned first)
{
    for (unsigned i = first; i < kCount; ++i)
        if (self == &F(i)) return i - first;
    std::abort();
}

template <unsigned I> uint32_t GetGlobal(Obj *, uint32_t *) { return P(gWorld.globals[I]); }
template <unsigned I> uint32_t SetGlobal(Obj *, uint32_t *a)
{
    gWorld.globals[I] = Pointer<void>(a[0]);
    return 0;
}

// Takes a getter's own entry (marker, object, slot, argument count) out of the call log, for the narrowed cases.
void Unlog() { svcfx::gEv.resize(svcfx::gEv.size() - 4); }

uint32_t GetNeighborhoodManager(Obj *, uint32_t *)
{
    if (gWorld.quietManager) Unlog();
    return P(gWorld.globals[8]);
}
uint32_t GetObjectTable(Obj *, uint32_t *)
{
    if (gWorld.faults) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
    return P(gWorld.globals[26]);
}

uint32_t SystemService(Obj *, uint32_t *a)
{
    unsigned fake;
    switch (a[1]) {
    case 0x4bb0d269: fake = kSettings; break;
    case 0x6bb22f38: fake = kProperties; break;
    case 0x652294c7: fake = kServer; break;
    case 0x5a4:
        if (a[0] != 0xa417445e || !*GameAddress<uint32_t>(0x10cc2e4)) return 0; // the case has no window manager
        fake = kWindows;
        break;
    case 0x5b637209:
        if (!gWorld.hasView) return 0;
        fake = kView;
        break;
    default: return 0; // a service whose cell a case leaves empty
    }
    Give(a[2], fake);
    return 1;
}
uint32_t ClassObject(Obj *, uint32_t *a)
{
    switch (a[0]) {
    case 0x0bf999e7: Give(a[2], kDefaultLot); return 1;
    case 0xac8a7a2e: Give(a[2], kDefaultNbh); return 1;
    case 0xcd9e27e2: Give(a[2], kSpecification); return 1;
    case 0xad6c43e8: Give(a[2], kReflector); return 1;
    case 0x105231d4: Give(a[2], kContext); return 1;
    }
    return 0;
}
uint32_t SwitchPresent(Obj *, uint32_t *a)
{
    const char *const text = Pointer<const cIGZString>(a[0])->ToChar();
    return std::strcmp(text, "templatedev") == 0 ? gWorld.switches & 1 : gWorld.switches >> 1 & 1;
}
uint32_t PropertyValue(Obj *, uint32_t *a)
{
    const unsigned which = *Pointer<const GZServiceString>(a[0]) == "lastLoadedNeighborhood" ? 0 : 1;
    if ((gWorld.savedNames >> (which * 2) & 3) < 2) return 0;
    const gz::AnyString value(gSavedNames[which]);
    Pointer<cIGZAny>(a[1])->Assign(value);
    return 1;
}

uint32_t LotName(Obj *self, uint32_t *) { return P(&gLotNames[IndexFrom(self, kLot)]); }
uint32_t LotBaseName(Obj *self, uint32_t *) { return P(&gBaseNames[IndexFrom(self, kLot)]); }
uint32_t LotNumber(Obj *self, uint32_t *) { return uint32_t(gWorld.numbers[IndexFrom(self, kLot)]); }
uint32_t LotBase(Obj *self, uint32_t *)
{
    if (gWorld.quietLotType) Unlog();
    F(kBaseLot).value[0] = IndexFrom(self, kLot);
    return P(&F(kBaseLot));
}
uint32_t LotType(Obj *self, uint32_t *)
{
    if (gWorld.quietLotType) Unlog();
    return gWorld.lotTypes[self->value[0]];
}

uint32_t NeighborhoodKind(Obj *self, uint32_t *) { return gWorld.kinds[IndexFrom(self, kNbh)]; }
uint32_t NeighborhoodPrefix(Obj *self, uint32_t *) { return P(&gPrefixes[IndexFrom(self, kNbh)]); }
uint32_t NeighborhoodMatches(Obj *, uint32_t *) { return gWorld.matchesTutorial; }

uint32_t PersistFace(Obj *self, uint32_t *)
{
    F(kFace).value[0] = self->id;
    return P(&F(kFace));
}
uint32_t FaceKey(Obj *self, uint32_t *a)
{
    const uint32_t key[4] = {self->value[0], self->value[0] * 3, 0x77, self->value[0] ^ 0x5555};
    std::memcpy(Pointer<void>(a[0]), key, sizeof(key));
    return a[0];
}
uint32_t FaceGroup(Obj *self, uint32_t *) { return self->value[0] * 7; }

uint32_t NextLot(Obj *, uint32_t *)
{
    while (gWorld.walked < 3) {
        const uint32_t index = gWorld.walked++;
        if (gWorld.walk >> index & 1) return P(&F(kLot + index));
    }
    return 0;
}
uint32_t RewindLots(Obj *self, uint32_t *a)
{
    LogMode();
    gWorld.walked = 0;
    return NextLot(self, a);
}
uint32_t LotByName(Obj *, uint32_t *) { return PointerIf(gWorld.hasNamedLot, kOtherLot); }
uint32_t LotValue(Obj *, uint32_t *a)
{
    if (!gWorld.hasLotValue) return 0;
    *Pointer<int32_t>(a[1]) = gWorld.lotValue;
    *Pointer<uint8_t>(a[2]) = 1;
    *Pointer<uint8_t>(a[3]) = 1;
    return 1;
}
uint32_t FamilyByLot(Obj *, uint32_t *a) { return PointerIf(gWorld.familyMask >> (a[0] & 7) & 1, kFamily); }

uint32_t DefinitionAt(Obj *, uint32_t *a)
{
    F(kDefinition).value[0] = a[0];
    return P(&F(kDefinition));
}
uint32_t DefinitionById(Obj *, uint32_t *a)
{
    F(kDefinition).value[0] = a[0];
    return PointerIf((a[0] & 1) == 0, kDefinition);
}
uint32_t DefinitionIsPortal(Obj *self, uint32_t *) { return gWorld.portalMask >> (self->value[0] & 31) & 1; }
uint32_t DefinitionGroup(Obj *self, uint32_t *) { return self->value[0] + 0x4000; }
uint32_t MemberId(Obj *, uint32_t *a) { return a[0] * 5 + 0x60; }

uint32_t SegmentsForGroup(Obj *, uint32_t *a)
{
    auto *const segments = Pointer<ServiceRefVector>(a[1]);
    const uint32_t count = (a[0] + gWorld.segmentSalt) % 3;
    for (uint32_t i = 0; i < count; ++i) segments->PushBack(&F(kSegment0 + (a[0] + gWorld.segmentSalt * i + i) % 4));
    return 0;
}
uint32_t SegmentPath(Obj *self, uint32_t *a)
{
    const bool inUserFolder = gWorld.segmentMask >> IndexFrom(self, kSegment0) & 1;
    Pointer<cRZString>(a[0])->mString = inUserFolder ? "C:/User/Neighborhoods/a file.package" : "C:/Game/a file.package";
    return 0;
}
uint32_t FindSegment(Obj *, uint32_t *a)
{
    if (!gWorld.findsSegment) return 0;
    Give(a[2], kSegment0);
    return 1;
}
uint32_t OpenSegment(Obj *, uint32_t *a)
{
    LogChars(Pointer<const char>(a[3]));
    LogChars(Pointer<const char>(a[4]));
    Give(a[1], kSegment1);
    return 1;
}
uint32_t FindSegmentWithKey(Obj *, uint32_t *a)
{
    if (!gWorld.findsPackage) return 0;
    Give(a[1], kSegment2);
    return 1;
}
uint32_t OpenRecord(Obj *, uint32_t *a)
{
    if (!gWorld.opensRecord) return 0;
    Give(a[1], kRecord);
    return 1;
}
uint32_t CreateRecord(Obj *, uint32_t *a)
{
    if (!gWorld.createsRecord) return 0;
    Give(a[1], kRecord);
    return 1;
}
uint32_t RecordQuery(Obj *, uint32_t *a)
{
    if (!gWorld.hasStream) return 0;
    Give(a[1], kStream);
    return 1;
}
uint32_t StreamOwner(Obj *, uint32_t *a)
{
    auto *const owner = Pointer<cIGZVariant>(a[0]);
    Ev(owner->GetType());
    Ev(owner->ValUint32());
    owner->AddRef();
    owner->Release();
    return 0;
}

uint32_t NamedNeighborhoods(Obj *, uint32_t *a)
{
    for (uint32_t i = 0; i < gWorld.namedCount; ++i) Pointer<ServiceRefVector>(a[1])->PushBack(&F(kOtherNbh + i % 2));
    return gWorld.namedCount != 0;
}
void LogFilter(const cTSTemplatesToInstallFilter &filter)
{
    Ev(filter.mCategories);
    Ev(uint32_t(filter.mInstalledEnd - filter.mInstalledBegin));
    for (void **p = filter.mInstalledBegin; p != filter.mInstalledEnd; ++p) Ev(Norm(P(*p)));
    Ev(uint32_t(filter.mInstalledCapacity - filter.mInstalledBegin));
}
uint32_t FilterNeighborhoods(Obj *, uint32_t *a)
{
    auto *const filter = Pointer<cTSTemplatesToInstallFilter>(a[1]);
    LogFilter(*filter);
    Ev(static_cast<cITSNeighborhoodInfoFilter *>(filter)->Accept(&F(kNbh)));
    for (uint32_t i = 0; i < gWorld.filteredCount; ++i) Pointer<ServiceRefVector>(a[0])->PushBack(&F(kOtherNbh + i % 2));
    return gWorld.filteredCount;
}

uint32_t LotInventory(Obj *, uint32_t *) { return PointerIf(gWorld.hasInventory, kInventory); }
uint32_t FindToken(Obj *, uint32_t *a)
{
    *Pointer<void *>(a[0]) = &gTokens[gWorld.hasToken ? 0 : 1];
    return a[0];
}
uint32_t TokensEnd(Obj *, uint32_t *a)
{
    *Pointer<void *>(a[0]) = &gTokens[1];
    return a[0];
}
// Only ax is the answer.
uint32_t TokenProperty(Obj *, uint32_t *a)
{
    const uint32_t index = a[0] & 0xffff;
    return 0x7ab10000 | (index < 5 ? gWorld.properties[index] : 0);
}

uint32_t ThumbnailService(Obj *, uint32_t *) { return PointerIf(gWorld.hasThumbnails, kThumbnails); }
uint32_t NeighborhoodThumbnail(Obj *, uint32_t *a)
{
    if (gWorld.hasThumbnail) Give(a[2], kThumbnail);
    return gWorld.hasThumbnail;
}
uint32_t StringPool(Obj *, uint32_t *) { return PointerIf(gWorld.hasStrings, kStrings); }

// The portals' module has a virtual base, so it is a real object.
class FakePortals final : public nTSSG::cIObjectModule {
public:
    static void Note(uint32_t what) { Ev(0x504f0000 | what); }
    bool QueryInterface(uint32_t, void **) override { return Note(100), false; }
    uint32_t AddRef() override { return Note(101), 2; }
    uint32_t Release() override { return Note(102), 1; }
    bool UnidentifiedEdithSlot3(uint32_t, void **, cITSObjectSelector *, cIGZUnknown *) override { return Note(103), false; }
    void AddTSObject(void *) override { Note(104); }
    void FlushPending(cITSObject *) override { Note(105); }
    void UnidentifiedEdithSlot6(cITSObject *) override { Note(106); }
    void RemoveTSObject(void *) override { Note(107); }
    bool UnidentifiedEdithSlot8() override { return Note(108), false; }
    bool UnidentifiedEdithSlot9(cITSObjectFileRef *) override { return Note(109), false; }
    bool UnidentifiedEdithSlot10(cITSObjectFileRef *) override { return Note(110), false; }
    bool UnidentifiedEdithSlot11(void *) override { return Note(111), false; }
    bool UnidentifiedEdithSlot12(void *) override { return Note(112), false; }
    nTSSG::cObjectModule *GetModule() override { return Note(113), nullptr; }
    nTSSG::cObjectModule *GetModuleAgain() override { return Note(114), nullptr; }
    void Register() override { Note(0); }
    void Shutdown() override { Note(1); }
    void Show() override { Note(2); }
    void Hide() override { Note(3); }
    void AddPending(nTSSG::cIPortalNode *) override { Note(4); }
    void RefreshNodes() override { Note(5); }
    void UpdatePositions() override { Note(6); }
    void SetNodesParameter(uint32_t) override { Note(7); }
    void SetNodesEnabled(uint8_t) override { Note(8); }
    void GetNodes(void *) override { Note(9); }
} gPortals;

uint32_t ObjectModule(Obj *, uint32_t *a)
{
    if (!gWorld.hasPortals) return 0;
    *Pointer<nTSSG::cIObjectModule *>(a[2]) = &gPortals;
    return 1;
}

// ---- Setting the fakes up ----

template <unsigned I, auto Get, auto Set> void Global()
{
    On<Get>(kGlobals, &GetGlobal<I>);
    On<Set>(kGlobals, &SetGlobal<I>);
}

void ConfigureGlobals()
{
    using G = cITSGlobals;
    Global<3, &G::GetSimulator, &G::SetSimulator>();
    Global<4, &G::GetWantFearService, &G::SetWantFearService>();
    Global<5, &G::GetMemorySimulator, &G::SetMemorySimulator>();
    Global<6, &G::GetNeighborhood, &G::SetNeighborhood>();
    Global<7, &G::GetUnidentified34, &G::SetUnidentified34>();
    Global<8, &G::GetNeighborhoodManager, &G::SetNeighborhoodManager>();
    Global<9, &G::GetFamilyManager, &G::SetFamilyManager>();
    Global<10, &G::GetNeighborManager, &G::SetNeighborManager>();
    Global<11, &G::GetNeighborhoodTerrain, &G::SetNeighborhoodTerrain>();
    Global<12, &G::GetOccupantManager, &G::SetUnidentified6C>();
    Global<13, &G::GetLot, &G::SetLot>();
    Global<14, &G::GetLotCatalog, &G::SetLotCatalog>();
    Global<17, &G::GetGlobalInventory, &G::SetGlobalInventory>();
    Global<18, &G::GetRouteManager, &G::SetRouteManager>();
    Global<19, &G::GetAttractionManager, &G::SetAttractionManager>();
    Global<20, &G::GetEnvironmentScoreManager, &G::SetEnvironmentScoreManager>();
    On<&G::GetConfigurationManager>(kGlobals, &GetGlobal<21>);
    Global<24, &G::GetObjectDefTable, &G::SetObjectDefTable>();
    Global<25, &G::GetObjectTypeAttributes, &G::SetObjectTypeAttributes>();
    Global<26, &G::GetObjectTable, &G::SetObjectTable>();
    On<&G::GetNeighborhoodManager>(kGlobals, &GetNeighborhoodManager);
    On<&G::GetObjectTable>(kGlobals, &GetObjectTable);
    Global<28, &G::GetNeighborGeneticDataTable, &G::SetNeighborGeneticDataTable>();
    Global<29, &G::GetUnidentified84, &G::SetUnidentified84>();
    Global<30, &G::GetCameraEffectsSupport, &G::SetCameraEffectsSupport>();
    On<&G::GetGameStateController>(kGlobals); // asked when the controller's cell is empty
}

uint32_t LogModeOnly(Obj *, uint32_t *)
{
    LogMode();
    return 1;
}
// The game goes on behind a dialog, so a request that comes in may change the controller.
uint32_t AnswerDialog(Obj *, uint32_t *)
{
    LogMode();
    gWorld.controller->mModeId = 0x11111111;
    gWorld.controller->mRequestMode = 0x22222222;
    gWorld.controller->mPendingSaveTransitionCount = 5;
    return gWorld.dialogAnswer;
}

void ConfigureServices()
{
    On<&cIGZFrameWork::GetSystemService>(kFramework, &SystemService);
    On<&cIGZFrameWork::Quit>(kFramework, &LogModeOnly);
    On<&cIGZFrameWork::CommandLine>(kFramework, &F(kCmdLine));
    On<static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)>(kFramework, &ClassObject);
    On<static_cast<bool (cIGZCmdLine::*)(const cIGZString &) const>(&cIGZCmdLine::IsSwitchPresent)>(kCmdLine, &SwitchPresent);
    On<&cIGZMessageServer2::MessageSend>(kServer, &LogModeOnly);
    On<&cIGZMessageServer2::MessagePost>(kServer, 1u);
    On<&cIGZMessageServer2::AddNotification>(kServer, 1u);
    F(kServer).Set(6, "pd", 1u); // the controllers' message ids go when they are destroyed
    On<&cIGZPropertySetString::SetProperty>(kSettings, &LogModeOnly, ".a");
    On<&cIGZPropertySetString::GetPropertyValue>(kSettings, &PropertyValue, ".x");
    On<&cIGZPropertyManagerString::AddNotification>(kProperties, 1u, "...a");
    On<&cIGZWinMgr::IsModal>(kWindows, uint32_t(gWorld.isModal));
    On<&cIGZWinMgr::DoMessageBox>(kWindows, 0u, "sp"); // the caption is the image's own string
    On<&cIGZWinMgr::SetDesignHeight>(kWindows);
    On<&cITSMainToolbar::MarkModified>(kToolbar);
    On<&cITSMainToolbar::IsModified>(kToolbar, uint32_t(gWorld.isModified));
    On<&cITSMainToolbar::GetGameTitle>(kToolbar, P(&gHelpText));
    On<&cITSMainToolbar::ShowDialog>(kToolbar, &AnswerDialog);
    On<&cITSMainToolbar::GetNeighborhoodPanel>(kToolbar, PointerIf(gWorld.windowValue != 0, kWindowE0));
    F(kWindowE0).Set(3, "", gWorld.windowValue);
    On<&cITSUIServiceManager::GetService3>(kUIServices, &ThumbnailService);
    F(kThumbnails).Set(52, "pdx", 0, &NeighborhoodThumbnail); // the out-parameter is only an address
    F(kSpecification).Set(6, "p");
    F(kSpecification).Set(11, "p");
    On<&cITSCommonSystem::GetStringPool>(kCommon, &StringPool);
    On<&cITSStringPool::PurgeUnused>(kStrings);
    On<&nTSCASCore::cITSBinCatalog::AddSource>(kCatalog, 1u);
    On<&nTSCASCore::cITSBinCatalog::RemoveSource>(kCatalog, 1u);
    On<&nGZEvent::cIGZEventReflector::ReflectRegistered>(kReflector);
    On<&nGZEvent::cIGZEventReflector::SetTarget>(kReflector);
    On<&nGZEvent::cIGZEventReflector::Reflect>(kReflector);
}

void ConfigurePersist()
{
    On<&cITSPersistSystem::GetResourceManager>(kPersist, &F(kResources));
    On<&cITSPersistSystem::GetGroupIdForPath>(kPersist, 0x1234u, "s");
    On<&cITSPersistSystem::OpenSegmentFromValues>(kPersist, &OpenSegment, ".x.xx..");
    On<&cITSPersistSystem::ReleaseSegmentsForFile>(kPersist, 1u, "s.");
    On<&cITSPersistSystem::FindSegment>(kPersist, &FindSegment, "k.x");
    On<&cITSPersistSystem::AgeCaches>(kPersist);
    On<&cITSPersistSystem::GetSegmentsForGroup>(kPersist, &SegmentsForGroup, ".v");
    On<&cITSPersistSystem::FlushRollbackSegments>(kPersist, 1u, "v");
    On<&cITSPersistSystem::CommitSegmentsWithBackup>(kPersist, 1u, "v.");
    On<&cITSPersistSystem::CommitSegments>(kPersist, 1u, "v");
    On<&cITSPersistSystem::SetKeyedObject>(kPersist);
    On<&cITSPersistSystem::GetKeyedObject>(kPersist, PointerIf(gWorld.hasContext, kContext));
    On<&cITSPersistContext::ReleaseResources>(kContext, 1u);
    On<&cIGZPersistResourceManager::ForgetResource>(kResources, 1u);
    On<&cIGZPersistResourceManager::RemoveSegment>(kResources, 1u);
    On<&cIGZPersistResourceManager::FindSegmentWithKey>(kResources, &FindSegmentWithKey);
    On<&cIGZPersistResource::GetKey>(kFace, &FaceKey);
    On<&cIGZPersistResource::GetGroup>(kFace, &FaceGroup);
    for (unsigned segment = kSegment0; segment <= kSegment3; ++segment) {
        On<&cIGZPersistDBSegment::Flush>(segment, 1u);
        On<&cIGZPersistDBSegment::GetPath>(segment, &SegmentPath, "x");
        On<&cIGZPersistDBSegment::OpenRecord>(segment, &OpenRecord);
        On<&cIGZPersistDBSegment::CreateNewRecord>(segment, &CreateRecord);
        On<&cIGZPersistDBSegment::CloseRecord>(segment, 1u);
    }
    F(kRecord).Set(0, "dx", 0, &RecordQuery); // the out-parameter is only an address
    On<&cIGZOStream::SetUint32>(kStream, 1u);
    On<&cIGZOStream::SetOwner>(kStream, &StreamOwner, "x");
}

void ConfigureLots()
{
    for (unsigned lot : {kLot, kOtherLot, kDefaultLot}) {
        On<&cITSLotInfo::GetBaseLotInfo>(lot, &LotBase);
        On<&cITSLotInfo::SetName>(lot, 0u, "s");
        On<&cITSLotInfo::GetName>(lot, &LotName);
        On<&cITSLotInfo::SetLotNumber>(lot);
        On<&cITSLotInfo::GetLotNumber>(lot, &LotNumber);
        On<&cITSLotInfo::GetBaseName>(lot, &LotBaseName);
        On<&cITSLotInfo::AsPersistResource>(lot, &PersistFace);
        On<&cITSLotInfo::SetUnidentified4C>(lot);
        On<&cITSLotInfo::RemoveConnectionByFirst>(lot, 1u);
    }
    On<&cITSBaseLotInfo::SetLotType>(kBaseLot);
    On<&cITSBaseLotInfo::GetLotType>(kBaseLot, &LotType);
    On<&cITSBaseLotInfo::SetName>(kBaseLot);
    On<&cITSBaseLotInfo::MarkChanged>(kBaseLot);
    On<&cITSBaseLotInfo::ClearFlags>(kBaseLot);
    On<&cITSLot::Shutdown>(kPlayedLot, 1u);
    On<&cITSLotCatalog::Shutdown>(kLotCatalog, 1u);
    On<&cITSLotCatalog::AddNeighborhoodLot>(kLotCatalog, uint32_t(gWorld.addsLot));
}

void ConfigureNeighborhoods()
{
    for (unsigned info : {kNbh, kOtherNbh, kSubNbh, kDefaultNbh}) {
        On<&cITSNeighborhoodInfo::GetFilePrefix>(info, &NeighborhoodPrefix);
        On<&cITSNeighborhoodInfo::SetNumber>(info);
        On<&cITSNeighborhoodInfo::GetNumber>(info, 0x12345u + info);
        On<&cITSNeighborhoodInfo::MatchesName>(info, &NeighborhoodMatches);
        On<&cITSNeighborhoodInfo::SetKind>(info);
        On<&cITSNeighborhoodInfo::GetKind>(info, &NeighborhoodKind);
        On<&cITSNeighborhoodInfo::GetFieldAC>(info, gWorld.fieldAC);
        On<&cITSNeighborhoodInfo::AsPersistResource>(info, &PersistFace);
        On<&cITSNeighborhoodInfo::Unload>(info);
        F(info).Set(14, "d", 0u); // the template filter's question about a template
    }
    On<&cITSNeighborhoodManager::Clear>(kNbhManager);
    On<&cITSNeighborhoodManager::Save>(kNbhManager, 1u);
    On<&cITSNeighborhoodManager::GetByName>(kNbhManager, &F(kNbh));
    On<&cITSNeighborhoodManager::GetNamedList>(kNbhManager, &NamedNeighborhoods, ".v");
    On<&cITSNeighborhoodManager::FilterWith>(kNbhManager, &FilterNeighborhoods, "vx");

    On<&cITSNeighborhood::GetSecondOwner>(kNeighborhood, PointerIf(gWorld.hasGroupData, kGroupData));
    On<&cITSNeighborhood::RemoveLotReferences>(kNeighborhood, 1u);
    On<&cITSNeighborhood::GetLotValue>(kNeighborhood, &LotValue);
    On<&cITSNeighborhood::GetLotInventory>(kNeighborhood, &LotInventory);
    On<&cITSNeighborhood::RewindLots>(kNeighborhood, &RewindLots);
    On<&cITSNeighborhood::NextLot>(kNeighborhood, &NextLot);
    On<&cITSNeighborhood::FindLotByName>(kNeighborhood, &LotByName);
    On<&cITSNeighborhood::RemoveLot>(kNeighborhood, 1u);
    On<&cITSNeighborhoodGroupData::SaveAll>(kGroupData, 1u);
    On<&cITSNHoodTerrain::Shutdown>(kTerrain, 1u);
    On<&cITSNHoodTerrain::AsPersistResource>(kTerrain, &PersistFace);
    On<&cITSNHoodOccupantManager::Shutdown>(kOccupants, 1u);
    On<&cITSNHoodOccupantManager::AsPersistResource>(kOccupants, &PersistFace);
}

void ConfigurePeopleAndObjects()
{
    On<&cITSFamilyManager::UnregisterMessages>(kFamilies, 1u);
    On<&cITSFamilyManager::Unload>(kFamilies);
    On<&cITSFamilyManager::FindFamilyByLot>(kFamilies, &FamilyByLot);
    On<&cITSFamily::CountMembers>(kFamily, gWorld.memberCount);
    On<&cITSFamily::GetMemberId>(kFamily, &MemberId);
    On<&cITSFamily::GetFamilyId>(kFamily, 0x4321u);
    On<&cITSFamily::SetHomeLot>(kFamily);
    On<&cITSFamily::SetBusinessLot>(kFamily);
    On<&cITSFamily::GetFunds>(kFamily, uint32_t(gWorld.funds));
    On<&cITSFamily::SetFunds>(kFamily);
    On<&cITSFamily::SetField70>(kFamily);
    On<&cITSNeighborManager::UnregisterMessages>(kNeighbors, 1u);
    On<&cITSNeighborManager::Reset>(kNeighbors);
    On<&cITSNeighborManager::GetPersistFace>(kNeighbors, &PersistFace);
    On<&cITSNeighborGeneticDataTable::Clear>(kGenetics, 1u);
    On<&cITSNeighborGeneticDataTable::GetPersistResource>(kGenetics, &PersistFace);
    On<&cITSFamilyRelationshipArray::Clear>(kRelations, 1u);
    On<&cITSFamilyRelationshipArray::GetPersistResource>(kRelations, &PersistFace);
    On<&cITSInventory::FindToken>(kInventory, &FindToken);
    On<&cITSInventory::TokensEnd>(kInventory, &TokensEnd);
    F(kInventory).Set(3, "p", 1u);
    On<&cITSInventoryToken::GetProperty>(kToken, &TokenProperty);

    On<&cITSSimulator::Shutdown>(kSimulator);
    On<&cITSSimulator::Reset>(kSimulator);
    On<&cITSSimulator::SetGlobal>(kSimulator);
    On<&cITSSimulator::Unpause>(kSimulator);
    On<&cITSSimulator::IsPaused>(kSimulator, uint32_t(gWorld.isPaused));
    On<&cITSSimulator::SetClockState>(kSimulator);
    F(kObjects).Set(4, "");
    F(kObjects).Set(8, "d");
    F(kObjects).Set(12, "ddx", 0, &ObjectModule); // the out-parameter is only an address
    F(kObjects).Set(13, "d", 1u);
    F(kObjects).Set(24, "");
    On<&cITSObjectFolder::Shutdown>(kDefinitions);
    On<&cITSObjectFolder::GetObjectCount>(kDefinitions, uint32_t(gWorld.definitionCount));
    On<&cITSObjectFolder::GetAllObjectCount>(kDefinitions, uint32_t(gWorld.allDefinitionCount));
    On<&cITSObjectFolder::GetObjectAt>(kDefinitions, &DefinitionAt);
    On<&cITSObjectFolder::FindObject>(kDefinitions, &DefinitionById);
    On<&cITSObjectFolder::CollectTagged>(kDefinitions);
    On<&cITSObjectSelector::IsPortalType>(kDefinition, &DefinitionIsPortal);
    On<&cITSObjectSelector::SetCatalogResource>(kDefinition);
    On<&cITSObjectSelector::GetGroup>(kDefinition, &DefinitionGroup);
    On<&cITSObjectTypeAttributeManager::GetPersistFace>(kAttributes, &PersistFace);
    On<&cITSObjectTypeAttributeManager::Clear>(kAttributes);

    On<&cITSRouteManager::Shutdown>(kRoutes);
    On<&cITSEnvironmentScoreManager::Shutdown>(kScores);
    On<&nTSSG::cICameraEffectsSupport::Shutdown>(kCamera, 1u);
    On<&cITSWantSimulator::Shutdown>(kWants, 1u);
    F(kAttraction).Set(4, "");
    F(kMemory).Set(4, "");
    On<&cITSConfigurationManager::SetActiveDevice>(kConfiguration);
}

void ConfigureFakes()
{
    svcfx::ResetAll();
    for (unsigned i = svcfx::kFakes; i < kCount; ++i) F(i).Reset(200 + i);
    ConfigureGlobals();
    ConfigureServices();
    ConfigurePersist();
    ConfigureLots();
    ConfigureNeighborhoods();
    ConfigurePeopleAndObjects();
}

// ---- The image's globals and the stand-ins ----

void *__cdecl GameNew(size_t size)
{
    void *const block = ::operator new(size);
    std::memset(block, 0, size);
    return block;
}
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }

void Note(uint32_t what) { Ev(0x57000000 | what); }

cTSString *__fastcall StandText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    Note(1);
    for (uint32_t word : {uint32_t(table), uint32_t(entry), group, type}) Ev(word);
    std::memset(static_cast<void *>(self), 0, sizeof(*self));
    ::new (&self->mString) cRZString;
    self->mString.mString = "a text of the string table that needs its own block, number ";
    self->mString.mString += char('0' + entry);
    return self;
}
bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Note(2);
    for (uint32_t word : {id, a, b, uint32_t(mask)}) Ev(word);
    static_cast<cRZString *>(out)->mString = id == 0x4c4324c5 || gWorld.sameRoots ? "C:/User/" : "C:/Game/";
    return true;
}
bool __cdecl StandAddOption(uint32_t group, uint32_t id, const char *text, uint32_t flag, int32_t length)
{
    Note(3);
    for (uint32_t word : {group, id, flag, uint32_t(length)}) Ev(word);
    LogChars(text);
    return true;
}
uint32_t __cdecl StandMask()
{
    Note(4);
    return 0x2f7;
}
bool __cdecl StandCopy(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    Note(5);
    LogString(&from);
    LogString(&to);
    Ev(overwrite);
    return true;
}
bool __cdecl StandLotsPath(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    Note(6);
    LogChars(name);
    Ev(userData);
    Ev(uint32_t(mask));
    static_cast<cRZString *>(out)->mString = userData ? "C:/User/Tutorial/Lots/" : "C:/Game/Tutorial/Lots/";
    return true;
}
bool __cdecl StandWeather(cITSNeighborhoodInfo *info)
{
    Note(7);
    Ev(Norm(P(info)));
    LogMode();
    return true;
}
void *__cdecl StandDevice()
{
    Note(8);
    return gWorld.hasDevice ? &F(kDevice) : nullptr;
}

constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t kUIServicesCell = 0x10cc2a0;
constexpr uint32_t kControllerCell = 0x10cc2a8;
constexpr uint32_t kWindowsCell = 0x10cc2e4;
constexpr uint32_t kCatalogCell = 0x10faf78;
constexpr struct {
    uint32_t cell;
    Fake fake;
} kCells[] = {
    {svcfx::kAppCell, kGlobals},
    {svcfx::kPersistCell, kPersist},
    {svcfx::kMessageServerCell, kServer},
    {0x10c9378, kFramework},
    {kToolbarCell, kToolbar},
    {kUIServicesCell, kUIServices},
    {0x10cc2ac, kSimulator},
    {kWindowsCell, kWindows},
    {0x10f51ac, kWindows}, // GetCachedServiceObjectD
    {0x10faf64, kCommon},
    {kCatalogCell, kCatalog},
    {0x10cc8ec, kCas},   // the CAS system
    {0x10cc458, kScene}, // the scene graph system
    {0x10cc290, kSimSystem},
    {kControllerCell, kFramework}, // then the object under test
};

struct Image {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn text{0x1d0e90,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                        &StandText};
    shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &StandOptionText};
    shape::StandIn addOption{0x1d0d10, &appinit::AddAppOption, &StandAddOption};
    shape::StandIn mask{0xb39380, &appinit::GetOptionMask, &StandMask};
    shape::StandIn copy{0x1c0ff8, &cRZFile::CopyPath, &StandCopy};
    shape::StandIn lotsPath{0xc0b29b, &BuildNeighborhoodLotsPathFromChars, &StandLotsPath};
    shape::StandIn weather{0xc49442, &cTSLoadNeighborhoodController::ApplyNeighborhoodWeather, &StandWeather};
    shape::StandIn device{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &StandDevice};

    Image()
    {
        svcfx::gFrameworkIndex = kFramework;
        for (const auto &[cell, fake] : kCells) globals.Set(cell, &F(fake)); // remembered, and restored at the end
    }
    static void Fill(Controller *controller)
    {
        for (const auto &[cell, fake] : kCells) *GameAddress<uint32_t>(cell) = P(&F(fake));
        *GameAddress<uint32_t>(kControllerCell) = P(controller);
    }
};
void Empty(uint32_t cell) { *GameAddress<uint32_t>(cell) = 0; }

// ---- The object under test ----

constexpr int kSides = 3;

struct Box {
    alignas(8) uint8_t bytes[sizeof(Controller)];
};

Controller *Make(void *storage, int side)
{
    std::memset(storage, 0, sizeof(Controller));
    auto *const object = ::new (storage) Controller;
    if (side < 2) {
        void *const tables[2] = {GameAddress<void>(gsc_tables::kOriginalVTable),
                                 GameAddress<void>(gsc_tables::kOriginalTargetVTable)};
        std::memcpy(storage, tables, sizeof(tables));
    }
    return object;
}

template <class T> void Hold(cRZAutoRefCount<T> &member, unsigned fake) { member = FakeAs<T>(fake); }

uint32_t Pick(std::mt19937 &rng, std::initializer_list<uint32_t> choices)
{
    return choices.begin()[rng() % choices.size()];
}

void DrawWorld(std::mt19937 &rng)
{
    constexpr const char *kNames[] = {"CAS!", "YACAS!", "cas!", "CAS", "", "a lot with a name longer than the small buffer"};
    constexpr const char *kPrefixes[] = {"N001", "N001", "n001", "a neighborhood's prefix"};
    World &w = gWorld;
    w = World{};
    const auto maybe = [&](unsigned slot, unsigned fake) { w.globals[slot] = rng() % 5 ? &F(fake) : nullptr; };
    maybe(3, kSimulator);
    maybe(4, kWants);
    maybe(5, kMemory);
    maybe(6, kNeighborhood);
    maybe(7, kUnidentified34);
    maybe(8, kNbhManager);
    maybe(9, kFamilies);
    maybe(10, kNeighbors);
    maybe(11, kTerrain);
    maybe(12, kOccupants);
    maybe(13, kPlayedLot);
    maybe(14, kLotCatalog);
    maybe(17, kInventory);
    maybe(18, kRoutes);
    maybe(19, kAttraction);
    maybe(20, kScores);
    maybe(21, kConfiguration);
    maybe(24, kDefinitions);
    maybe(25, kAttributes);
    maybe(26, kObjects);
    maybe(28, kGenetics);
    maybe(29, kRelations);
    maybe(30, kCamera);
    w.dialogAnswer = Pick(rng, {0x5301814c, 0x53018147, 0x53018149, 0x53018148, 0});
    w.windowValue = rng() % 4 ? rng() | 1 : 0;
    w.isModal = rng() % 4 == 0;
    w.isModified = rng() % 2;
    w.isPaused = rng() % 2;
    w.matchesTutorial = rng() % 4 != 0;
    w.hasView = rng() % 4 != 0;
    w.switches = rng() % 4 ? 0 : rng() % 4;
    w.savedNames = rng() % 16;
    for (uint32_t &kind : w.kinds) kind = Pick(rng, {4, 4, 1, 0, 0x12345});
    w.fieldAC = rng() % 2 ? rng() : 0;
    for (int32_t &number : w.numbers) number = int32_t(rng() % 3 ? rng() % 8 : rng());
    for (uint32_t &type : w.lotTypes) type = Pick(rng, {0, 1, 2, 3, 9, 9, 0x109});
    w.walk = rng() % 8;
    w.familyMask = rng();
    w.funds = int32_t(rng() % 100000) - 20000;
    w.lotValue = int32_t(rng() % 100000);
    w.hasLotValue = rng() % 4 != 0;
    w.portalMask = rng();
    w.definitionCount = int32_t(rng() % 3);
    w.allDefinitionCount = w.definitionCount + int32_t(rng() % 5) - 1;
    w.memberCount = rng() % 5;
    w.segmentMask = rng() % 16;
    w.segmentSalt = rng() % 60;
    w.namedCount = rng() % 4;
    w.filteredCount = rng() % 4;
    w.findsSegment = rng() % 4 != 0;
    w.opensRecord = rng() % 2;
    w.createsRecord = rng() % 4 != 0;
    w.hasStream = rng() % 4 != 0;
    w.hasPortals = rng() % 4 != 0;
    w.findsPackage = rng() % 4 != 0;
    w.hasNamedLot = rng() % 4 != 0;
    w.hasInventory = rng() % 5 != 0;
    w.hasToken = rng() % 5 != 0;
    for (uint16_t &property : w.properties) property = uint16_t(rng());
    w.properties[1] = uint16_t(Pick(rng, {0, 1, 2, 3, 0x8000, 0xffff, 0x7fff}));
    w.addsLot = rng() % 3 != 0;
    w.hasThumbnails = rng() % 4 != 0;
    w.hasThumbnail = rng() % 4 != 0;
    w.sameRoots = rng() % 4 == 0;
    w.hasDevice = rng() % 4 != 0;
    w.hasStrings = rng() % 4 != 0;
    w.hasContext = rng() % 4 != 0;
    w.hasGroupData = rng() % 3 != 0;
    for (cRZString &name : gBaseNames) name.mString = kNames[rng() % std::size(kNames)];
    for (cRZString &name : gLotNames) name.mString = kNames[3 + rng() % 3];
    for (cRZString &prefix : gPrefixes) prefix.mString = kPrefixes[rng() % std::size(kPrefixes)];
    gSavedNames[0].mString = (w.savedNames & 3) == 2 ? "" : "the last neighborhood loaded";
    gSavedNames[1].mString = (w.savedNames >> 2) == 2 ? "" : "a starting neighborhood";
    gTokens[0] = &F(kToken);
}

// The members, with every reference that is always there in the game.
void DrawMembers(Controller &c, std::mt19937 &rng)
{
    const auto info = [&] { return unsigned(kNbh + rng() % 3); };
    Hold(c.mCurrentLot, rng() % 3 ? kLot : kOtherLot);
    Hold(c.mDestinationLotInfo, kOtherLot);
    Hold(c.mNeighborhoodInfo, info());
    Hold(c.mPreviousNeighborhoodInfo, info());
    Hold(c.mDestinationNeighborhoodInfo, info());
    Hold(c.mDefaultNeighborhoodInfo, kDefaultNbh);
    Hold(c.mDefaultLotInfo, kDefaultLot);
    if (rng() % 2) Hold(c.mLotBefore, kOtherLot);
    c.mModeId = kModes[rng() % std::size(kModes)];
    c.mRequestMode = kModes[rng() % std::size(kModes)];
    c.mMakingLotTemplate = rng() % 2;
    c.mRequestedApartment = int32_t(rng());
    c.mNeighborhoodPanelMode = rng();
    c.mLotTransition.mActive = rng() % 2;
    c.mLotTransition.mUnidentified01 = rng() % 2;
    c.mLotTransition.mUnidentified04 = rng();
    c.mLotTransition.mLotNumber = int32_t(rng() % 8);
    c.mLotTransition.mUnidentified0c = rng();
    c.mLotTransition.mUnidentified10 = uint8_t(rng());
    c.mDeferLoadStep = rng() % 4 == 0;
    c.mLeavingGame = rng() % 3 == 0;
    c.mEndLotTransition = rng() % 2;
    c.mPendingSaveTransitionCount = int32_t(rng() % 4) - 1;
    c.mResetNeighborhoodAllowCount = int32_t(rng() % 4) - 1;
}

void CaptureVector(Blob &b, const ServiceRefVector &v)
{
    b.push_back(v.Size());
    b.push_back(uint32_t(v.mEnd - v.mFirst));
    for (void **p = v.mFirst; p != v.mLast; ++p) b.push_back(Norm(P(*p)));
}

void CaptureObject(Blob &b, const Controller &c)
{
    b.push_back(c.mRefCount);
    b.push_back(uint32_t(c.mMessageIds.size()));
    b.push_back(c.mModeId);
    b.push_back(Norm(P(c.mCurrentLot.Get())));
    b.push_back(Norm(P(c.mDestinationLotInfo.Get())));
    b.push_back(Norm(P(c.mNeighborhoodInfo.Get())));
    b.push_back(Norm(P(c.mPreviousNeighborhoodInfo.Get())));
    b.push_back(Norm(P(c.mDestinationNeighborhoodInfo.Get())));
    b.push_back(Norm(P(c.mEventReflector.Get())));
    b.push_back(Norm(P(c.mLotBefore.Get())));
    b.push_back(Norm(P(c.mDefaultNeighborhoodInfo.Get())));
    b.push_back(Norm(P(c.mDefaultLotInfo.Get())));
    for (uint32_t word :
         {uint32_t(c.mMakingLotTemplate), uint32_t(c.mInstallingTemplates), c.mRequestMode, uint32_t(c.mRequestedApartment),
          c.mNeighborhoodPanelMode, uint32_t(c.mLotTransition.mActive), uint32_t(c.mLotTransition.mUnidentified01),
          uint32_t(c.mLotTransition.mUnidentified04), uint32_t(c.mLotTransition.mLotNumber),
          uint32_t(c.mLotTransition.mUnidentified0c), uint32_t(c.mLotTransition.mUnidentified10), uint32_t(c.mDeferLoadStep),
          uint32_t(c.mLeavingGame), uint32_t(c.mEndLotTransition), uint32_t(c.mPendingSaveTransitionCount),
          uint32_t(c.mResetNeighborhoodAllowCount)})
        b.push_back(word);
    CaptureVector(b, c.mImportPackages);
    CaptureVector(b, c.mLinkedObjects);
    CaptureVector(b, c.mItems);
}

struct Case {
    difftest::Context &ctx;
    Controller &c;
    int side;
    std::mt19937 &rng;

    // The original on side 0, ours otherwise.
    template <class Fn, class Ours> Fn Function(uint32_t rva, Ours ours) const
    {
        return side == 0 ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(ours);
    }
};

// Draws a world and an object, runs `act` on each side and compares everything it left. `prepare` adds to what was drawn;
// nothing it does is compared.
template <class Prepare, class Act>
void RunPrepared(difftest::Context &ctx, const char *what, uint32_t cases, Prepare prepare, Act act)
{
    Image image;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            std::mt19937 rng(seed * 2654435761u + 91);
            DrawWorld(rng);
            ConfigureFakes();
            Box box;
            Controller *const c = Make(box.bytes, side);
            Image::Fill(c);
            gWorld.controller = c;
            DrawMembers(*c, rng);
            prepare(Case{ctx, *c, side, rng});
            svcfx::gEv.clear();
            {
                difftest::AllocationCounter allocations;
                act(Case{ctx, *c, side, rng});
                allocations.Stop();
                Ev(uint32_t(allocations.Blocks()));
            }
            Blob &b = blobs[side];
            b = svcfx::gEv;
            for (unsigned i = 0; i < kCount; ++i) b.push_back(uint32_t(F(i).refs));
            CaptureObject(b, *c);
            gWorld.controller = nullptr;
            c->cTSGameStateController::~cTSGameStateController();
        }
        for (int side = 1; side < kSides; ++side) svcfx::Same(ctx, blobs[0], blobs[side], what, seed * 10 + uint32_t(side));
    }
}

template <class Act> void Run(difftest::Context &ctx, const char *what, uint32_t cases, Act act)
{
    RunPrepared(ctx, what, cases, [](const Case &) {}, act);
}

// A message handed to a step, as DoMessage hands on the one it was given. Its state afterwards is compared.
class Reply {
public:
    Reply() : mMessage(new cRZMessage2Standard)
    {
        mMessage->SetType(0x1234);
        mMessage->SetData2(0x222);
        mMessage->SetData3(0x333);
        mMessage->SetIGZUnknown(FakeAs<cIGZUnknown>(kThumbnail));
    }
    ~Reply() { LogMessage(mMessage.Get()); }
    Reply(const Reply &) = delete;
    Reply &operator=(const Reply &) = delete;
    cIGZMessage2Standard *Get() const { return mMessage.Get(); }

private:
    cRZAutoRefCount<cRZMessage2Standard> mMessage;
};

// Request flags: any, with each bit the steps look at set or cleared often on its own.
uint32_t DrawFlags(std::mt19937 &rng)
{
    uint32_t flags = rng() & rng();
    for (uint32_t bit : {0x1u, 0x2u, 0x100u, 0x200u, 0x400u, 0x800u, 0x1000u, 0x2000u, 0x4000u, 0x8000u, 0x20000u})
        if (rng() % 3 == 0) flags ^= bit;
    return flags;
}

// A bool argument: only its low byte counts.
uint32_t Junk(std::mt19937 &rng, bool value) { return (rng() & 0xffffff00) | uint32_t(value); }
uint32_t DrawBool(std::mt19937 &rng) { return Junk(rng, rng() % 2); }

void *DrawLot(std::mt19937 &rng) { return &F(kLot + rng() % 3); }

using A = cTSGameStateControllerAdapters;

} // namespace
} // namespace gsc_steps_test
