// cTSGameStateController, slice 3: more of the private steps that DoMessage runs
// (src/ts/cTSGameStateControllerHelpers2.cpp): the way to a lot, the lots a family owns and the import of a
// neighbourhood, with the small helpers DoMessage and the import have out of line. The three sides and what is compared
// are those of slice 2 (tests/ts_game_state_controller_fixture.h); the import context and the characters' new GUIDs
// (+0x84, +0x94) are compared too.
//
// Stood in on both sides besides slice 2's (they have tests of their own): DirectoryScan::SetPattern (0x1c63d4: it lists
// the case's files), GUIDTranslation::ReadFrom and WriteTo (0xc0b669, 0xc0b7e4) and BuildNeighborhoodLotsPath
// (0xc0b232).
//
// Narrowed:
// - 0xc3adc3: a family that comes along has a home the neighbourhood's lots know. For one without, the original calls
//   through the null neighbourhood GetByKey answers (0xc3b324, 0xc3b3b5); ours leaves the transition alone.
// - 0xc375ae: the source's package is always found (the original uses it unchecked at 0xc3766f, and so does ours).
// - 0xc375ae, families: the target's GetKind is logged the first time only. For a family left out the original asks
//   again and does not use the answer (0xc38f04).
// - 0xc375ae, characters: the source's neighbours are always there (without them the original always calls through null
//   at 0xc38bf4), each package has a definition (else the original passes a null key at 0xc3850c), and the source has a
//   neighbour for each character that is imported (else the original calls through null after 0xc3869b). Ours skips
//   each.
// - The gaps named above (a family without a home, and the three of the characters) are run with ours on every side
//   (GoToLotGap, ImportGaps): ours has to come through them, and there is nothing to compare it with.
// - 0xc375ae, characters: the source's second GetNeighbor for the same id, and the GetPersonDataId that follows it, are
//   left out of the log. The original asks for both at the end of its last loop and does not use them (0xc38bcd,
//   0xc38bd8).

#include "ts_game_state_controller_fixture.h"

#include "cas/cTSCASSystem.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cITSDataImporterExporter.h"
#include "ifaces/cITSGroupedPackage.h"
#include "rz/DirectoryScan.h"
#include "sg/cITSSGSystem.h"
#include "ts/ObjectSaveTypeTable.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSSaveGameInfo.h"
#include "ts/cTSStringSet.h"

#include <cstdio>
#include <vector>

namespace gsc_steps_test {
namespace {

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;

// ---- What the fakes of this slice answer ----

constexpr uint32_t kJunk = 0x7ab10000; // above an answer of 16 or 8 bits

// What a game can lack that the original calls through null for.
enum Gap { kNoGap, kNoHome, kNoPeople, kNoDefinition, kNoSourceNeighbor };

struct Draw {
    uint32_t salt;
    Gap gap;
    uint32_t modeWhileChoosing, modeWhilePosting; // what a call sets the controller's mode to; 0: nothing
    int32_t numbers[4]; // the lots', from kLot; the last is the apartment's
    uint32_t types[4];
    int32_t owners[4];
    bool hasFlag40, hasBase;
    uint16_t home;          // the lot of the neighbour's family, and of every family
    uint32_t vacationLot;
    uint32_t familyId;
    uint32_t kind;          // the target's
    int32_t sameNamed;
    uint32_t memberCount;
    bool allTownies;        // every member counts
    uint32_t keyCount;
    uint32_t fileCount;
    uint32_t loadedCount;
    uint32_t existingGroup;
    uint16_t people[4];     // the source's neighbours, until 0
    uint16_t liveId, sourceId;
    bool hasSaveInfo, hasUIService5;
    uint32_t textCount;
    int32_t nextNumber;
    bool hasDelegate, hasInventory;
    uint32_t parts;         // of a message
    bool kindAsked;
    uint32_t askedNeighbor; // the last id asked of the source after CopyAll
    bool afterCopy, repeated;
} gDraw;

cRZString gHouseName("Apartment House");

// Any answer that depends only on what is asked and on the case.
uint32_t Mix(uint32_t key)
{
    key = (key ^ gDraw.salt) * 0x9e3779b1u;
    return key >> 13;
}
bool Missing(uint32_t key) { return Mix(key) % 5 == 0; }
uint32_t TextKey(const char *text)
{
    uint32_t key = 7;
    for (; *text; ++text) key = key * 31 + uint8_t(*text);
    return key;
}

// Takes a call with `arguments` arguments that nothing else was logged for out of the log.
void UnlogCall(size_t arguments, size_t logged) { svcfx::gEv.resize(svcfx::gEv.size() - 4 - arguments - logged); }

void ChangeMode(uint32_t mode)
{
    if (mode) gWorld.controller->mModeId = mode;
}
uint32_t PostAndChangeMode(Obj *, uint32_t *) { return ChangeMode(gDraw.modeWhilePosting), 1; }

// ---- Lots ----

unsigned LotIndex(const Obj *lot) { return lot == &F(kApartment) ? 3 : IndexFrom(lot, kLot); }
uint32_t AnyLotNumber(Obj *self, uint32_t *) { return uint32_t(gDraw.numbers[LotIndex(self)]); }
uint32_t SetAnyLotNumber(Obj *self, uint32_t *a) { return uint32_t(gDraw.numbers[LotIndex(self)] = int32_t(a[0])); }
uint32_t AnyLotType(Obj *self, uint32_t *) { return gDraw.types[LotIndex(self)]; }
uint32_t AnyLotOwner(Obj *self, uint32_t *) { return uint32_t(gDraw.owners[LotIndex(self)]); }
uint32_t AnyLotBase(Obj *self, uint32_t *)
{
    F(kBaseLot).value[0] = LotIndex(self);
    return PointerIf(gDraw.hasBase, kBaseLot);
}
uint32_t BaseLotFlags(Obj *, uint32_t *) { return kJunk | uint32_t(gDraw.hasFlag40); }
uint32_t LogBase(Obj *self, uint32_t *) // which lot's it is
{
    Ev(self->value[0]);
    return 0;
}
uint32_t BaseLotName(Obj *self, uint32_t *) { return Ev(self->value[0]), P(&gHouseName); }
uint32_t NewLot(Obj *, uint32_t *a)
{
    Give(a[0], kApartment);
    return 1;
}
uint32_t LotByAnyName(Obj *, uint32_t *a)
{
    ChangeMode(gDraw.modeWhileChoosing);
    const uint32_t which = Mix(TextKey(Pointer<const cIGZString>(a[0])->ToChar())) % 5;
    return PointerIf(which < 3, kLot + which);
}
uint32_t LotByNumber(Obj *, uint32_t *a)
{
    const uint32_t which = Mix(a[0]) % 5;
    return PointerIf(which < 3, kLot + which);
}
uint32_t HoodOfLot(Obj *, uint32_t *) { return PointerIf(gDraw.gap != kNoHome, kNeighborhood); }
uint32_t FirstLot(Obj *, uint32_t *) { return gWorld.walked = 0, PointerIf(gWorld.walk != 0, kLot); }
uint32_t FollowingLot(Obj *, uint32_t *) { return PointerIf(++gWorld.walked < gWorld.walk, kLot + gWorld.walked % 3); }
uint32_t NewNumber(Obj *, uint32_t *) { return uint32_t(gDraw.nextNumber++); }
uint32_t FormatNumber(Obj *self, uint32_t *a)
{
    char text[64];
    const int32_t number = gDraw.numbers[LotIndex(Pointer<const Obj>(a[1]))];
    std::snprintf(text, sizeof(text), "N%03u_Lot%d", Pointer<const Obj>(a[2])->id, number);
    Pointer<cRZString>(a[0])->mString = text;
    return self->id;
}
uint32_t LotTexts(Obj *, uint32_t *a)
{
    if (Missing(a[0] + 5)) return 0;
    Give(a[3], kTexts);
    return 1;
}

// ---- Families and neighbours ----

uint32_t FamilyById(Obj *, uint32_t *a) { return PointerIf(!Missing(a[0]), kFamily); }
uint32_t NewFamily(Obj *, uint32_t *a) { return Give(a[0], kNewFamily), 1; }
uint32_t UniqueId(Obj *self, uint32_t *a)
{
    if (self == &F(kNewFamily)) return 0x9900 + a[0];
    return Mix(77) % 3 ? 0x7700 + a[0] : 0;
}
uint32_t InfoByName(Obj *, uint32_t *a)
{
    const uint32_t which = Mix(TextKey(Pointer<const char>(a[0]))) % 5;
    return PointerIf(which < 4, kNbh + which);
}
uint32_t TargetKind(Obj *, uint32_t *)
{
    if (gDraw.kindAsked) UnlogCall(0, 0);
    gDraw.kindAsked = true;
    return gDraw.kind;
}
uint32_t IsVacation(Obj *self, uint32_t *) { return kJunk | uint32_t(Missing(self->id) || Missing(self->id * 3)); }

uint32_t NeighborById(Obj *self, uint32_t *a)
{
    if (self == &F(kNeighbors)) {
        F(kLiveNeighbor).value[0] = a[0];
        return PointerIf(!Missing(a[0]), kLiveNeighbor);
    }
    if (gDraw.afterCopy) {
        gDraw.repeated = gDraw.askedNeighbor == a[0];
        gDraw.askedNeighbor = a[0];
        if (gDraw.repeated) UnlogCall(2, 2);
    }
    F(kSourceNeighbor).value[0] = a[0];
    return PointerIf(!Missing(a[0] + 1), kSourceNeighbor);
}
uint32_t NeighborByKey(Obj *self, uint32_t *a)
{
    const bool isSource = self == &F(kPeople);
    F(isSource ? kSourceNeighbor : kLiveNeighbor).value[0] = a[0];
    return isSource ? PointerIf(gDraw.gap != kNoSourceNeighbor, kSourceNeighbor)
                    : PointerIf(gDraw.allTownies || !Missing(a[0]), kLiveNeighbor);
}
uint32_t NextId(Obj *, uint32_t *a)
{
    const uint16_t after = uint16_t(a[0]);
    if (after == 0) return kJunk | gDraw.people[0];
    for (unsigned i = 0; i < 3; ++i)
        if (gDraw.people[i] == after) return kJunk | gDraw.people[i + 1];
    return kJunk;
}
uint32_t Attribute(Obj *self, uint32_t *a)
{
    constexpr uint16_t kFamilies3d[] = {0, 1, 5, 0x7ffe, 0xfff0};
    if (a[0] == 0x3d) return kJunk | kFamilies3d[Mix(self->value[0] + self->id) % 5];
    if (gDraw.allTownies) return kJunk | uint32_t(a[0] == 0xaf);
    return kJunk | (Mix(self->value[0] * 7 + a[0]) % 2 * 0x100);
}
uint32_t PersonDataId(Obj *self, uint32_t *)
{
    if (gDraw.repeated && self == &F(kSourceNeighbor)) UnlogCall(0, 0);
    return 0x6000 + self->id * 0x1000 + (self->value[0] & 0xff);
}
uint32_t NeighborId(Obj *self, uint32_t *) { return kJunk | (self == &F(kLiveNeighbor) ? gDraw.liveId : gDraw.sourceId); }
uint32_t HomeLotQuery(Obj *, uint32_t *) { return kJunk | gDraw.home; }
uint32_t MakeUserNeighbor(Obj *, uint32_t *a)
{
    if (Missing(a[1] + 9)) return 0;
    F(kLiveNeighbor).value[0] = a[1];
    Give(a[0], kLiveNeighbor);
    return 1;
}

// ---- The import context ----

uint32_t MappedFamily(Obj *, uint32_t *a)
{
    constexpr uint32_t kMapped[] = {0x7fff, 0x7ffe, 0x7ffc, 5, 0};
    if (Missing(a[0] + 13)) return 0;
    *Pointer<uint32_t>(a[1]) = kMapped[Mix(a[0] + 2) % 5];
    return 1;
}
uint32_t MapBForValue(Obj *, uint32_t *a) { return kJunk | uint32_t(a[1] != 0 || !Missing(a[0] + 21)); }
uint32_t MapA(Obj *, uint32_t *a) { return kJunk | (Mix(a[0] + 3) % 2); }
uint32_t CopyAllIds(Obj *, uint32_t *a)
{
    auto *const ids = Pointer<ServiceWordVector>(a[0]);
    for (const uint16_t id : gDraw.people)
        if (id) ids->push_back(uint32_t(int32_t(int16_t(id))));
    ids->push_back(0x123);
    gDraw.afterCopy = true;
    return 0;
}
uint32_t ContainerQuery(Obj *self, uint32_t *a)
{
    if (Missing(self->id * 5)) return kJunk;
    Give(a[1], self->id % 2 ? kContainer : kOtherContainer);
    return kJunk | 1;
}

// ---- Resources, packages and objects ----

uint32_t Guids(Obj *, uint32_t *a)
{
    for (uint32_t i = 0; i < a[1]; ++i) Pointer<uint32_t>(a[0])[i] = 0x5000 + i * 0x11 + (gDraw.salt & 0xf);
    return 1;
}
uint32_t ClassObject3(Obj *self, uint32_t *a)
{
    unsigned fake;
    switch (a[0]) {
    case 0x6e9c59cf: fake = kImportContext; break;
    case 0xdb4cb0f9: fake = kNewTexts; break;
    case 0xcdcbe0e3:
        if (!gDraw.hasSaveInfo) return 0;
        fake = kSaveInfo;
        break;
    case 0x0b54e37d: fake = kFileRef; break;
    case 0x4db5c310: fake = kImporter; break;
    default: return ClassObject(self, a);
    }
    Give(a[2], fake);
    return 1;
}
uint32_t SystemService3(Obj *self, uint32_t *a)
{
    if (a[1] != 0xcce5d62f) return SystemService(self, a);
    Give(a[2], kContainer);
    return 1;
}
uint32_t ListKeys(Obj *, uint32_t *a)
{
    constexpr uint32_t kFamilyIds[] = {0, 1, 5, 0x7cff, 0x7d00, 0x7ffc, 0x7ffe, 0x7ffe, 0x7fff, 0x8000};
    auto *const keys = Pointer<KeyList>(a[0]);
    const bool isDefinition = a[2] == 0x4f424a44;
    if (isDefinition && gDraw.gap == kNoDefinition) return 0;
    const uint32_t count = isDefinition ? 1 + gDraw.keyCount % 2 : gDraw.keyCount;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t instance = a[2] == 0x46414d49 ? kFamilyIds[Mix(i * 31) % std::size(kFamilyIds)] : i;
        keys->push_back(cGZPersistResourceKey{a[2], a[1], instance, i + 0x40});
    }
    return count;
}
uint32_t Resource(Obj *, uint32_t *a)
{
    const auto &key = *Pointer<const cGZPersistResourceKey>(a[0]);
    unsigned fake;
    switch (a[1]) {
    case 0x7ab5bcbb: fake = kOldFamily; break;
    case 0xcc2a6a30:
        if (gDraw.gap == kNoPeople) return 0;
        Give(a[2], kPeople);
        return 1;
    case 0x3b4b7a05: fake = kObjectDefinition; break;
    case 0xfb4cb0de: fake = kTexts; break;
    case 0x6bf97e03: fake = kLot + key.instance % 3; break;
    default: std::abort();
    }
    if (Missing(key.group + key.instance * 3 + a[1])) return 0;
    F(kObjectDefinition).value[0] = key.group;
    Give(a[2], fake);
    return 1;
}
uint32_t DefinitionField(Obj *self, uint32_t *a) { return 0xabcd0000 + self->value[0] * 0x10 + a[0]; }
uint32_t GroupForPath(Obj *, uint32_t *a) { return 0x900 + TextKey(Pointer<const cIGZString>(a[0])->ToChar()) % 3; }
uint32_t OpenPackage(Obj *, uint32_t *a)
{
    if (Missing(TextKey(Pointer<const cIGZString>(a[4])->ToChar()))) return 0;
    Give(a[1], kSegment3);
    return 1;
}
uint32_t SegmentQuery(Obj *, uint32_t *a)
{
    if (Mix(88) % 4 == 0) return kJunk;
    Give(a[1], kPackage);
    return kJunk | 1;
}
uint32_t RecordBytes(Obj *, uint32_t *a)
{
    for (uint32_t i = 0; i < a[1]; ++i) Ev(Pointer<const uint8_t>(a[0])[i]);
    return a[1];
}
uint32_t ObjectByGuid(Obj *, uint32_t *a)
{
    F(kExisting).value[0] = a[0];
    return PointerIf(!Missing(a[0] + 4), kExisting);
}
uint32_t ClosedPortal(Obj *self, uint32_t *) { return kJunk | uint32_t(Mix(self->value[0] + 6) % 3 == 0); }
uint32_t SourceFile(Obj *self, uint32_t *)
{
    return self == &F(kExisting) ? PointerIf(Mix(5) % 4 != 0, kExistingFile) : P(&F(kFileRef));
}
uint32_t LoadGroup(Obj *, uint32_t *a)
{
    auto *const loaded = Pointer<FolderObjectSet>(a[1]);
    Ev(loaded != nullptr);
    if (!loaded) return 1;
    Ev(uint32_t(loaded->size()));
    for (uint32_t i = 0; i < gDraw.loadedCount; ++i) loaded->insert(&F(kLoaded1 - i));
    return 1;
}
uint32_t DisplayName(Obj *, uint32_t *a) { return Pointer<cRZString>(a[0])->mString = "A Displayed Name", 0; }
uint32_t CatalogName(Obj *, uint32_t *a) { return Pointer<cRZString>(a[0])->mString = "their name in the catalog", 1; }
uint32_t TextInto(Obj *, uint32_t *a)
{
    char text[64];
    std::snprintf(text, sizeof(text), "text %u in language %d", a[1], int32_t(a[2]));
    Pointer<cRZString>(a[0])->mString = text;
    return 1;
}
uint32_t FaceInstance(Obj *self, uint32_t *) { return self->value[0] * 0x1111; }
uint32_t Delegate(Obj *, uint32_t *) { return PointerIf(gDraw.hasDelegate, kNeighborhood); }
uint32_t StateHelper(Obj *, uint32_t *) { return PointerIf(gDraw.hasInventory, kInventory); }
uint32_t UIService5(Obj *, uint32_t *) { return PointerIf(gDraw.hasUIService5, kUIService5); }
template <uint32_t Part> uint32_t HasPart(Obj *, uint32_t *) { return kJunk | uint32_t((gDraw.parts & Part) != 0); }

// ---- Setting them up ----

void DrawCase(std::mt19937 &rng)
{
    Draw &d = gDraw;
    d = Draw{};
    d.salt = rng();
    for (int32_t &number : d.numbers) number = int32_t(rng() % 3 ? rng() % 8 : rng());
    for (uint32_t &type : d.types) type = Pick(rng, {0, 0, 1, 1, 5, 5, 8, 8, 9});
    for (int32_t &owner : d.owners) owner = int32_t(Pick(rng, {0, 1, 3, 4, 5, 6, 0x12, 0xffffffff}));
    d.hasFlag40 = rng() % 2;
    d.hasBase = true;
    d.home = uint16_t(rng() % 3 ? rng() % 8 : 0xffff);
    d.vacationLot = rng() % 2 ? rng() : 0;
    d.familyId = Pick(rng, {0, 1, 5, 0x7ffe, 0xfffffff0});
    d.kind = rng() % 9;
    d.sameNamed = int32_t(rng() % 3);
    d.memberCount = Pick(rng, {0, 3, 49, 50, 51, 99, 100});
    d.allTownies = rng() % 2;
    d.keyCount = rng() % 5;
    d.fileCount = rng() % 5;
    d.loadedCount = rng() % 5 ? 1 + rng() % 2 : 0;
    d.existingGroup = rng() % 3 ? 0x444 : 0;
    constexpr uint16_t kIds[] = {3, 0xfffd, 0x7fff, 0x12};
    for (uint32_t i = 0, count = rng() % 4; i < count; ++i) d.people[i] = kIds[i];
    d.liveId = uint16_t(rng());
    d.sourceId = uint16_t(rng());
    d.hasSaveInfo = rng() % 4 != 0;
    d.hasUIService5 = rng() % 4 != 0;
    d.textCount = rng() % 3;
    d.nextNumber = int32_t(rng() % 100) + 20;
    d.hasDelegate = rng() % 4 != 0;
    d.hasInventory = rng() % 4 != 0;
}

void ConfigureMoreLots()
{
    for (unsigned lot : {kLot, kOtherLot, kDefaultLot, kApartment}) {
        On<&cITSLotInfo::GetBaseLotInfo>(lot, &AnyLotBase);
        On<&cITSLotInfo::GetLotNumber>(lot, &AnyLotNumber);
        On<&cITSLotInfo::SetLotNumber>(lot, &SetAnyLotNumber);
        On<&cITSLotInfo::GetLotType>(lot, &AnyLotType);
        On<&cITSLotInfo::GetUnidentified4C>(lot, &AnyLotOwner);
        On<&cITSLotInfo::SetUnidentified4C>(lot);
        On<&cITSLotInfo::CreateNewLotInfo>(lot, &NewLot);
        On<&cITSLotInfo::AddConnection>(lot, 1u);
        On<&cITSLotInfo::SetLotId>(lot);
        On<&cITSLotInfo::AsPersistResource>(lot, &PersistFace);
        On<&cITSLotInfo::LoadNamesFromResource>(lot, 1u);
        On<&cITSLotInfo::QueryLotResource>(lot, &LotTexts);
    }
    On<&cITSBaseLotInfo::GetName>(kBaseLot, &BaseLotName);
    On<&cITSBaseLotInfo::HasFlags>(kBaseLot, &BaseLotFlags);
    On<&cITSBaseLotInfo::SetLotType>(kBaseLot, &LogBase);
    On<&cITSBaseLotInfo::MarkChanged>(kBaseLot, &LogBase);
    On<&cITSBaseLotInfo::ClearFlags>(kBaseLot, &LogBase);

    On<&cITSNeighborhood::FindLotByName>(kNeighborhood, &LotByAnyName);
    On<&cITSNeighborhood::GetOwner>(kNeighborhood, &F(kSubNbh));
    On<&cITSNeighborhood::NextFreeLotNumber>(kNeighborhood, &NewNumber);
    On<&cITSNeighborhood::FormatNumberOf>(kNeighborhood, &FormatNumber);
    On<&cITSNeighborhood::LoadLots>(kNeighborhood, 1u);
    On<&cITSNeighborhood::GetDelegate>(kNeighborhood, &Delegate);
    On<&cITSNeighborhood::GetStateHelperOrDelegated>(kNeighborhood, &StateHelper);
    for (unsigned groupData : {kGroupData, kUnidentified34}) {
        On<&cITSNeighborhoodGroupData::Reset>(groupData);
        On<&cITSNeighborhoodGroupData::MarkDirtyByKey>(groupData);
        On<&cITSNeighborhoodGroupData::GetByKey>(groupData, &HoodOfLot);
        On<&cITSNeighborhoodGroupData::QueryByKey>(groupData, &LotByNumber);
        On<&cITSNeighborhoodGroupData::BeginIteration>(groupData, &FirstLot);
        On<&cITSNeighborhoodGroupData::Next>(groupData, &FollowingLot);
    }
}

void ConfigureMorePeople()
{
    On<&cITSFamilyManager::GetFamily>(kFamilies, &FamilyById);
    On<&cITSFamilyManager::FindFamilyByBusinessLot>(kFamilies, &FamilyByLot);
    On<&cITSFamilyManager::CreateFamily>(kFamilies, &NewFamily);
    On<&cITSFamilyManager::AddNeighborToFamily>(kFamilies, 1u);
    for (unsigned family : {kFamily, kNewFamily, kOldFamily}) {
        On<&cITSFamily::CountMembers>(family, gDraw.memberCount);
        On<&cITSFamily::GetFamilyId>(family, gDraw.familyId);
        On<&cITSFamily::GetHomeLot>(family, uint32_t(gDraw.home));
        On<&cITSFamily::GetVacationLot>(family, gDraw.vacationLot);
        On<&cITSFamily::LoadTexts>(family, 1u);
        On<&cITSFamily::GetUniqueId>(family, &UniqueId);
        On<&cITSFamily::SetUniqueId>(family);
    }
    for (unsigned manager : {kNeighbors, kPeople}) {
        On<&cITSNeighborManager::Reload>(manager, 1u);
        On<&cITSNeighborManager::Reset>(manager);
        On<&cITSNeighborManager::QueryNeighbor>(manager, &HomeLotQuery);
        On<&cITSNeighborManager::NextNeighborId>(manager, &NextId);
        On<&cITSNeighborManager::GetNeighbor>(manager, &NeighborById);
        On<&cITSNeighborManager::FindNeighborByKey>(manager, &NeighborByKey);
        On<&cITSNeighborManager::CreateUserNeighbor>(manager, &MakeUserNeighbor);
    }
    for (unsigned neighbor : {kLiveNeighbor, kSourceNeighbor}) {
        On<&cITSNeighbor::GetId>(neighbor, &NeighborId);
        On<&cITSNeighbor::GetPersonData>(neighbor, &F(kCharacter));
        On<&cITSNeighbor::GetPersonDataId>(neighbor, &PersonDataId);
        On<&cITSNeighbor::GetAttribute>(neighbor, &Attribute);
        On<&cITSNeighbor::SetAttribute>(neighbor);
    }
}

void ConfigureImport()
{
    using Context = cITSNeighborhoodDataImportExportContext;
    On<&Context::SetHeld>(kImportContext);
    On<&Context::SetContextGroup>(kImportContext);
    On<&Context::AddObject>(kImportContext);
    On<&Context::AsPersistResource>(kImportContext, &PersistFace);
    On<&Context::AddNeighborhoodId>(kImportContext);
    On<&Context::SetMappedNeighborhoodId>(kImportContext, 1u);
    On<&Context::SetPairKey>(kImportContext);
    On<&Context::AddAux>(kImportContext);
    On<&Context::AsFamilyContext>(kImportContext, &F(kFamilyContext));
    On<&Context::AsNeighborContext>(kImportContext, &F(kNeighborContext));
    On<&cITSFamilyDataImportExportContext::AddFamilyId>(kFamilyContext);
    On<&cITSFamilyDataImportExportContext::SetMappedFamilyId>(kFamilyContext, 1u);
    On<&cITSFamilyDataImportExportContext::GetMappedFamilyId>(kFamilyContext, &MappedFamily);
    On<&cITSNeighborDataImportExportContext::AddResolved>(kNeighborContext);
    On<&cITSNeighborDataImportExportContext::CopyAll>(kNeighborContext, &CopyAllIds, "x");
    On<&cITSNeighborDataImportExportContext::SetMapA>(kNeighborContext, 1u);
    On<&cITSNeighborDataImportExportContext::GetMapA>(kNeighborContext, &MapA);
    On<&cITSNeighborDataImportExportContext::AddMapC>(kNeighborContext, 1u);
    On<&cITSNeighborDataImportExportContext::SetMapBForValue>(kNeighborContext, &MapBForValue);
    On<&ifaces::cITSDataImporterExporter::Import>(kImporter, 1u);
    for (unsigned object :
         {kNeighborhood, kFamilies, kNeighbors, kRelations, kGenetics, kWants, kUIService5, kThumbnails})
        F(object).Set(0, "dx", 0, &ContainerQuery); // the out-parameter is only an address
    On<&cITSUIServiceManager::GetService5>(kUIServices, &UIService5);
    On<&nTSSG::cITSSGSystem::LoadEntry>(kScene, 1u);
    On<&nTSCASCore::cITSCASSystem::FillNames>(kCas, 1u);
    On<&cITSInventory::CreateToken>(kInventory, 1u);

    On<&cIGZFrameWork::GetSystemService>(kFramework, &SystemService3);
    On<static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)>(kFramework,
                                                                                                &ClassObject3);
    On<&cIGZCOM::CreateGuids>(kFramework, &Guids);
    On<&cITSNeighborhoodManager::GetByName>(kNbhManager, &InfoByName);
    On<&cITSNeighborhoodManager::CountNamed>(kNbhManager, uint32_t(gDraw.sameNamed));
    for (unsigned info : {kNbh, kOtherNbh, kSubNbh, kDefaultNbh}) On<&cITSNeighborhoodInfo::IsKind567>(info, &IsVacation);
    On<&cITSNeighborhoodInfo::GetKind>(kOtherNbh, &TargetKind);
}

void ConfigureMoreResources()
{
    On<&cITSPersistSystem::GetResource>(kPersist, &Resource, "k.x..");
    On<&cITSPersistSystem::GetGroupIdForPath>(kPersist, &GroupForPath, "s");
    On<&cITSPersistSystem::SaveResource>(kPersist, 1u);
    On<&cITSPersistSystem::DeleteResource>(kPersist, 1u);
    On<&cITSPersistSystem::OpenSegment>(kPersist, &OpenPackage, ".x.ss..");
    On<&cITSPersistSystem::ReopenSegment>(kPersist);
    On<&cITSPersistSystem::ListKeys>(kPersist, &ListKeys, "x..");
    On<&cIGZPersistResource::SetKey>(kFace, 1u);
    On<&cIGZPersistResource::GetInstance>(kFace, &FaceInstance);
    On<&cIGZPersistResource::SetInstance>(kFace, 1u);
    for (unsigned segment = kSegment0; segment <= kSegment3; ++segment)
        F(segment).Set(0, "dx", 0, &SegmentQuery); // the out-parameter is only an address
    On<&ifaces::cITSGroupedPackage::GetGroup>(kPackage, 0x321u);
    On<&cIGZPersistDBRecord::WriteBytes>(kRecord, &RecordBytes, "x.");
    On<&cIGZPersistDBRecord::Close>(kRecord, 1u);

    On<&cITSObjectFolder::FindObject>(kDefinitions, &ObjectByGuid);
    On<&cITSObjectFolder::LoadGroupObjects>(kDefinitions, &LoadGroup, ".x.");
    On<&cITSObjectFolder::RemoveObject>(kDefinitions, 1u);
    for (unsigned object : {kCharacter, kExisting, kLoaded0, kLoaded1}) {
        On<&cITSObjectSelector::Save>(object);
        On<&cITSObjectSelector::GetDefinition>(object, &F(kObjectDefinition));
        On<&cITSObjectSelector::SetNameText>(object);
        On<&cITSObjectSelector::GetDisplayName>(object, &DisplayName);
        On<&cITSObjectSelector::GetGUID>(object, 0x3300u + object);
        On<&cITSObjectSelector::IsClosedPortal>(object, &ClosedPortal);
        On<&cITSObjectSelector::CopyCatalogName>(object, &CatalogName);
        On<&cITSObjectSelector::SetCatalogResource>(object);
        On<&cITSObjectSelector::GetGroup>(object, 0x660u + object);
        On<&cITSObjectSelector::GetSourceFileRef>(object, &SourceFile);
    }
    On<&cITSObjectDefinition::GetField>(kObjectDefinition, &DefinitionField);
    On<&cITSObjectFileRef::Open>(kFileRef, 1u);
    On<&cITSObjectFileRef::GetGroup>(kFileRef, 0x555u);
    On<&cITSObjectFileRef::GetGroup>(kExistingFile, gDraw.existingGroup);
    On<&cITSSaveGameInfo::Fill>(kSaveInfo);
    On<&cITSSaveGameInfo::Save>(kSaveInfo, 1u);
    for (unsigned texts : {kTexts, kNewTexts}) {
        On<&cITSStringSet::GetPersistResource>(texts, &PersistFace);
        On<&cITSStringSet::GetStringCount>(texts, gDraw.textCount);
        On<&cITSStringSet::GetStringInto>(texts, &TextInto);
        On<&cITSStringSet::SetString>(texts);
        On<&cITSStringSet::Commit>(texts, 1u);
    }
}

// Every step of this slice in a world of its own on top of slice 2's.
void Prepare(const Case &t)
{
    DrawCase(t.rng);
    ConfigureMoreLots();
    ConfigureMorePeople();
    ConfigureImport();
    ConfigureMoreResources();
}

void __cdecl GameFree(void *block) { ::operator delete(block); }

void __fastcall StandPattern(DirectoryScan *self, void *, const cRZString *pattern, bool scanNow)
{
    Note(0x20);
    LogString(&self->mDirectory);
    LogString(pattern);
    for (const bool flag : {scanNow, self->mKeepDotDot, self->mKeepDot}) Ev(flag);
    for (uint32_t i = 0; i < gDraw.fileCount; ++i) {
        dscan::Entry &entry = self->mEntries.emplace_back(self);
        entry.mName.mString = i % 2 ? "a character's package.package" : "character";
        entry.mName.mString += char('0' + i);
        entry.mName.mString += ".package";
        entry.mKind = Missing(i * 77) ? dscan::kFolder : dscan::kFile;
        ++self->mCount;
    }
}
void __fastcall StandRead(GUIDTranslation *self, void *, cITSObjectFileRef *file)
{
    Note(0x21);
    Ev(Norm(P(file)));
    Ev(self->mRefCount);
    self->mPairs.push_back(GUIDPair{1, 2, 0});
}
void LogPairs(const GUIDTranslation &translation)
{
    Ev(uint32_t(translation.mPairs.size()));
    for (const GUIDPair &pair : translation.mPairs)
        for (const uint32_t word : {pair.from, pair.to, uint32_t(pair.visited)}) Ev(word);
}
void __fastcall StandWrite(GUIDTranslation *self, void *, cITSObjectFileRef *file)
{
    Note(0x22);
    Ev(Norm(P(file)));
    LogPairs(*self);
}
bool __cdecl StandLots(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Note(0x23);
    LogString(name);
    Ev(userData);
    Ev(uint32_t(mask));
    static_cast<cRZString *>(out)->mString = "C:/User/Neighborhoods/N001/Lots/";
    return true;
}

struct MoreStandIns {
    shape::CodePatch gameFree{0x82540f, reinterpret_cast<const void *>(&GameFree)};
    shape::StandIn pattern{0x1c63d4, &DirectoryScan::SetPattern, &StandPattern};
    shape::StandIn read{0xc0b669, &GUIDTranslation::ReadFrom, &StandRead};
    shape::StandIn write{0xc0b7e4, &GUIDTranslation::WriteTo, &StandWrite};
    shape::StandIn lots{0xc0b232, &BuildNeighborhoodLotsPath, &StandLots};
};

template <class Act> void RunMore(difftest::Context &ctx, const char *what, uint32_t cases, Act act)
{
    const MoreStandIns stands;
    RunPrepared(ctx, what, cases, &Prepare, act);
}

// The function on this side; ours on every side where the original does not come through.
template <class Fn, class Ours> Fn FunctionFor(const Case &t, Gap gap, uint32_t rva, Ours ours)
{
    return gap == kNoGap ? t.Function<Fn>(rva, ours) : reinterpret_cast<Fn>(ours);
}

// One step of an import of kNbh into kOtherNbh.
void RunImport(difftest::Context &ctx, const char *what, uint32_t cases, int32_t step, Gap gap = kNoGap)
{
    const MoreStandIns stands;
    const auto prepare = [step, gap](const Case &t) {
        Prepare(t);
        gDraw.gap = gap;
        gWorld.findsPackage = true;
        gWorld.globals[8] = &F(kNbhManager);
        if (step != Controller::kImportBegin) {
            gWorld.globals[6] = &F(kNeighborhood);
            gWorld.globals[9] = &F(kFamilies);
            gWorld.globals[10] = &F(kNeighbors);
            gWorld.globals[24] = &F(kDefinitions);
        }
        if (step != Controller::kImportBegin || t.rng() % 2) Hold(t.c.mImportContext, kImportContext);
        for (uint32_t i = 0, count = t.rng() % 3; i < count; ++i) t.c.mImportPackages.PushBack(&F(kSegment0 + i));
        for (uint32_t i = 0, count = t.rng() % 3; i < count; ++i) t.c.mNewCharacterGuids[int32_t(t.rng())] = t.rng();
        gPrefixes[1].mString = "a neighborhood's prefix";
    };
    RunPrepared(ctx, what, cases, prepare, [step, gap](const Case &t) {
        using Fn = bool(__thiscall *)(void *, void *, void *, uint32_t, int32_t);
        const uint32_t withLots = DrawBool(t.rng);
        Ev(FunctionFor<Fn>(t, gap, 0xc375ae, &A::ImportNeighborhoodStep)(&t.c, &F(kNbh), &F(kOtherNbh), withLots, step));
        Ev(Norm(P(t.c.mImportContext.Get())));
        Ev(uint32_t(t.c.mNewCharacterGuids.size()));
        for (const auto &[guid, newGuid] : t.c.mNewCharacterGuids) Ev(uint32_t(guid)), Ev(newGuid);
    });
}

void RunGoToLot(difftest::Context &ctx, const char *what, uint32_t cases, Gap gap)
{
    const MoreStandIns stands;
    const auto prepare = [gap](const Case &t) {
        Prepare(t);
        gDraw.gap = gap;
        for (const auto &[slot, fake] : {std::pair{6, kNeighborhood}, {7, kUnidentified34}, {8, kNbhManager},
                                         {9, kFamilies}, {10, kNeighbors}})
            gWorld.globals[slot] = t.rng() % 12 ? &F(fake) : nullptr;
    };
    RunPrepared(ctx, what, cases, prepare, [gap](const Case &t) {
        constexpr const char *kNames[] = {
            "CAS!", "N001;CAS!", "YACAS!", "yacas!", "a lot", "N001;a lot with a name longer than the small buffer", "*3",
            "N002;*5", "*x", "*", "N001;", ";a lot", "one;two;three", "N001;YACAS!;more", ""};
        constexpr uint32_t kFrom[] = {Controller::kModeStartup, Controller::kModeNeighborhoodChooser,
                                      Controller::kModeNeighborhood, Controller::kModeNeighborhoodInLotTransition,
                                      Controller::kModeLot, Controller::kModeLot, Controller::kModeShutDown};
        t.c.mModeId = kFrom[t.rng() % std::size(kFrom)];
        if (t.rng() % 6 == 0) gDraw.modeWhileChoosing = kFrom[t.rng() % std::size(kFrom)];
        if (t.rng() % 3 == 0) gDraw.modeWhilePosting = 0x11111111;
        On<&cIGZMessageServer2::MessagePost>(kServer, &PostAndChangeMode);
        const cRZString name(t.rng() % 6 ? kNames[t.rng() % std::size(kNames)] : gBaseNames[0].ToChar());
        const bool hasName = t.rng() % 20 != 0;
        const uint32_t flags = DrawFlags(t.rng);
        const int32_t apartment = int32_t(t.rng() % 5) - 1;
        const uint32_t which = t.rng() % 8;
        void *info = t.c.mNeighborhoodInfo.Get();
        if (which < 7) info = which < 3 ? nullptr : &F(kNbh + which - 3);
        using Fn = void(__thiscall *)(void *, uint32_t, const cIGZString *, int32_t, void *);
        FunctionFor<Fn>(t, gap, 0xc3adc3, &A::GoToLot)(&t.c, flags, hasName ? &name : nullptr, apartment, info);
    });
}

} // namespace
} // namespace gsc_steps_test

DIFF_TEST(GameStateController_HasMessageParts, 0xc3c627)
{
    using namespace gsc_steps_test;
    using M = cIGZMessage2Standard;
    RunMore(ctx, "GameStateController_HasMessageParts", 600, [](const Case &t) {
        On<&M::HasData1>(kMessage, &HasPart<0x1>);
        On<&M::HasData2>(kMessage, &HasPart<0x2>);
        On<&M::HasData3>(kMessage, &HasPart<0x4>);
        On<&M::HasData4>(kMessage, &HasPart<0x8>);
        On<&M::HasString>(kMessage, &HasPart<0x10>);
        On<&M::HasIGZUnknown>(kMessage, &HasPart<0x20>);
        On<&M::HasExtra>(kMessage, &HasPart<0x40>);
        gDraw.parts = t.rng() | t.rng();
        if (t.rng() % 3 == 0) gDraw.parts = 0xffffffff;
        const uint32_t asked = t.rng() % 8 ? t.rng() : 0;
        Ev(t.Function<bool(__cdecl *)(void *, uint32_t)>(0xc3c627, &Controller::HasMessageParts)(&F(kMessage), asked));
    });
}

DIFF_TEST(GameStateController_EnterNeighborhoodChooser, 0xc369b7)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_EnterNeighborhoodChooser", 20, [](const Case &t) {
        t.Function<void(__thiscall *)(void *, uint32_t)>(0xc369b7, &A::EnterNeighborhoodChooser)(&t.c, DrawBool(t.rng));
    });
}

DIFF_TEST(GameStateController_GoToLot, 0xc3adc3)
{
    gsc_steps_test::RunGoToLot(ctx, "GameStateController_GoToLot", 6000, gsc_steps_test::kNoGap);
}

DIFF_TEST(GameStateController_GoToLotGap, 0xc3adc3)
{
    gsc_steps_test::RunGoToLot(ctx, "GameStateController_GoToLotGap", 1000, gsc_steps_test::kNoHome);
}

DIFF_TEST(GameStateController_RefundLotOwner, 0xc398e4)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_RefundLotOwner", 600, [](const Case &t) {
        void *arguments[] = {&F(kFamilies), &F(kNeighbors), &F(kNeighborhood), DrawLot(t.rng)};
        const uint32_t missing = t.rng() % 16;
        if (missing < 4) arguments[missing] = nullptr;
        Ev(t.Function<bool(__thiscall *)(void *, void *, void *, void *, void *)>(0xc398e4, &A::RefundLotOwner)(
            &t.c, arguments[0], arguments[1], arguments[2], arguments[3]));
    });
}

DIFF_TEST(GameStateController_TakeLotFromFamily, 0xc399fb)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_TakeLotFromFamily", 600, [](const Case &t) {
        gDraw.hasBase = t.rng() % 4 != 0;
        void *const lot = DrawLot(t.rng);
        t.Function<void(__cdecl *)(void *, void *, void *, void *, uint32_t)>(0xc399fb, &Controller::TakeLotFromFamily)(
            &F(kFamily), lot, &F(kNeighbors), &F(kGroupData), DrawBool(t.rng));
    });
}

DIFF_TEST(GameStateController_TakeLotsFromFamily, 0xc39ae9)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_TakeLotsFromFamily", 200, [](const Case &t) {
        t.Function<void(__cdecl *)(void *, void *, void *, uint32_t)>(0xc39ae9, &Controller::TakeLotsFromFamily)(
            &F(kFamily), &F(kNeighbors), &F(kGroupData), DrawBool(t.rng));
    });
}

DIFF_TEST(GameStateController_ImportBegin, 0xc375ae)
{
    gsc_steps_test::RunImport(ctx, "GameStateController_ImportBegin", 300, cTSGameStateController::kImportBegin);
}

DIFF_TEST(GameStateController_ImportFamilies, 0xc375ae)
{
    gsc_steps_test::RunImport(ctx, "GameStateController_ImportFamilies", 2500, cTSGameStateController::kImportFamilies);
}

DIFF_TEST(GameStateController_ImportCharacters, 0xc375ae)
{
    gsc_steps_test::RunImport(ctx, "GameStateController_ImportCharacters", 2500,
                              cTSGameStateController::kImportCharacters);
}

DIFF_TEST(GameStateController_ImportGaps, 0xc375ae)
{
    using namespace gsc_steps_test;
    for (const Gap gap : {kNoPeople, kNoDefinition, kNoSourceNeighbor})
        RunImport(ctx, "GameStateController_ImportGaps", 200, Controller::kImportCharacters, gap);
}

DIFF_TEST(GameStateController_ImportLots, 0xc375ae)
{
    gsc_steps_test::RunImport(ctx, "GameStateController_ImportLots", 400, cTSGameStateController::kImportLots);
}

DIFF_TEST(GameStateController_ImportFinish, 0xc375ae)
{
    gsc_steps_test::RunImport(ctx, "GameStateController_ImportFinish", 300, cTSGameStateController::kImportFinish);
}

DIFF_TEST(GameStateController_ImportOther, 0xc375ae)
{
    using namespace gsc_steps_test;
    RunImport(ctx, "GameStateController_ImportOther", 10, 5);
    RunImport(ctx, "GameStateController_ImportOther", 10, -1);
    RunMore(ctx, "GameStateController_ImportOther", 40, [](const Case &t) { // nothing to import from or to
        const uint32_t which = t.rng() % 3;
        using Fn = bool(__thiscall *)(void *, void *, void *, uint32_t, int32_t);
        Ev(t.Function<Fn>(0xc375ae, &A::ImportNeighborhoodStep)(&t.c, which == 1 ? &F(kNbh) : nullptr,
                                                                which == 2 ? &F(kOtherNbh) : nullptr, 1,
                                                                int32_t(t.rng() % 5)));
    });
}

DIFF_TEST(GameStateController_AddGuidPair, 0xc2ee3f)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_AddGuidPair", 40, [](const Case &t) {
        GUIDTranslation translation;
        if (t.rng() % 2) translation.mPairs.reserve(t.rng() % 6);
        for (uint32_t i = 0, count = t.rng() % 6; i < count; ++i) {
            const uint32_t from = t.rng();
            const uint32_t to = t.rng();
            t.Function<void(__thiscall *)(void *, uint32_t, uint32_t)>(0xc2ee3f, &A::AddGuidPair)(&translation, from, to);
        }
        LogPairs(translation);
    });
}

DIFF_TEST(GameStateController_ConstructRef, 0x1d8960)
{
    using namespace gsc_steps_test;
    RunMore(ctx, "GameStateController_ConstructRef", 20, [](const Case &t) {
        void *memory = &F(kThumbnail); // what the storage held is not released
        void *const object = t.rng() % 3 ? &F(kFamily) : nullptr;
        Ev(t.Function<void *(__thiscall *)(void *, void *)>(0x1d8960, &A::ConstructRef)(&memory, object) == &memory);
        Ev(Norm(P(memory)));
    });
}

namespace gsc_steps_test {
namespace {

void RunRefAsPPVoid(difftest::Context &ctx, const char *what, uint32_t rva)
{
    RunMore(ctx, what, 20, [rva](const Case &t) {
        cRZAutoRefCount<cIGZUnknown> ref;
        if (t.rng() % 3) ref = FakeAs<cIGZUnknown>(kFamily);
        Ev(t.Function<void *(__thiscall *)(void *)>(rva, &A::RefAsPPVoid)(&ref) == &ref);
        Ev(Norm(P(ref.Get())));
    });
}

} // namespace
} // namespace gsc_steps_test

DIFF_TEST(GameStateController_RefAsPPVoid, 0x57cf70)
{
    gsc_steps_test::RunRefAsPPVoid(ctx, "GameStateController_RefAsPPVoid", 0x57cf70);
}

DIFF_TEST(GameStateController_RefAsPPVoid2, 0xc2ee65)
{
    gsc_steps_test::RunRefAsPPVoid(ctx, "GameStateController_RefAsPPVoid2", 0xc2ee65);
}
