#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSBodyPartDataFactory.h"
#include "cas/cTSCASCheats.h"
#include "cas/cTSSkinBase.h"
#include "sg/cTSSGSystemHelpers.h"
#include "cas/AgeBits.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "gz/CommandBase.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/HexParse.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h"

#include <algorithm>
#include <cstring>

namespace nTSCASCore {

namespace {

// Copies 16 bytes like the original's movups load-then-store (the source is read completely first).
void CopyBlock16(void *dest, const void *src)
{
    uint8_t block[16];
    std::memcpy(block, src, sizeof(block));
    std::memcpy(dest, block, sizeof(block));
}

// A GUID as the records name it.
constexpr char kGuidFormat[] = "%08x-%04x-%04x-%04x-%04x%08x";

} // namespace

// Body: mov eax,[esp+4]; movups xmm0,[eax]; movups [ecx+0xb8],xmm0; ret 4.
void BodyPartSystemIface::StoreBlockB8(const void *src)
{
    CopyBlock16(mBlockB8, src);
}

// Body: the same copy to +0xc8.
void BodyPartSystemIface::StoreBlockC8(const void *src)
{
    CopyBlock16(mBlockC8, src);
}

// Body: the same copy to +0xd8.
void BodyPartSystemIface::StoreBlockD8(const void *src)
{
    CopyBlock16(mBlockD8, src);
}

void BodyPartSystemIface::StoreDword108(uint32_t value)
{
    mCoatFlags = value;
}

void BodyPartSystemIface::StoreByte10C(uint8_t value)
{
    mUsesPlainCoat = value;
}

void BodyPartSystemIface::StoreByte129(uint8_t value)
{
    mCheckOffsetLimits = value;
}

// Returns eax whole: 1 for mode 0; for a positive mode the mode with its low byte replaced by ([+0x120] != 0);
// for a negative mode the mode with its low byte cleared. Callers read al.
uint32_t BodyPartSystemIface::ByteGate120(int32_t mode)
{
    const uint32_t bits = static_cast<uint32_t>(mode);
    if (mode == 0) return 1;
    if (mode > 0) return (bits & ~0xffu) | (mAllLevelsOfDetail != 0 ? 1u : 0u);
    return bits & ~0xffu;
}

const char *BodyPartSystemIface::GetText()
{
    return mRegion.mString.c_str();
}

int32_t BodyPartSystemIface::RedoStackCount() { return static_cast<int32_t>(mRedoStack->size()); }

int32_t BodyPartSystemIface::StackCount() { return static_cast<int32_t>(mStack->size()); }

// 0xcf2160: indexes 0 and 1 give the keys at +0xe8 and +0xf8; anything else gives the shared zero GUID (0x4f8e50).
const void *BodyPartSystemIface::GetKey(uint32_t index)
{
    if (index > 1) return reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
    return mKeys[index];
}

// AgeIndexBit (0x267350, src/cas/AgeBits.h) of the selector.
uint32_t BodyPartSystemIface::AgeMask()
{
    return AgeIndexBit(mAge);
}

// Walks the stack oldest first. A weight of NaN counts as non-zero (the compare skips only on an exact zero).
bool BodyPartSystemIface::HasActiveMorph(const char *name)
{
    for (const BodyPartEntry &e : *mStack) {
        if (e.mKind == 1 && e.mWeight != 0.0f && _stricmp(name, e.Name()) == 0) return true;
    }
    return false;
}

float BodyPartSystemIface::TopMorphWeight(const char *name)
{
    if (!mStack->empty()) {
        const BodyPartEntry &top = mStack->back();
        if (top.mKind == 1 && _stricmp(name, top.Name()) == 0) return top.mWeight;
    }
    return 0.0f;
}

// Starts at the newest record and stops before index 0 (the oldest record is never looked at); a kind-1 record ends
// the walk. Kinds 2 and 7 whose name matches add their weight.
float BodyPartSystemIface::SumNamedWeights(const char *name, uint32_t)
{
    float sum = 0.0f;
    for (int32_t i = StackCount() - 1; i > 0; --i) {
        const BodyPartEntry &e = (*mStack)[i];
        if (e.mKind == 1) break;
        if ((e.mKind == 7 || e.mKind == 2) && _stricmp(name, e.Name()) == 0) sum = sum + e.mWeight;
    }
    return sum;
}

bool BodyPartSystemIface::ClearPartWeight(int32_t value, int32_t category)
{
    bool found = false;
    for (auto e = mStack->rbegin(); e != mStack->rend(); ++e) {
        if (e->mKind != 3) continue;
        if (category != -1 && category != e->mShortA) continue;
        if (value != e->mValue) continue;
        if (e->mWeight == 0.0f) continue;
        e->mWeight = 0.0f;
        found = true;
    }
    return found;
}

// The GUID is written as text and compared with the names of the kind-3 records.
void BodyPartSystemIface::ClearGuidPartWeights(const uint32_t *guid)
{
    if (mStack->empty()) return;
    cRZString text;
    text.Sprintf(kGuidFormat, guid[0], guid[1] >> 16, guid[1] & 0xffff, guid[2] >> 16,
                 guid[2] & 0xffff, guid[3]);
    for (BodyPartEntry &e : *mStack) {
        if (e.mKind == 3 && e.mName.mString == text.mString) e.mWeight = 0.0f;
    }
}

void BodyPartSystemIface::PushMarker()
{
    BodyPartEntry e;
    e.mKind = 8;
    mStack->push_back(e);
}

void BodyPartSystemIface::PushKind5(const void *items)
{
    if (mAge == 0) return;
    BodyPartEntry e;
    e.mKind = 5;
    e.mWeight = 1.0f;
    e.mItems = *static_cast<const BodyPartItemVector *>(items);
    mStack->push_back(e);
}

void BodyPartSystemIface::PushKind6(const NamedWeight *source)
{
    if (mAge == 0) return;
    mStack->push_back(BodyPartEntry(source->mName.ToChar(), 6, source->mWeight));
    mKind6Dirty = 1;
}

void BodyPartSystemIface::VisitIds(uint32_t a, uint32_t b)
{
    for (const uint32_t id : mListC) Face()->RefreshPart(a, b, id);
}

void BodyPartSystemIface::SetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float low, float high)
{
    for (const uint32_t id : mListC) {
        System()->SetPartOffsetLimits(kind, key, id, first, second, low, high);
    }
}

void BodyPartSystemIface::GetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float *low, float *high)
{
    for (const uint32_t id : mListC) {
        System()->GetPartOffsetLimits(kind, key, id, first, second, low, high);
    }
}

void BodyPartSystemIface::ApplyGuidText(const char *text, uint32_t a, uint32_t b)
{
    uint32_t guid[4];
    hexparse::ParseGuidText(guid, text);
    Face()->ApplyPartGuid(guid, static_cast<uint8_t>(a), static_cast<uint8_t>(b));
}

void BodyPartSystemIface::StoreKey(uint32_t index, const void *key)
{
    if (index > 1) return;
    if (std::memcmp(mKeys[index], key, 16) == 0) return;
    CopyBlock16(mKeys[index], key);
    auto *const system = System();
    system->ForgetParts(index == 0 ? 3 : 4); // the ears', the tail's
    system->UpdateCategoryMask();
}

void BodyPartSystemIface::ApplyAll(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5, uint32_t p6)
{
    p6 |= mKind6Dirty; // an OR into the argument's low byte
    mKind6Dirty = 0;
    cITSCASBodyPartSystem *const face = Face();
    const auto resetIndex = static_cast<uint8_t>(p6);
    if ((p5 & 0xff) != 0) {
        // Recurse through slot 22 for every pair of ids in the two lists.
        for (const uint32_t a : mListA) {
            for (const uint32_t b : mListB) face->ApplyAll(a, b, p3, p4, 0, p6);
        }
        return;
    }
    if (mAge == 0) {
        System()->UpdateLockedObjects(p1, p2);
        face->ApplyPart(p1, p2, 0, 0, 0, 1, 1, 1, 1, resetIndex);
        face->RebuildPartMaterials(p1, p2, p4, 1);
        if ((p3 & 0xff) != 0) face->RefreshPart(p1, p2, 0);
        return;
    }
    // Every id's modifiers, then the seams between them, then what is worn on them, then the geometry.
    System()->UpdateLockedObjects(p1, p2);
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, 0, 0, 1, 1, 0, 0, resetIndex);
    System()->AverageMeshSeams(p1, p2, false, false);
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, 0, 0, 1, 0, 0, 1, 0);
    System()->AverageLockedObjectSeams(p1, p2, false, false);
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, 0, 0, 1, 0, 1, 0, 0);
    face->RebuildPartMaterials(p1, p2, p4, 1);
    if ((p3 & 0xff) != 0) {
        for (const uint32_t id : mListC) face->RefreshPart(p1, p2, id);
    }
}

void BodyPartSystemIface::ApplyAllPasses(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4)
{
    cITSCASBodyPartSystem *const face = Face();
    const auto all = static_cast<uint8_t>(p3); // every kind and every key, or the part's own
    const uint8_t resetIndex = mKind6Dirty != 0 ? 1 : static_cast<uint8_t>(p4);
    mKind6Dirty = 0;
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, all, all, 1, 1, 0, 0, resetIndex);
    System()->AverageMeshSeams(p1, p2, all != 0, all != 0);
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, all, all, 0, 0, 0, 1, 0);
    System()->AverageLockedObjectSeams(p1, p2, all != 0, all != 0);
    for (const uint32_t id : mListC) face->ApplyPart(p1, p2, id, all, all, 1, 0, 1, 0, 0);
}

namespace {

// The newest record of the given kind, scanning from the end; null when there is none.
BodyPartEntry *FindNewestOfKind(BodyPartEntryVector &stack, int32_t kind)
{
    for (auto e = stack.rbegin(); e != stack.rend(); ++e) {
        if (e->mKind == kind) return &*e;
    }
    return nullptr;
}

} // namespace

BodyPartEntry *cTSCASBodyPartSystem::FindNewestKind5()
{
    return FindNewestOfKind(*mStack, 5);
}

BodyPartEntry *cTSCASBodyPartSystem::FindNewestKind6()
{
    return FindNewestOfKind(*mStack, 6);
}

bool BodyPartSystemIface::ItemsMatchNewestKind5(const BodyPartItemVector *items)
{
    const BodyPartEntry *record = System()->FindNewestKind5();
    if (!record) return false;
    return std::equal(items->begin(), items->end(), record->mItems.begin(), record->mItems.end(),
                      [](const BodyPartItem &a, const BodyPartItem &b) {
                          return a.mFirst.mString == b.mFirst.mString && a.mSecond.mString == b.mSecond.mString && a.mValue == b.mValue;
                      });
}

bool BodyPartSystemIface::MatchesNewestKind6(const NamedWeight *named)
{
    const BodyPartEntry *record = System()->FindNewestKind6();
    if (!record) return false;
    const std::string copy(named->mName.AsInterface()->ToChar());
    return record->mName.mString == copy && record->mWeight == named->mWeight;
}

namespace {

// Appends the names of the part records with a weight whose value `matches` picks.
template <typename Matches> void AppendPartNames(const BodyPartEntryVector &stack, NameVector *out, Matches matches)
{
    for (const BodyPartEntry &e : stack) {
        if (e.mWeight == 0.0f) continue;
        if (e.mKind == 3 && matches(e.mValue)) out->push_back(cRZString(e.Name()));
    }
}

} // namespace

void BodyPartSystemIface::CollectNamesValue0B(NameVector *out)
{
    if (mAge == 0) return;
    out->clear();
    AppendPartNames(*mStack, out, [](int32_t value) { return value == 0 || value == 0xb; });
}

void BodyPartSystemIface::CollectNamesValue5(NameVector *out)
{
    if (mAge == 0) return;
    out->clear();
    AppendPartNames(*mStack, out, [](int32_t value) { return value == 5; });
}

void BodyPartSystemIface::ClearRegionMasks() { mRegionMasks->clear(); }

void BodyPartSystemIface::ResetState()
{
    const uint8_t *zeroGuid = reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
    CopyBlock16(mBlockB8, zeroGuid);
    zeroGuid = reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
    CopyBlock16(mBlockC8, zeroGuid);
    zeroGuid = reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
    CopyBlock16(mBlockD8, zeroGuid);
    mCoatFlags = 1;
    mShapes->clear();
    Face()->ClearStacks();
    if (mAge != 0) AgeArchetypes().clear();
    mModifiers.clear();
    mGeometry.Clear();
    mLockedObjects.Clear();
    auto *const system = System();
    system->ForgetRegionGroup();
    system->ResetKeys(); // 0xce9690, a tail jump in the original
}

void BodyPartSystemIface::PopEntry(uint32_t moveToRedo)
{
    if (mStack->empty()) return;
    const BodyPartEntry removed(mStack->back());
    mStack->pop_back();
    if ((moveToRedo & 0xff) != 0) mRedoStack->push_back(removed);
    auto *const system = System();
    system->ForgetRegionGroup();
    system->ClearPartMeshes();
}

void BodyPartSystemIface::RedoEntry()
{
    if (mRedoStack->empty()) return;
    const BodyPartEntry record(mRedoStack->back());
    mRedoStack->pop_back();
    const char *const name = record.Name();
    auto *const system = System();
    switch (record.mKind) {
    case 0: Face()->PushKind0(name); break;
    case 1: Face()->AddMorph(name, record.mWeight, 1); break;
    case 2: system->PushNamedWeight(name, record.mWeight, true); break;
    case 3: Face()->ApplyGuidText(name, record.mWeight > 0.5f ? 1 : 0, 0); break;
    case 5: Face()->PushKind5(&record.mItems); break;
    case 7: system->PushNamedWeight(name, record.mWeight, false); break;
    case 8: Face()->PushMarker(); break;
    default: break;
    }
}

void BodyPartSystemIface::ClearStacks()
{
    mRedoStack->clear();
    mStack->clear();
    auto *const system = System();
    system->ForgetRegionGroup();
    system->ClearPartMeshes();
}

void BodyPartSystemIface::PushKind0(const char *name) { mStack->push_back(BodyPartEntry(name, 0, 1.0f)); }

// ---- The +0 face and the system's start-up helpers ----------------------------------------------------------------

namespace {

constexpr uint32_t kIID_cITSCASBodyPartSystem = 0xcb7d64f8;

// What these registrations make resources with: a factory's id and the resource type it makes.
constexpr uint32_t kBodyPartDataFactory = 0x6ccef9f2;
constexpr uint32_t kBodyPartDataType = 0xcccef852;
constexpr uint32_t kLockedObjectFactory = 0xaba91d51;
constexpr uint32_t kLockedObjectType = 0x11db585b;

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

cIGZPersistResourceManager *PersistResourceManager()
{
    return static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
}

} // namespace

bool cTSCASBodyPartSystem::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kIID_cITSCASBodyPartSystem) return rz::cRZSystemService::QueryInterface(riid, out);
    *out = static_cast<cITSCASBodyPartSystem *>(this);
    AddRef();
    return true;
}

bool cTSCASBodyPartSystem::Init()
{
    // The base's Init (shared 0x144910) answers true without side effects: the original's early return is dead.
    cIGZPersistResourceManager *const manager = PersistResourceManager();
    auto *const factory = new cTSBodyPartDataFactory;
    factory->AddRef();
    manager->RegisterFactory(kBodyPartDataFactory, kBodyPartDataType, factory);
    mLockedObjects.RegisterNoFactory();
    LoadFaceData();

    nGZCommandParser::cICommand *const blendLimit = new cBlendLimitCheat;
    {
        cRZAutoRefCount<cITSCheatSystem> cheats;
        if (cIGZFrameWork *framework = RZFramework()) {
            framework->GetSystemService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid, cheats.AsPPVoid());
        }
        if (cheats) cheats->AddCommand(blendLimit);
    }

    nGZCommandParser::cICommand *const purge = new cPurgeFaceSystemMemoryCheat;
    nTSSG::RegisterCheatIfTestingEnabled(purge); // registers the command with the cheat system
    cIGZCOM *director = GZCOM();
    director->CreateGuid(&mDirectorCookie);
    factory->Release();
    return true;
}

bool cTSCASBodyPartSystem::Shutdown()
{
    ClearRegionMasks();
    ResetState();
    mRecords->clear();
    mOffsetLimits->clear();
    mResources.clear();
    mLockedObjects.Clear();
    return true; // the base's Shutdown (shared 0x144910, a tail jump in the original)
}

void cTSCASBodyPartSystem::InitCategoryLists()
{
    mListB.clear();
    mListA.clear();
    mListC.clear();
    if (mAge == 0) {
        mListB.push_back(0);
        mListB.push_back(1);
        for (uint32_t id : {5u, 0u, 1u, 2u, 3u, 4u}) mListA.push_back(id);
        mListC.push_back(0);
    } else {
        mListB.push_back(0);
        for (uint32_t id : {5u, 3u, 4u}) mListA.push_back(id);
        for (uint32_t id : {2u, 1u, 4u}) mListC.push_back(id);
        if (mAge != 3) mListC.push_back(3);
    }
}

void cTSCASBodyPartSystem::InitTargetSurfaceNames()
{
    mSurfaceSets.clear();
    mSurfaceMap.clear();
    mSurfaceSets.resize(5);
    if (mAge == 0) return;

    // The target surfaces, the set each joins (2 the snout's, 3 the cranium's, 1 the body's) and the region it maps to.
    struct Target {
        const char *surface;
        const char *region;
        size_t regionLength;
        uint32_t set;
    };
    const char *const kSnout = "snout";
    const char *const kCranium = "cranium";
    const char *const kBody = "body";
    const Target kTargets[] = {
        {"jaw", kSnout, 5, 2},
        {"jaw_grip", kSnout, 5, 2},
        {"mouthtarget_surface", kSnout, 5, 2},
        {"nosetarget_surface", kSnout, 5, 2},
        {"tonguebase_grip", kSnout, 5, 2},
        {"behindears_surface", kCranium, 7, 3},
        {"headtarget_surface", kCranium, 7, 3},
        {"l_earbase_trans", kCranium, 7, 3},
        {"r_earbase_trans", kCranium, 7, 3},
        {"bellytarget_surface", kBody, 4, 1},
        {"rumptarget_surface", kBody, 4, 1},
        {"shouldertarget_surface", kBody, 4, 1},
    };
    for (const Target &t : kTargets) mSurfaceSets[t.set].insert(SurfaceSetName(t.surface, std::strlen(t.surface)));
    for (const Target &t : kTargets) {
        mSurfaceMap[SurfaceName(t.surface, std::strlen(t.surface))].mText.mString.assign(t.region, t.regionLength);
    }
}

void cTSCASBodyPartSystem::ResetKeys()
{
    for (uint32_t index = 0; index < 2; ++index) StoreKey(index, GetZeroResourceKey());
}

// `this` is not read.
void cTSCASLockedObjectManager::RegisterNoFactory()
{
    PersistResourceManager()->RegisterFactory(kLockedObjectFactory, kLockedObjectType, nullptr);
}

// ---- Slot 4: the FACE resource load (lane IU) -------------------------------------------------------------------------

namespace {

// A node of the game's std::list<std::string> (allocator-service storage, 0x1e7190).
struct DirectoryNode {
    DirectoryNode *mNext;
    DirectoryNode *mPrev;
    std::string mText; // +0x08
};
static_assert(sizeof(DirectoryNode) == 0x20, "DirectoryNode layout");

constexpr uint32_t kFaceDirectoriesQuery = 0x8ded6280;  // cTSAppCommonImpl slot 5: the directories to search
constexpr uint32_t kOpenMode = 2;
constexpr uint32_t kFaceResourceType = 0x46414345;      // 'FACE'
constexpr uint32_t kSerialRecordIid = 0xc56b8f08;       // cIGZPersistDBSerialRecord

} // namespace

void BodyPartSystemIface::LoadFaceData()
{
    cTSCASBodyPartSystem *const system = System();
    if (mRecords != nullptr) mRecords->clear();
    if (mOffsetLimits != nullptr) mOffsetLimits->clear();
    cITSPersistSystem *const persist = PersistSystem();
    persist->GetResourceManager(); // asked for and not used

    appdebugger::ListHeader directories{nullptr, 0};
    auto *sentinel = static_cast<DirectoryNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    directories.mHead = sentinel;
    appinit::GetAppOptionList(kFaceDirectoriesQuery, &directories, 1, 1,
                             0xffffffffu);
    for (DirectoryNode *node = sentinel->mNext; node != sentinel; node = node->mNext) {
        const cRZString path(node->mText.c_str());
        if (!cRZFile::PathExists(*path.AsInterface())) continue;
        cRZAutoRefCount<cITSPersistDBSegment> segment;
        cRZFileName fileName(path);
        cRZString drivePath;
        fileName.GetDrivePath(&drivePath);
        const cRZString &namePart = *fileName.GetName();
        const cRZString name(namePart.mString);
        persist->OpenSegmentFromValues(cITSPersistDBSegment::kIid, segment.AsPPVoid(), kOpenMode, drivePath.ToChar(), name.ToChar(), 1, 1);
        // The original asks the segment for its group without checking that it opened.
        const cGZPersistResourceKey key = {kFaceResourceType, segment->GetSegmentGroup(), 1, 0};
        cRZAutoRefCount<cIGZPersistDBRecord> record;
        if (static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager())->OpenRecord(key, record.AsOut(), 0) == 0) continue;
        cRZAutoRefCount<cIGZPersistDBSerialRecord> fields;
        record->QueryInterface(kSerialRecordIid, fields.AsPPVoid());
        uint32_t version = 0; // read and not used
        fields->GetFieldUint32(&version);
        uint32_t pairs = 0;
        fields->GetFieldUint32(&pairs);
        for (uint32_t i = 0; i < pairs; ++i) {
            cRZString text[4];
            for (cRZString &t : text) fields->GetFieldString(&t);
            system->AddRegionPair(text[0].ToChar(), text[1].ToChar(), text[2].ToChar(), text[3].ToChar());
        }
        uint32_t limits = 0;
        fields->GetFieldUint32(&limits);
        // As in the original, the numbers live across iterations: a read that fails leaves the previous value.
        uint32_t kind = 0, subKind = 0;
        float low = 0, high = 0;
        for (uint32_t i = 0; i < limits; ++i) {
            cRZString first, second;
            fields->GetFieldUint32(&kind);
            fields->GetFieldUint32(&subKind);
            fields->GetFieldString(&first);
            fields->GetFieldString(&second);
            fields->GetFieldFloat32(&low);
            fields->GetFieldFloat32(&high);
            Face()->SetOffsetLimits(kind, subKind, first.ToChar(), second.ToChar(), low, high);
        }
        record->Close();
        break; // the first package that has the resource is the only one read
    }
    appdebugger::DestroyStringListNodes(&directories, directories.mHead);
    FreeThroughAllocatorService(directories.mHead, 1);
}

} // namespace nTSCASCore
