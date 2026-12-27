// cTSGameStateController, slice 5: neighbourhoods as files (src/ts/cTSGameStateControllerNeighborhoods.cpp): the making of
// one, the people every main neighbourhood starts with, the tutorial's, and the lot that is dropped. The three sides and
// what is compared are those of slice 2 (tests/ts_game_state_controller_fixture.h).
//
// Stood in on both sides (they have tests of their own): the leaving and unloading of the neighbourhood (0xc37230,
// 0xc3c26c), whatever goes to the disk (DirectoryScan::SetPattern 0x1c63d4, which lists the case's files; PathExists
// 0x1c1242, MovePath 0x1c2f48, cRZFile::Open 0x1c285d, CopyDirectoryTree 0x1c4a73, PrepareTreeForDelete 0x1c628f,
// RemoveDirectoryPath 0x1c5fa0, EnsureDirectory 0x1c5031, CreateDirectories 0x1c4caf), the neighbourhoods' folders
// (0xc0b314, 0xc0b362, 0xc0b232, 0xc0b150, 0xc0b1b9) and RunningProduct (0xb39350).
//
// Narrowed:
// - AddRef and Release are in the call log for the framework, the message server and the constants only; for the others
//   the counts at the end are compared. The original's references live until the end of the function (0xc30321 takes one of
//   the template first of all), ours as long as the part of the neighbourhood that is being made.
// - The infos' getters of kind, category, vacation and file prefix are not in the call log: the search for the contents
//   asks for the kind before each comparison (0xc3159e, 0xc315de, 0xc31640) and for the vacation, the category and the
//   prefix once for each candidate (0xc3165f, 0xc3167e, 0xc31589); ours asks once before the search.
// - A neighbour's family attribute is not in the call log: the original asks before each comparison (0xc300d9, 0xc300ec,
//   0xc300ff), ours once.
// - 0xc2f601: the call that builds the shared neighbourhood's user folder (0xc2f6d8) is not in the call log. Nothing uses
//   the path; ours does not make the call.
// - 0xc2f601: the members of a player's family are found at the third asking at the latest; the original asks for the
//   same one for ever otherwise (0xc2fff9 back from 0xc3001a: ORIGINAL-BUG in RemovePlayersPeople).
// - 0xc2f601: what it leaves in al (0xc30220) is not compared: its only caller drops it (0xc35dc1, eax written again by
//   the call at 0xc35dc6) and ours returns nothing.
// - The members of the globals that the originals call through unchecked are there: the neighbourhood manager (0xc39ea0),
//   the family manager (0xc2ff26), the neighbour manager (0xc2ffeb) and the object definitions (0xc30efc).

#include "ts_game_state_controller_fixture.h"

#include "app/ReportBlockers.h"
#include "app/SpecialFolders.h"
#include "gz/cGZGimexFactory.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "sg/cITSSGSystem.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSObjectFolderParts.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "ts/cTSProductInfo.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSSimSystem.h"

#include <vector>

namespace gsc_steps_test {
namespace {

constexpr uint32_t kJunk = 0x7ab10000; // above an answer of 16 or 8 bits

struct Draw {
    uint32_t salt;
    uint32_t kind;
    int32_t category;
    bool hasTemplate, hasThumbnail;
    uint32_t takenNames; // how many of the numbered names are taken
    bool hasImages, opensFile;
    bool loadsGenetics, loadsTies;
    bool constantsLoaded;
    bool finds;
    uint32_t candidates;      // the neighbourhoods of the game of that kind
    uint32_t candidateNames;  // two bits for each
    int32_t sameNamed;
    bool isVacation;
    bool hasTarget, hasSource, sourceOpens, hasSharedPackage;
    uint32_t fileCount;
    bool hasCharacters;
    uint32_t familyCount;
    int32_t members;          // of the family asked for last
    bool isPlayers;           // ... that is a player's
    uint32_t misses;          // how often its first member is not found yet
    uint16_t strays[5];       // the neighbours, until 0
    bool hidesUserFolder;
} gDraw;

cRZString gTexts[5]; // the specification's
cRZString gCandidatePrefixes[3];
uint32_t gMember;

uint32_t Mix(uint32_t key)
{
    key = (key ^ gDraw.salt) * 0x9e3779b1u;
    return key >> 13;
}
bool Missing(uint32_t key) { return Mix(key) % 5 == 0; }

// A getter without arguments that nothing was logged for: takes it out of the log.
template <uint32_t (*Handler)(Obj *, uint32_t *)> uint32_t Quietly(Obj *self, uint32_t *a) { return Unlog(), Handler(self, a); }
uint32_t QuietAddRef(Obj *self, uint32_t *) { return Unlog(), uint32_t(++self->refs); }
uint32_t QuietRelease(Obj *self, uint32_t *) { return Unlog(), uint32_t(--self->refs); }

// ---- Making a neighbourhood ----

uint32_t FreeName(Obj *, uint32_t *a)
{
    Pointer<cRZString>(a[0])->mString = "N017";
    return 0;
}
uint32_t InfoKind(Obj *, uint32_t *) { return gDraw.kind; }
uint32_t InfoCategory(Obj *self, uint32_t *)
{
    return self == &F(kDefaultNbh) ? uint32_t(gDraw.category) : 0x10 + Mix(self->id) % 3;
}
uint32_t InfoIsVacation(Obj *, uint32_t *) { return kJunk | uint32_t(gDraw.isVacation); }
uint32_t CandidatePrefix(Obj *self, uint32_t *)
{
    const unsigned index = IndexFrom(self, kNbh);
    return P(index < 3 ? &gCandidatePrefixes[index] : &gPrefixes[3]);
}
uint32_t Candidates(Obj *, uint32_t *a)
{
    for (uint32_t i = 0; i < gDraw.candidates; ++i) Pointer<ServiceRefVector>(a[0])->PushBack(&F(kNbh + (i + gDraw.salt) % 3));
    return kJunk | uint32_t(gDraw.finds);
}
uint32_t GroupForPath(Obj *, uint32_t *a)
{
    uint32_t group = 0;
    for (const char *c = Pointer<const cIGZString>(a[0])->ToChar(); *c; ++c) group = group * 31 + uint8_t(*c);
    return group;
}
uint32_t OpenPackage(Obj *, uint32_t *a) { return Give(a[1], kSegment3), 1; }
uint32_t CopyResources(Obj *, uint32_t *a)
{
    const auto *const filter = Pointer<const objectfolder::PackageKeyFilter>(a[3]);
    Ev(filter != nullptr);
    if (filter)
        for (const uint32_t type : filter->mTypes) Ev(type);
    return 1;
}
uint32_t LogFace(Obj *self, uint32_t *) { return Ev(self->value[0]), 1; }

uint32_t NewObject(Obj *self, uint32_t *a)
{
    unsigned fake;
    switch (a[0]) {
    case 0xedbf32a7: fake = kTranslation; break;
    case 0xa2ffb5d3:
        if (!gDraw.hasImages) return 0;
        fake = kImages;
        break;
    case 0x4e474248: fake = kHood; break;
    case 0xf05f6b60: fake = kGroupData; break;
    case 0xabcb5da4: fake = kNewTerrain; break;
    case 0xabd0dc63: fake = kNewOccupants; break;
    case 0x54415454: fake = kNewAttributes; break;
    case 0xcc2a6a34: fake = kOtherNeighbors; break;
    case 0x2c310f46: fake = kNewGenetics; break;
    case 0x2c1e46ae: fake = kOtherFamilies; break;
    case 0x8c870743: fake = kNewTies; break;
    case 0x086d4a89:
        if (!gDraw.hasSource) return 0;
        fake = kNewPackage;
        break;
    default: return ClassObject(self, a);
    }
    Give(a[2], fake);
    return 1;
}
uint32_t LoadedResource(Obj *, uint32_t *a)
{
    unsigned fake;
    switch (a[1]) {
    case 0xac8a7a29: fake = kDefaultNbh; break;
    case 0x7aa51c46: fake = kMainHood; break;
    case 0xabcb5d7a: fake = kTerrain; break;
    case 0x6bd0dc57: fake = kOccupants; break;
    case 0x2c97cc10: fake = kAttributes; break;
    case 0xcc2a6a30: fake = kNeighbors; break;
    case 0xec2391bf:
        if (!gDraw.loadsGenetics) return 0;
        fake = kGenetics;
        break;
    case 0x8c87073f:
        if (!gDraw.loadsTies) return 0;
        fake = kRelations;
        break;
    default: std::abort();
    }
    Give(a[2], fake);
    return 1;
}

void ConfigureSpecification()
{
    Obj &specification = F(kSpecification);
    for (unsigned i = 0; i < 3; ++i) specification.Set(12 + i, "", &gTexts[i]);
    specification.Set(15, "", PointerIf(gDraw.hasThumbnail, kThumbnail));
    specification.Set(16, "", &gTexts[3]);
    specification.Set(17, "", gDraw.kind);
    specification.Set(18, "", uint32_t(gDraw.category));
    specification.Set(19, "", PointerIf(gDraw.hasTemplate, kOtherNbh));
}

void ConfigureInfos()
{
    using Info = cITSNeighborhoodInfo;
    for (unsigned info : {kNbh, kOtherNbh, kSubNbh, kDefaultNbh}) {
        On<&Info::GetKind>(info, &Quietly<&InfoKind>);
        On<&Info::GetCategory>(info, &Quietly<&InfoCategory>);
        On<&Info::IsKind567>(info, &Quietly<&InfoIsVacation>);
        On<&Info::GetFilePrefix>(info, &Quietly<&CandidatePrefix>);
        On<&Info::SetFilePrefix>(info);
        On<&Info::SetName>(info);
        On<&Info::SetDescription>(info);
        On<&Info::SetTextD>(info);
        On<&Info::SetNumber>(info);
        On<&Info::SetKind>(info);
        On<&Info::SetCategory>(info);
        On<&Info::SetFieldAC>(info);
        On<&Info::SetSlotValue>(info);
    }
    using Manager = cITSNeighborhoodManager;
    On<&Manager::NextFreeName>(kNbhManager, &FreeName, "x");
    On<&Manager::Add>(kNbhManager, 1u);
    On<&Manager::Remove>(kNbhManager, 1u);
    On<&Manager::Filter>(kNbhManager, &Candidates, "x..");
    On<&Manager::CountNamed>(kNbhManager, uint32_t(gDraw.sameNamed));
    for (unsigned hood : {kHood, kMainHood}) {
        On<&cITSNeighborhood::GetPersistResource>(hood, &PersistFace);
        On<&cITSNeighborhood::SetNameText>(hood);
        On<&cITSNeighborhood::ClearMemberMap1>(hood);
        On<&cITSNeighborhood::ClearMemberMap2>(hood);
        On<&cITSNeighborhood::ClearMemberMap3>(hood);
    }
    On<&cITSNeighborhoodGroupData::Add>(kGroupData, 1u);
}

void ConfigureMoreResources()
{
    using Persist = cITSPersistSystem;
    On<&Persist::GetGroupIdForPath>(kPersist, &GroupForPath, "s");
    On<&Persist::GetResource>(kPersist, &LoadedResource, "k.x..");
    On<&Persist::FindSegment>(kPersist, &FindSegment, "k.x");
    On<&Persist::OpenSegment>(kPersist, &OpenPackage, ".x.ss..");
    F(kPersist).Set(21, "dxdxxdd", 0, [](Obj *, uint32_t *a) -> uint32_t { // two texts, declared as words
        LogChars(Pointer<const char>(a[3]));
        LogChars(Pointer<const char>(a[4]));
        return Give(a[1], kSegment3), 1;
    });
    On<&Persist::ReopenSegment>(kPersist);
    On<&Persist::RegisterSegment>(kPersist, 1u);
    On<&Persist::CopySegmentResources>(kPersist, &CopyResources, "...x");
    On<&Persist::LockSystem>(kPersist, 1u);
    On<&Persist::UnlockSystem>(kPersist, 1u);
    On<&cITSPersistGroupIDTranslation::GetKeyTranslation>(kTranslation, &F(kFileRef));
    On<&cITSPersistGroupIDTranslation::SetGroupTranslation>(kTranslation);
    On<&cIGZPersistResource::SetKey>(kFace, &LogFace);
    On<&cIGZPersistResource::SetGroup>(kFace, &LogFace);
    On<&cIGZPersistDBSegment::SetPath>(kNewPackage, 1u);
    On<&cIGZPersistDBSegment::Init>(kNewPackage, 1u);
    On<&cIGZPersistDBSegment::Open>(kNewPackage, kJunk | uint32_t(gDraw.sourceOpens));
    On<&cIGZPersistDBSegment::Close>(kNewPackage, 1u);
    F(kImages).Set(6, "xdpd", 1u); // the file is a new object
    On<static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)>(kFramework, &NewObject);
}

// ---- The people ----

constexpr uint16_t kFamilyIds[] = {0, 1, 5, 0x7ffc, 0x7ffd, 0x7ffe, 0x7fff, 0x8000};

uint32_t FamilyIdList(Obj *, uint32_t *a)
{
    auto *const ids = Pointer<std::vector<int16_t, GZServiceAllocator<int16_t>>>(a[0]);
    for (uint32_t i = 0; i < gDraw.familyCount; ++i) ids->push_back(int16_t(kFamilyIds[(gDraw.salt + i * 3) % 8]));
    return 0;
}
uint32_t FamilyById(Obj *, uint32_t *a)
{
    gDraw.members = int32_t(Mix(a[0] + 2) % 4);
    const uint16_t id = uint16_t(a[0]);
    gDraw.isPlayers = id != 0x7ffc && id != 0x7ffe && id != 0x7fff;
    gDraw.misses = Mix(a[0] + 3) % 3;
    return PointerIf(!Missing(a[0]), kFamily);
}
uint32_t MemberCount(Obj *, uint32_t *) { return uint32_t(gDraw.members); }
uint32_t MemberSlot(Obj *, uint32_t *a)
{
    gMember = 0x700 + a[0] * 3 + uint32_t(gDraw.members) * 16;
    return P(&gMember);
}
uint32_t RemoveMember(Obj *, uint32_t *) { return --gDraw.members, 1; }
// Those of a player's family are there at the third asking at the latest: see the header.
uint32_t AnyNeighborByKey(Obj *, uint32_t *a)
{
    if (gDraw.isPlayers) {
        if (gDraw.misses > 0) return --gDraw.misses, 0;
    } else if (Missing(a[0] + 70)) {
        return 0;
    }
    F(kLiveNeighbor).value[0] = a[0];
    return P(&F(kLiveNeighbor));
}
uint32_t Relationships(Obj *self, uint32_t *) { return PointerIf(!Missing(self->value[0] + 8), kRelatives); }
uint32_t NextId(Obj *, uint32_t *a)
{
    const uint16_t after = uint16_t(a[0]);
    if (after == 0) return kJunk | gDraw.strays[0];
    for (unsigned i = 0; i < 4; ++i)
        if (gDraw.strays[i] == after) return kJunk | gDraw.strays[i + 1];
    return kJunk;
}
uint32_t NeighborById(Obj *, uint32_t *a)
{
    const unsigned fake = kStray0 + a[0] % 3;
    return PointerIf(!Missing(a[0] + 40), fake);
}
uint32_t IsPerson(Obj *self, uint32_t *) { return kJunk | uint32_t(!Missing(self->id + 50)); }
uint32_t FamilyAttribute(Obj *self, uint32_t *a)
{
    Unlog();
    svcfx::gEv.resize(svcfx::gEv.size() - 2); // the index, logged twice
    if (a[0] != 0x3d) std::abort();
    return kJunk | kFamilyIds[Mix(self->id + 60) % 8];
}

uint32_t LoadCharacters(Obj *, uint32_t *a)
{
    auto *const loaded = Pointer<FolderObjectSet>(a[1]);
    Ev(uint32_t(loaded->size()));
    if (!Missing(a[0])) loaded->insert(&F(kCharacter));
    if (Mix(a[0] + 1) % 3 == 0) loaded->insert(&F(kExisting));
    if (Mix(a[0] + 2) % 4 == 0) loaded->insert(nullptr);
    return 1;
}
uint32_t DisplayName(Obj *, uint32_t *a) { return Pointer<cRZString>(a[0])->mString = "A Displayed Name", 0; }
uint32_t CatalogName(Obj *, uint32_t *a) { return Pointer<cRZString>(a[0])->mString = "their name in the catalog", 1; }

void ConfigurePeople()
{
    for (unsigned families : {kFamilies, kOtherFamilies}) {
        On<&cITSFamilyManager::RegisterMessages>(families, 1u);
        On<&cITSFamilyManager::Load>(families, 1u);
    }
    using Families = cITSFamilyManager;
    On<&Families::GetFamilyIds>(kFamilies, &FamilyIdList, "x");
    On<&Families::GetFamily>(kFamilies, &FamilyById);
    On<&Families::RemoveNeighborFromFamily>(kFamilies, &RemoveMember);
    On<&Families::RemoveFamily>(kFamilies, 1u);
    On<&Families::RemoveEmptyFamilies>(kFamilies);
    On<&cITSFamily::CountMembers>(kFamily, &MemberCount);
    On<&cITSFamily::GetMemberIdSlot>(kFamily, &MemberSlot);
    On<&cITSFamily::SetHomeLot>(kFamily);
    using Neighbors = cITSNeighborManager;
    for (unsigned neighbors : {kNeighbors, kOtherNeighbors}) {
        On<&Neighbors::RegisterMessages>(neighbors, 1u);
        On<&Neighbors::Reload>(neighbors, 1u);
        On<&Neighbors::GetPersistFace>(neighbors, &PersistFace);
    }
    On<&Neighbors::FindNeighborByKey>(kNeighbors, &AnyNeighborByKey);
    On<&Neighbors::RemoveNeighbor>(kNeighbors, 1u);
    On<&Neighbors::NextNeighborId>(kNeighbors, &NextId);
    On<&Neighbors::GetNeighbor>(kNeighbors, &NeighborById);
    On<&cITSNeighbor::GetRelationshipTable>(kLiveNeighbor, &Relationships);
    On<&cITSRelationshipTable::Clear>(kRelatives);
    for (unsigned stray : {kStray0, kStray1, kStray2}) {
        On<&cITSNeighbor::IsPersonDataFlagged>(stray, &IsPerson);
        On<&cITSNeighbor::GetAttribute>(stray, &FamilyAttribute);
    }
    for (unsigned genetics : {kGenetics, kNewGenetics})
        On<&cITSNeighborGeneticDataTable::GetPersistResource>(genetics, &PersistFace);
    for (unsigned ties : {kRelations, kNewTies}) On<&cITSFamilyRelationshipArray::GetPersistResource>(ties, &PersistFace);

    On<&cITSObjectFolder::LoadGroupObjects>(kDefinitions, &LoadCharacters, ".x.");
    for (unsigned character : {kCharacter, kExisting}) {
        On<&cITSObjectSelector::GetDisplayName>(character, &DisplayName, "x");
        On<&cITSObjectSelector::CopyCatalogName>(character, &CatalogName, "x");
        On<&cITSObjectSelector::SetNameText>(character);
    }
}

void ConfigureWorld()
{
    for (unsigned terrain : {kTerrain, kNewTerrain}) {
        On<&cITSNHoodTerrain::AsPersistResource>(terrain, &PersistFace);
        On<&cITSNHoodTerrain::SetTerrainType>(terrain, 1u);
    }
    for (unsigned occupants : {kOccupants, kNewOccupants})
        On<&cITSNHoodOccupantManager::AsPersistResource>(occupants, &PersistFace);
    for (unsigned attributes : {kAttributes, kNewAttributes})
        On<&cITSObjectTypeAttributeManager::GetPersistFace>(attributes, &PersistFace);
    On<&nTSSG::cITSSGSystem::LoadDataFile>(kScene);
    On<&cITSSimSystem::GetNeighborhoodConstants>(kSimSystem, &F(kConstants));
    F(kConstants).Set(2, "", kJunk | uint32_t(gDraw.constantsLoaded)); // GetFlag
    F(kConstants).Set(3, "");                                          // Load
}

void DrawCase(std::mt19937 &rng)
{
    Draw &d = gDraw;
    d = Draw{};
    d.salt = rng();
    d.kind = rng() % 9;
    d.category = int32_t(0x10 + rng() % 3);
    d.hasTemplate = rng() % 2;
    d.hasThumbnail = rng() % 2;
    d.takenNames = rng() % 3;
    d.hasImages = rng() % 4 != 0;
    d.opensFile = rng() % 4 != 0;
    d.loadsGenetics = rng() % 2;
    d.loadsTies = rng() % 2;
    d.constantsLoaded = rng() % 2;
    d.finds = rng() % 5 != 0;
    d.candidates = rng() % 5;
    d.sameNamed = int32_t(rng() % 3);
    d.isVacation = d.kind >= 5 && d.kind <= 7;
    d.hasSource = rng() % 12 != 0;
    d.sourceOpens = rng() % 12 != 0;
    d.hasSharedPackage = rng() % 12 != 0;
    d.fileCount = rng() % 4;
    d.familyCount = rng() % 5;
    constexpr uint16_t kIds[] = {3, 0xfffd, 0x7fff, 0x12};
    for (uint32_t i = 0, count = rng() % 5; i < count; ++i) d.strays[i] = kIds[i];
    constexpr const char *kNames[] = {"", "a text", "a text that is longer than the small buffer"};
    for (cRZString &text : gTexts) text.mString = kNames[rng() % std::size(kNames)];
    constexpr const char *kPrefixes[] = {"U001", "U002", "D001", "d001", "D002", "G001"};
    for (cRZString &prefix : gCandidatePrefixes) prefix.mString = kPrefixes[rng() % std::size(kPrefixes)];
    gPrefixes[3].mString = "N001";
}

void Prepare(const Case &t)
{
    DrawCase(t.rng);
    ConfigureSpecification();
    ConfigureInfos();
    ConfigureMoreResources();
    ConfigurePeople();
    ConfigureWorld();
    for (unsigned object = 0; object < kCount; ++object) {
        if (object == kFramework || object == kServer || object == kConstants) continue;
        F(object).Set(1, "", 0, &QuietAddRef);
        F(object).Set(2, "", 0, &QuietRelease);
    }
    // What is always there while a neighbourhood is on screen.
    for (const auto &[slot, fake] : {std::pair{8, kNbhManager}, {9, kFamilies}, {10, kNeighbors}, {24, kDefinitions}})
        gWorld.globals[slot] = &F(fake);
}

// ---- The stand-ins ----

bool LogPath(uint32_t what, const char *name, cIGZString *out, bool userData, int32_t mask, const char *folder)
{
    static_cast<cRZString *>(out)->mString = userData ? "C:/User/Neighborhoods/" : "C:/Game/Neighborhoods/";
    static_cast<cRZString *>(out)->mString += folder;
    Note(what);
    LogChars(name);
    Ev(userData);
    Ev(uint32_t(mask));
    return true;
}
bool __cdecl StandFolder(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    if (gDraw.hidesUserFolder && userData) return true;
    return LogPath(0x30, name->ToChar(), out, userData, mask, "");
}
bool __cdecl StandFolderFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return LogPath(0x31, name, out, userData, mask, "");
}
bool __cdecl StandLots(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return LogPath(0x32, name->ToChar(), out, userData, mask, "Lots/");
}
bool __cdecl StandCharacters(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    return LogPath(0x33, name->ToChar(), out, userData, mask, "Characters/");
}
bool __cdecl StandCharactersFromChars(const char *name, cIGZString *out, bool userData, int32_t mask)
{
    return LogPath(0x34, name, out, userData, mask, "Characters/");
}
uint32_t __cdecl StandCreate(cRZString *path) { return Note(0x35), LogString(path), 0; }
uint8_t __cdecl StandEnsure(cRZString *path) { return Note(0x36), LogString(path), 1; }
bool __cdecl StandExists(const cIGZString &path)
{
    Note(0x37);
    LogString(&path);
    if (gDraw.hidesUserFolder) return gDraw.hasSharedPackage;
    return gDraw.takenNames != 0 && gDraw.takenNames-- != 0;
}
bool __cdecl StandMove(const cIGZString &from, const cIGZString &to)
{
    return Note(0x38), LogString(&from), LogString(&to), true;
}
bool __cdecl StandCopyTree(const cRZString *from, const cRZString *to, bool overwrite)
{
    return Note(0x39), LogString(from), LogString(to), Ev(overwrite), true;
}
bool __cdecl StandPrepareDelete(const cRZString *path, uint32_t mask, bool enable)
{
    return Note(0x3a), LogString(path), Ev(mask), Ev(enable), true;
}
bool __cdecl StandRemove(const cRZString *path, bool recursive) { return Note(0x3b), LogString(path), Ev(recursive), true; }
uint32_t __cdecl StandProduct() { return Note(0x3c), 0x11; }
bool __fastcall StandOpen(cRZFile *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    Note(0x3d);
    for (const uint32_t word : {access, creation, sharing}) Ev(word);
    LogString(&self->mPath);
    return gDraw.opensFile;
}
void __fastcall StandPattern(DirectoryScan *self, void *, const cRZString *pattern, bool scanNow)
{
    Note(0x3e);
    LogString(&self->mDirectory);
    LogString(pattern);
    for (const bool flag : {scanNow, self->mKeepDotDot, self->mKeepDot}) Ev(flag);
    self->mEntries.clear();
    self->mCursorIndex = -1;
    self->mCount = 0;
    for (uint32_t i = 0; i < gDraw.fileCount; ++i) {
        dscan::Entry &entry = self->mEntries.emplace_back(self);
        entry.mName.mString = i % 2 ? "N001_User00001.package" : "N001_a character with a long name";
        entry.mName.mString += char('0' + i);
        entry.mName.mString += ".package";
        entry.mKind = Missing(i * 77) ? dscan::kFolder : dscan::kFile;
        ++self->mCount;
    }
}
void __fastcall StandLeave(Controller *, void *) { Note(0x3f); }
void __fastcall StandUnload(Controller *, void *, uint32_t parts) { Note(0x40), Ev(parts); }
void __cdecl GameFree(void *block) { ::operator delete(block); }

struct MoreStandIns {
    shape::CodePatch gameFree{0x82540f, reinterpret_cast<const void *>(&GameFree)};
    shape::StandIn folder{0xc0b314, &BuildNeighborhoodPath, &StandFolder};
    shape::StandIn folderFromChars{0xc0b362, &BuildNeighborhoodPathFromChars, &StandFolderFromChars};
    shape::StandIn lots{0xc0b232, &BuildNeighborhoodLotsPath, &StandLots};
    shape::StandIn characters{0xc0b150, &BuildNeighborhoodCharactersPath, &StandCharacters};
    shape::StandIn charactersFromChars{0xc0b1b9, &BuildNeighborhoodCharactersPathFromChars, &StandCharactersFromChars};
    shape::StandIn create{0x1c4caf, &appbase::CreateDirectories, &StandCreate};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsure};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &StandExists};
    shape::StandIn move{0x1c2f48, &cRZFile::MovePath, &StandMove};
    shape::StandIn copyTree{0x1c4a73, &CopyDirectoryTree, &StandCopyTree};
    shape::StandIn prepareDelete{0x1c628f, &PrepareTreeForDelete, &StandPrepareDelete};
    shape::StandIn remove{0x1c5fa0, &RemoveDirectoryPath, &StandRemove};
    shape::StandIn product{0xb39350, &cTSProductInfo::RunningProduct, &StandProduct};
    shape::StandIn open{0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandOpen};
    shape::StandIn pattern{0x1c63d4, &DirectoryScan::SetPattern, &StandPattern};
    shape::StandIn leave{0xc37230, &Controller::LeaveNeighborhood, &StandLeave};
    shape::StandIn unload{0xc3c26c, &Controller::UnloadNeighborhood, &StandUnload};
};

} // namespace
} // namespace gsc_steps_test

DIFF_TEST(GameStateController_CreateNeighborhood, 0xc3026a)
{
    using namespace gsc_steps_test;
    const MoreStandIns stands;
    const auto prepare = [](const Case &t) {
        Prepare(t);
        constexpr uint32_t kFrom[] = {Controller::kModeNeighborhood, Controller::kModeLeavingLot,
                                      Controller::kModeInstallingTemplate, Controller::kModeNeighborhoodChooser,
                                      Controller::kModeLot};
        t.c.mModeId = kFrom[t.rng() % std::size(kFrom)];
        t.c.mInstallingTemplates = t.rng() % 2;
    };
    RunPrepared(ctx, "GameStateController_CreateNeighborhood", 4000, prepare, [](const Case &t) {
        using Fn = bool(__thiscall *)(void *, void *);
        Ev(t.Function<Fn>(0xc3026a, &A::CreateNeighborhood)(&t.c, &F(kSpecification)));
    });
}

DIFF_TEST(GameStateController_ImportSharedNeighborhood, 0xc2f601)
{
    using namespace gsc_steps_test;
    const MoreStandIns stands;
    const auto prepare = [](const Case &t) {
        Prepare(t);
        gDraw.hidesUserFolder = true;
    };
    RunPrepared(ctx, "GameStateController_ImportSharedNeighborhood", 3000, prepare, [](const Case &t) {
        t.Function<void(__thiscall *)(void *)>(0xc2f601, &A::ImportSharedNeighborhood)(&t.c);
    });
}

DIFF_TEST(GameStateController_RestoreTutorialNeighborhood, 0xc39dc0)
{
    using namespace gsc_steps_test;
    const MoreStandIns stands;
    const auto prepare = [](const Case &t) {
        Prepare(t);
        if (t.rng() % 4) t.c.mModeId = Controller::kModeNeighborhood;
        if (t.rng() % 8 == 0) t.c.mNeighborhoodInfo = nullptr;
        if (t.rng() % 2) gWorld.matchesTutorial = false;
    };
    RunPrepared(ctx, "GameStateController_RestoreTutorialNeighborhood", 400, prepare, [](const Case &t) {
        t.Function<void(__thiscall *)(void *)>(0xc39dc0, &A::RestoreTutorialNeighborhood)(&t.c);
    });
}

DIFF_TEST(GameStateController_RemoveLot, 0xc39b1a)
{
    using namespace gsc_steps_test;
    Run(ctx, "GameStateController_RemoveLot", 60, [](const Case &t) {
        On<&cITSNeighborhood::RemoveLot>(kNeighborhood, kJunk | t.rng() % 2);
        void *const lot = t.rng() % 6 ? DrawLot(t.rng) : nullptr;
        Ev(t.Function<bool(__thiscall *)(void *, void *)>(0xc39b1a, &A::RemoveLot)(&t.c, lot));
    });
}
