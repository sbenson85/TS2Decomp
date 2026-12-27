#include "ts/cTSNeighborhood.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/ComFramework.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/NeighborhoodDelegate.h"
#include "ifaces/NeighborhoodInStream.h"
#include "ifaces/NeighborhoodLot.h"
#include "ifaces/NeighborhoodLotKind.h"
#include "ifaces/NeighborhoodMember.h"
#include "ifaces/NeighborhoodOutStream.h"
#include "ifaces/NeighborhoodOwnerFace.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSStringSet.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZVariant.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSNeighborhoodConstants.h"

#include <algorithm>
#include <cstring>
#include <new>

static_assert(sizeof(NeighborhoodLotMap::iterator) == 4);

namespace {
constexpr uint32_t kUnknownInterface = 1;
constexpr uint32_t kSerializableInterface = 0xe4fda3d4;
constexpr uint32_t kOwnInterface = 0x7aa51c46;
constexpr uint32_t kPersistResourceInterface = 0x456b8f1d; // answered with the face at +4
constexpr uint32_t kContainerInterface = 0x8db5bf48;       // answered with the face at +8
constexpr uint32_t kLotKindSkipped = 0x10;                 // lots whose kind object is of this type are not searched

// What a new neighbourhood is called until its record is read: the token of the default terrain type.
constexpr char kDefaultName[] = "Temperate";
constexpr float kTerrainCellSize = 10.0f;
} // namespace

namespace {
// A counted pointer held by a local of the original: released when it goes out of scope.
struct Held {
    void *object = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held() noexcept(false) { if (object) As<cIGZUnknown>(object)->Release(); }
};

// Replaces a counted pointer slot: counts the new object, stores it, releases the old one (the order of the original).
void Replace(void *&slot, void *object)
{
    void *old = slot;
    if (object == old) return;
    if (object) As<cIGZUnknown>(object)->AddRef();
    slot = object;
    if (old) As<cIGZUnknown>(old)->Release();
}

// Takes a counted pointer out of a slot (the slot is cleared first), releasing it.
void Drop(void *&slot)
{
    if (void *old = slot) {
        slot = nullptr;
        As<cIGZUnknown>(old)->Release();
    }
}

// cITSInventory slot 17, RemoveTokensWithGuid (called by NotifyMembers 0x4737e0 for every inventory of the
// neighbourhood).
class cIInventoryTokenSlot : public padslots::PadAfter<cIGZUnknown, 14> {
public:
    virtual void RemoveTokensWithGuid(uint32_t value) = 0; // slot 17
};

// cITSNeighborhood slots 74 and 75 of the neighbourhood this one delegates to (AdjustCounter 0x4754d0,
// LookupEntryText 0x475a70).
class cINeighborhoodCounterLookup : public padslots::PadAfter<cIGZUnknown, 71> {
public:
    virtual int32_t AdjustCounter(int32_t delta) = 0;             // slot 74
    virtual uint8_t LookupEntryText(int32_t entryId, void *out) = 0; // slot 75
};

// cITSFamily slot 30, HasMemberObject (RefreshLotFlags 0x47aef0 asks the active family).
class cIFamilyMemberSlot : public padslots::PadAfter<cIGZUnknown, 27> {
public:
    virtual uint8_t HasMemberObject(void *object) = 0; // slot 30
};

// cITSPerson slots 10 and 11, GetPersonData and SetPersonData (RefreshLotFlags 0x47aef0 sets the person type, 0x20).
class cIPersonDataSlots : public padslots::PadAfter<cIGZUnknown, 7> {
public:
    virtual uint16_t GetPersonData(uint32_t attr, uint32_t flag) = 0;              // slot 10
    virtual void SetPersonData(uint32_t attr, uint32_t value, uint32_t flag) = 0; // slot 11
};

// cITSLotInfo slot 29, StoreNamesInResource (called by SaveLot 0x479610).
class cILotInfoSaveText : public padslots::PadAfter<cIGZUnknown, 26> {
public:
    virtual uint8_t StoreNamesInResource(uint32_t lot, uint32_t group) = 0; // slot 29
};

// The variant the stream is handed to remember the version of the record it reads: a sint32 one (0x9c7b16), where the
// writers' are uint32 (0x9c7b3d).
cRZVariant *NewReadMetadata(uint32_t version)
{
    return new cRZVariant(int32_t(version));
}

// Reads one helper map: its previous contents go, then a count and that many (id, object) records; each object is made by
// the framework, given its kind and id, reads itself and replaces what the map held under the id's low 16 bits.
void ReadMemberMap(NeighborhoodMemberMap &map, ifaces::NeighborhoodInStream *in, void *stream, uint32_t kind)
{
    map.clear();
    int32_t count = 0;
    in->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        uint32_t id = 0;
        in->GetSint32(&id);
        Held member;
        cIGZCOM *framework = GZCOM();
        if (framework->GetClassObject(cTSNeighborhood::kHelperClass, cTSNeighborhood::kHelperInterface, &member.object)) {
            As<ifaces::NeighborhoodMember>(member.object)->SetIdentity(kind, id);
            As<ifaces::NeighborhoodMember>(member.object)->Read(stream);
            map[static_cast<int16_t>(id & 0xffff)].Assign(member.object);
        }
    }
}

void WriteMemberMap(NeighborhoodMemberMap &map, ifaces::NeighborhoodOutStream *out, void *stream)
{
    out->SetSint32(static_cast<uint32_t>(map.size()));
    for (auto &entry : map) {
        out->SetSint32(static_cast<uint32_t>(static_cast<int32_t>(entry.first)));
        As<ifaces::NeighborhoodMember>(entry.second.Get())->Write(stream);
    }
}

// The bounds of a lot: left, top, right, bottom.
struct Bounds { int32_t left, top, right, bottom; };

// Whether the lot takes part in the searches: valid, and its kind object is not of type 0x10. Fills the bounds when it does.
// The lot's own record (non-null for a lot that takes part) is handed back through *record.
bool SearchableLot(void *lot, Bounds *bounds, void **record = nullptr)
{
    auto *object = As<ifaces::NeighborhoodLot>(lot);
    void *value = object->GetLotObject();
    if (!value) return false;
    if (record) *record = value;
    if (object->GetKind()->IsKind(kLotKindSkipped)) return false;
    object->GetBounds(&bounds->left);
    return true;
}

// The overlap test of slots 59 / 60 against the rectangle {left, top, right, bottom}: the bounds must pass the plain
// containment tests first, then the clipped rectangle must have a positive size (a difference that wraps counts as
// negative, as in the original's signed arithmetic).
bool OverlapsPositively(const Bounds &lot, const int32_t *rect)
{
    if (!(lot.left <= rect[2] && rect[0] <= lot.right && lot.top <= rect[3] && rect[1] <= lot.bottom)) return false;
    const int32_t clippedLeft = std::max(lot.left, rect[0]);
    const int32_t clippedTop = std::max(lot.top, rect[1]);
    const int32_t clippedRight = std::min(lot.right, rect[2]);
    const int32_t clippedBottom = std::min(lot.bottom, rect[3]);
    const auto positive = [](int32_t high, int32_t low) {
        const int32_t difference = static_cast<int32_t>(static_cast<uint32_t>(high) - static_cast<uint32_t>(low));
        return high != low && -1 < difference;
    };
    return positive(clippedRight, clippedLeft) && positive(clippedBottom, clippedTop);
}
} // namespace

NeighborhoodTextEntry::NeighborhoodTextEntry(const cIGZString &name, void *held)
    : mText(name), mHeld(held)
{
    if (mHeld) As<cIGZUnknown>(mHeld)->AddRef();
}

NeighborhoodTextEntry::NeighborhoodTextEntry(const NeighborhoodTextEntry &other) : mText(other.mText), mHeld(other.mHeld)
{
    if (mHeld) As<cIGZUnknown>(mHeld)->AddRef();
}

NeighborhoodTextEntry::~NeighborhoodTextEntry() noexcept(false)
{
    if (mHeld) As<cIGZUnknown>(mHeld)->Release();
    mText.Destruct();
}

cGZPersistResourceKey cTSNeighborhood::GetKey()
{
    cGZPersistResourceKey key;
    std::memcpy(&key, mKey, sizeof(mKey));
    return key;
}
bool cTSNeighborhood::SetKey(const cGZPersistResourceKey &key)
{
    std::memcpy(mKey, &key, sizeof(mKey));
    return true;
}
bool cTSNeighborhood::SetInstance(uint32_t instance)
{
    mKey[2] = instance;
    return true;
}

cTSNeighborhood *cTSNeighborhood::Create() { return new (std::nothrow) cTSNeighborhood; }

cTSNeighborhood::cTSNeighborhood()
{
    mRefCount = 0;
    mWidth = 0x80;
    mHeight = 0x80;
    new (&mName) cRZString(kDefaultName);
    new (&mLots) NeighborhoodLotMap();
    new (&mTexts) NeighborhoodTextSet();
    mNextLotNumber = 1;
    mLotCursor = mLots.end();
    mStateHelper = nullptr;
    new (&mMembers1) NeighborhoodMemberMap();
    new (&mMembers2) NeighborhoodMemberMap();
    new (&mMembers3) NeighborhoodMemberMap();
    mKey[0] = mKey[1] = mKey[2] = mKey[3] = 0;
    mFlags = 1;
    mStringTable = nullptr;
    new (&mPlain) NeighborhoodPlainMap();
    mInitialized = 0;
    mFlagByte = 0;
    new (&mServiceIds) NeighborhoodIdSet();
    mDelegate = nullptr;
    mSecondOwner = nullptr;
    mOwner = nullptr;
    mLotsLoaded = 0;
    std::memset(mCode, 0, sizeof(mCode));
    mServiceIds.insert(0xa4);
    mServiceIds.insert(0xaf);
    mServiceIds.insert(0x9e);
}

cTSNeighborhood::~cTSNeighborhood()
{
    if (mOwner) As<cIGZUnknown>(mOwner)->Release();
    if (mSecondOwner) As<cIGZUnknown>(mSecondOwner)->Release();
    if (mDelegate) As<cIGZUnknown>(mDelegate)->Release();
    mServiceIds.~NeighborhoodIdSet();
    mPlain.~NeighborhoodPlainMap();
    if (mStringTable) As<cIGZUnknown>(mStringTable)->Release();
    mMembers3.~NeighborhoodMemberMap();
    mMembers2.~NeighborhoodMemberMap();
    mMembers1.~NeighborhoodMemberMap();
    if (mStateHelper) As<cIGZUnknown>(mStateHelper)->Release();
    mTexts.~NeighborhoodTextSet();
    mLots.~NeighborhoodLotMap();
    mName.Destruct();
}

bool cTSNeighborhood::QueryInterface(uint32_t id, void **out)
{
    void *face;
    switch (id) {
    case kOwnInterface:
    case kUnknownInterface:
    case kSerializableInterface: face = this; break;
    case kPersistResourceInterface: face = static_cast<cIGZPersistResource *>(this); break;
    case kContainerInterface: face = static_cast<cITSDataContainer *>(this); break;
    default: return false;
    }
    *out = face;
    AddRef();
    return true;
}

uint32_t cTSNeighborhood::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this; // slot 76, flags 1
    return 0;
}

uint32_t cTSNeighborhood::GetGZCLSID() { return kClassId; }

void __fastcall cTSNeighborhood::EnsureStateHelper(cTSNeighborhood *self)
{
    if (!self->mStateHelper) {
        cIGZCOM *framework = GZCOM();
        Drop(self->mStateHelper);
        if (framework->GetClassObject(kHelperClass, kHelperInterface, &self->mStateHelper))
            As<ifaces::NeighborhoodMember>(self->mStateHelper)->SetIdentity(0, 0);
        if (!self->mStateHelper) return;
    }
    uint32_t value;
    if (self->mDelegate) {
        auto *face = As<ifaces::NeighborhoodDelegate>(self->mDelegate)->GetOwnerFace();
        value = face->GetOwnerValue();
    } else {
        value = As<ifaces::NeighborhoodOwnerFace>(self->PersistFace())->GetOwnerValue();
    }
    if (value) As<ifaces::NeighborhoodMember>(self->mStateHelper)->SetOwnerValue(value);
}

bool cTSNeighborhood::Write(ifaces::cIGZOStream *stream)
{
    auto *out = As<ifaces::NeighborhoodOutStream>(stream);
    out->SetUint32(kClassId);
    out->SetUint32(kVersion);
    out->SetUint32(0);
    auto *metadata = new cRZVariant(uint32_t(kVersion));
    out->SetMetadata(metadata);
    out->SetUint32(mWidth);
    out->SetUint32(mHeight);
    out->SetString(&mName);
    for (uint16_t word : mCode) out->SetUint16(word);
    As<ifaces::NeighborhoodMember>(mStateHelper)->Write(stream);
    WriteMemberMap(mMembers1, out, stream);
    WriteMemberMap(mMembers2, out, stream);
    WriteMemberMap(mMembers3, out, stream);
    out->SetUint8(mFlagByte);
    out->SetUint32(mFlags);
    return out->GetError() == 0;
}

bool cTSNeighborhood::Read(ifaces::cIGZIStream *stream)
{
    auto *in = As<ifaces::NeighborhoodInStream>(stream);
    // The class id and the spare word go to a stack word of the original; a failing read leaves it alone (zero here).
    uint32_t spare = 0;
    int32_t version = 0;
    in->GetUint32(&spare);
    in->GetSint32(&version);
    in->GetUint32(&spare);
    in->SetMetadata(NewReadMetadata(static_cast<uint32_t>(version)));
    EnsureStateHelper(this);
    if (version > 0x6a) {
        in->GetUint32(&mWidth);
        in->GetUint32(&mHeight);
    }
    if (version > 0x6d) in->GetString(&mName);
    if (version < 0x14) {
        in->GetUint16(&mCode[0]);
    } else {
        for (uint16_t &word : mCode) in->GetUint16(&word);
    }
    if (version > 0x65) {
        // ORIGINAL-BUG: when the framework cannot create the state helper (EnsureStateHelper left it null), this call
        // goes through a null pointer and crashes. Reproduced.
        As<ifaces::NeighborhoodMember>(mStateHelper)->Read(stream);
        ReadMemberMap(mMembers1, in, stream, 1);
        ReadMemberMap(mMembers2, in, stream, 2);
        ReadMemberMap(mMembers3, in, stream, 3);
    }
    if (version > 0x6e) {
        // The original reads into a byte of its stack frame that holds heap-address bits when nothing wrote it before; a failed
        // read there would store that. It starts at zero here (the test streams always deliver the byte).
        uint8_t flag = 0;
        in->GetUint8(&flag);
        mFlagByte = flag != 0;
    }
    if (version < 0x70) mFlags = 0;
    else in->GetUint32(&mFlags);
    return in->GetError() == 0;
}

cIGZPersistResource *cTSNeighborhood::GetPersistResource() { return static_cast<cIGZPersistResource *>(this); }

uint8_t cTSNeighborhood::GetFlag0() { return mFlags & 1; }
void cTSNeighborhood::SetFlag0() { mFlags |= 1; }
void cTSNeighborhood::SetDelegate(void *object) { Replace(mDelegate, object); }
void cTSNeighborhood::SetSecondOwner(void *object) { Replace(mSecondOwner, object); }
uint16_t cTSNeighborhood::GetCodeWord(int32_t index) { return mCode[index]; }
void cTSNeighborhood::SetCodeWord(int32_t index, uint16_t value) { mCode[index] = value; }

void *cTSNeighborhood::GetStateHelperOrDelegated()
{
    if (mDelegate) return As<ifaces::NeighborhoodDelegate>(mDelegate)->GetStateHelper();
    return mStateHelper;
}

void cTSNeighborhood::ClearMemberMap1() { mMembers1.clear(); }
void cTSNeighborhood::ClearMemberMap2() { mMembers2.clear(); }
void cTSNeighborhood::ClearMemberMap3() { mMembers3.clear(); }

namespace {
template <class Map> void StoreIterator(void **out, typename Map::iterator it) { std::memcpy(out, &it, sizeof(void *)); }
} // namespace

void **cTSNeighborhood::MemberMap1Begin(void **out) { StoreIterator<NeighborhoodMemberMap>(out, mMembers1.begin()); return out; }
void **cTSNeighborhood::MemberMap1End(void **out) { StoreIterator<NeighborhoodMemberMap>(out, mMembers1.end()); return out; }
void **cTSNeighborhood::MemberMap2Begin(void **out)
{
    if (mDelegate) As<ifaces::NeighborhoodDelegate>(mDelegate)->MemberMap2Begin(out);
    else StoreIterator<NeighborhoodMemberMap>(out, mMembers2.begin());
    return out;
}
void **cTSNeighborhood::MemberMap2End(void **out)
{
    if (mDelegate) As<ifaces::NeighborhoodDelegate>(mDelegate)->MemberMap2End(out);
    else StoreIterator<NeighborhoodMemberMap>(out, mMembers2.end());
    return out;
}
void **cTSNeighborhood::MemberMap3Begin(void **out)
{
    if (mDelegate) As<ifaces::NeighborhoodDelegate>(mDelegate)->MemberMap3Begin(out);
    else StoreIterator<NeighborhoodMemberMap>(out, mMembers3.begin());
    return out;
}
void **cTSNeighborhood::MemberMap3End(void **out)
{
    if (mDelegate) As<ifaces::NeighborhoodDelegate>(mDelegate)->MemberMap3End(out);
    else StoreIterator<NeighborhoodMemberMap>(out, mMembers3.end());
    return out;
}

void cTSNeighborhood::SetSize(uint32_t width, uint32_t height)
{
    mWidth = width;
    mHeight = height;
}

void *cTSNeighborhood::RewindLots()
{
    mLotCursor = mLots.begin();
    return NextLot();
}

void *cTSNeighborhood::NextLot()
{
    if (mLotCursor == mLots.end()) return nullptr;
    void *lot = mLotCursor->second.Get();
    ++mLotCursor;
    return lot;
}

void *cTSNeighborhood::GetLot(int32_t number)
{
    // A lower bound on the (signed) number accepted when the node's key is not above it: an exact match; the head gives null.
    auto it = mLots.lower_bound(number);
    if (it != mLots.end() && it->first <= number) return it->second.Get();
    return nullptr;
}

void *cTSNeighborhood::FindLotAt(int32_t x, int32_t y)
{
    for (auto it = mLots.begin(); it != mLots.end(); ++it) {
        void *lot = it->second.Get();
        Bounds b;
        if (!SearchableLot(lot, &b)) continue;
        if (x >= b.left && y >= b.top && x <= b.right && y <= b.bottom) return lot;
    }
    return nullptr;
}

void *cTSNeighborhood::FindLotOverlapping(const int32_t *rect)
{
    for (auto it = mLots.begin(); it != mLots.end(); ++it) {
        void *lot = it->second.Get();
        Bounds b;
        if (SearchableLot(lot, &b) && OverlapsPositively(b, rect)) return lot;
    }
    return nullptr;
}

void cTSNeighborhood::CollectLotsOverlapping(const int32_t *rect, LotRecordVector *out)
{
    out->clear();
    for (auto it = mLots.begin(); it != mLots.end(); ++it) {
        void *lot = it->second.Get();
        Bounds b;
        void *record = nullptr;
        // The collected values are the records the lots hand out (slot 18), not the lots.
        if (SearchableLot(lot, &b, &record) && OverlapsPositively(b, rect) && std::find(out->begin(), out->end(), record) == out->end())
            out->push_back(record);
    }
}

uint8_t cTSNeighborhood::GetFlagByte() { return mFlagByte; }
uint32_t cTSNeighborhood::GetGlobalWord() { return static_cast<uint32_t>(ts_neighborhood_constants::LayoutHistoryFillValue()); }
float cTSNeighborhood::GetGlobalFloatA() { return ts_neighborhood_constants::LotSizeWeight(); }
float cTSNeighborhood::GetGlobalFloatB() { return ts_neighborhood_constants::YardScoreMultiplier(); }
float cTSNeighborhood::GetTerrainCellSize() { return kTerrainCellSize; }

// ---- initialisation, persistence of the lots, counters and string tables ----

namespace {
constexpr uint32_t kCounterRecordType = 0x0fdfb4f5;
constexpr uint32_t kLotRecordType = 0x0bf999e7;
constexpr uint32_t kDbSegmentInterface = 0x656b8f0c;
constexpr uint32_t kReaderInterface = 0x051b11bd;
constexpr uint32_t kWriterInterface = 0xc51b11cb;
constexpr uint32_t kStringTableType = 0x53545223;
constexpr uint32_t kStringTableInstance = 0x1f4;
constexpr uint32_t kStringTableClass = 0xdb4cb0f9;
constexpr uint32_t kStringTableInterface = 0xfb4cb0de;
constexpr uint32_t kEntryClassId = 0xafe3c527;
constexpr char kLotFileFormat[] = "%s_Lot%d";

__forceinline void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }
__forceinline void *ResourceManager() { return GetCachedPersistResourceManager(); } // 0x20deb5

// A resource key as the persist system takes it (16 bytes). A struct rather than an array: arrays on the stack would get a
// stack-protector cookie the original does not have.
struct RecordKey {
    uint32_t type, group, instance, high;
};

// The group of the neighbourhood's persist face (slot 6).
uint32_t PersistGroup(void *face) { return As<ifaces::cIGZPersistResource>(face)->GetGroup(); }
} // namespace

uint8_t cTSNeighborhood::Initialize(void *owner)
{
    if (!mInitialized) {
        mInitialized = 1;
        Replace(mOwner, owner);
        EnsureStateHelper(this);
        // The message face through the base conversion (null-tested: the original's compare-and-select).
        mServiceIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    }
    return 1;
}

uint8_t cTSNeighborhood::Shutdown()
{
    mInitialized = 0;
    Drop(mStateHelper);
    Drop(mDelegate);
    Drop(mSecondOwner);
    Drop(mOwner);
    mLots.clear();
    mTexts.clear();
    mNextLotNumber = 1;
    mServiceIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return 1;
}

uint8_t cTSNeighborhood::Save()
{
    return As<ifaces::cITSPersistSystem>(PersistSystem())
        ->SaveResource(reinterpret_cast<ifaces::cIGZPersistResource *>(GetPersistResource()), nullptr);
}

uint8_t cTSNeighborhood::FormatNumber(cRZString *out, uint32_t value, void *numberService)
{
    if (!numberService) numberService = As<ifaces::cITSGameStateController>(GetGameStateController())->GetNeighborhoodInfo();
    As<cIGZString>(out)->Sprintf(
        kLotFileFormat, As<cIGZString>(As<ifaces::cITSNeighborhoodInfo>(numberService)->GetFilePrefix())->ToChar(), value);
    return value != 0;
}

uint8_t cTSNeighborhood::FormatNumberOf(cRZString *out, void *object, void *numberService)
{
    return FormatNumber(out, static_cast<uint32_t>(As<ifaces::cITSLotInfo>(object)->GetLotNumber()), numberService);
}

const char *cTSNeighborhood::GetNameText() { return As<cIGZString>(&mName)->ToChar(); }

void cTSNeighborhood::NotifyMembers(uint32_t value)
{
    if (mDelegate) As<ifaces::cITSNeighborhood>(mDelegate)->NotifyInventories(value);
    if (TSGlobals()) {
        if (TSGlobals()->GetGlobalInventory()) {
            void *next = TSGlobals()->GetGlobalInventory();
            As<cIInventoryTokenSlot>(next)->RemoveTokensWithGuid(value);
        }
    }
    if (mStateHelper) As<cIInventoryTokenSlot>(mStateHelper)->RemoveTokensWithGuid(value);
    for (auto &entry : mMembers1)
        if (void *member = entry.second.Get()) As<cIInventoryTokenSlot>(member)->RemoveTokensWithGuid(value);
    for (auto &entry : mMembers2)
        if (void *member = entry.second.Get()) As<cIInventoryTokenSlot>(member)->RemoveTokensWithGuid(value);
    for (auto &entry : mMembers3)
        if (void *member = entry.second.Get()) As<cIInventoryTokenSlot>(member)->RemoveTokensWithGuid(value);
}

void *cTSNeighborhood::GetStringTable()
{
    if (mDelegate) return As<ifaces::cITSNeighborhood>(mDelegate)->GetStringTable();
    if (!mStringTable) {
        const uint32_t group = PersistGroup(PersistFace());
        RecordKey key = {kStringTableType, group, kStringTableInstance, 1};
        cIGZCOM *framework = GZCOM();
        Drop(mStringTable);
        framework->GetClassObject(kStringTableClass, kStringTableInterface, &mStringTable);
        auto *const strings = As<ifaces::cITSStringSet>(mStringTable);
        strings->SetKey(&key);
        strings->Load();
    }
    return mStringTable;
}

int32_t cTSNeighborhood::AdjustCounter(int32_t delta)
{
    if (mDelegate) return As<cINeighborhoodCounterLookup>(mDelegate)->AdjustCounter(delta);
    auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
    const RecordKey key = {kCounterRecordType, PersistGroup(PersistFace()), 0, 0};
    Held segmentHeld;
    persist->FindSegment(reinterpret_cast<const cGZPersistResourceKey *>(&key), kDbSegmentInterface, &segmentHeld.object);
    if (!segmentHeld.object) return 0;
    auto *const segment = As<ifaces::cIGZPersistDBSegment>(segmentHeld.object);
    int32_t value = 0;
    if (!segment->TestForRecord(reinterpret_cast<const cGZPersistResourceKey *>(&key))) {
        Held recordHeld;
        if (segment->CreateNewRecord(reinterpret_cast<const cGZPersistResourceKey *>(&key), &recordHeld.object)) {
            value = 1;
            Held writer;
            if (As<cIGZUnknown>(recordHeld.object)->QueryInterface(kWriterInterface, &writer.object))
                As<ifaces::cIGZOStream>(writer.object)->SetSint32(value);
            segment->CloseRecord(As<ifaces::cIGZPersistDBRecord>(recordHeld.object));
            segment->Flush();
        }
    } else {
        Held recordHeld;
        if (segment->OpenRecord(reinterpret_cast<const cGZPersistResourceKey *>(&key), &recordHeld.object, 3u)) {
            Held reader;
            Held writer;
            if (As<cIGZUnknown>(recordHeld.object)->QueryInterface(kReaderInterface, &reader.object))
                As<ifaces::cIGZIStream>(reader.object)->GetSint32(&value);
            if (delta) {
                value += delta;
                As<ifaces::cIGZPersistDBRecord>(recordHeld.object)->SeekAbsolute(0u);
                if (As<cIGZUnknown>(recordHeld.object)->QueryInterface(kWriterInterface, &writer.object))
                    As<ifaces::cIGZOStream>(writer.object)->SetSint32(value);
            }
            segment->CloseRecord(As<ifaces::cIGZPersistDBRecord>(recordHeld.object));
            segment->Flush();
            Drop(recordHeld.object);
        }
    }
    return value;
}

uint8_t cTSNeighborhood::LookupEntryText(int32_t entryId, void *out)
{
    if (mDelegate) return As<cINeighborhoodCounterLookup>(mDelegate)->LookupEntryText(entryId, out);
    if (mStateHelper) {
        Held table;
        table.object = GetStringTable();
        if (table.object) As<cIGZUnknown>(table.object)->AddRef();
        if (table.object) {
            void **first;
            void **last;
            auto *const helper = As<ifaces::cITSInventory>(mStateHelper);
            helper->TokensBegin(&first);
            helper->TokensEnd(&last);
            for (; first != last; ++first) {
                void *entry = *first;
                if (entry && As<ifaces::cITSInventoryToken>(entry)->GetGuid() == kEntryClassId) {
                    auto *const token = As<ifaces::cITSInventoryToken>(entry);
                    token->GetProperty(0);
                    const int16_t id = static_cast<int16_t>(token->GetProperty(1));
                    const int16_t text = static_cast<int16_t>(token->GetProperty(2));
                    if (id == entryId) return As<ifaces::cITSStringSet>(table.object)->GetStringInto(out, static_cast<int32_t>(text), -1);
                }
            }
        }
    }
    return 0;
}

uint8_t cTSNeighborhood::SaveLot(void *lot)
{
    if (!lot) return 0;
    auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
    auto *const lotInfo = As<ifaces::cITSLotInfo>(lot);
    const uint32_t instance = static_cast<uint32_t>(lotInfo->GetLotNumber());
    RecordKey key = {kLotRecordType, PersistGroup(PersistFace()), instance, 0};
    persist->DeleteResource(&key);
    lotInfo->AsPersistResource()->SetKey(&key);
    uint8_t saved = persist->SaveResource(lotInfo->AsPersistResource(), nullptr);
    if (saved) {
        const uint32_t group = PersistGroup(PersistFace());
        saved &= As<cILotInfoSaveText>(lot)->StoreNamesInResource(static_cast<uint32_t>(lotInfo->GetLotNumber()), group);
        if (saved) lotInfo->GetBaseLotInfo()->ClearFlags(0x20u);
    }
    return saved;
}

uint8_t cTSNeighborhood::SaveLots()
{
    if (!mLotsLoaded) return 1;
    auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
    ServiceBlockVector keys{};
    persist->ListKeys(&keys, PersistGroup(PersistFace()), kLotRecordType);
    uint8_t saved = 1;
    for (auto &entry : mLots) {
        void *lot = entry.second.Get();
        if (!lot) continue;
        auto *const lotInfo = As<ifaces::cITSLotInfo>(lot);
        if (As<ifaces::cITSBaseLotInfo>(lotInfo->GetBaseLotInfo())->HasFlags(0x20u)) saved &= SaveLot(lot);
        RecordKey scratch;
        const auto *lotKey = static_cast<const RecordKey *>(lotInfo->AsPersistResource()->GetKey(&scratch));
        auto *begin = static_cast<RecordKey *>(keys.mFirst);
        auto *end = static_cast<RecordKey *>(keys.mLast);
        auto *found = begin;
        while (found != end && std::memcmp(found, lotKey, sizeof(RecordKey)) != 0) ++found;
        if (found != end) {
            std::memmove(found, found + 1, reinterpret_cast<uint8_t *>(end) - reinterpret_cast<uint8_t *>(found + 1));
            keys.mLast = end - 1;
        }
    }
    for (auto *key = static_cast<RecordKey *>(keys.mFirst); key != static_cast<RecordKey *>(keys.mLast); ++key)
        persist->DeleteResource(key);
    keys.FreeBlock();
    return saved;
}

void cTSNeighborhood::ResetLots()
{
    mLotsLoaded = 0;
    auto *const resources = As<ifaces::PersistResourceManager>(ResourceManager());
    for (auto &entry : mLots) {
        void *lot = entry.second.Get();
        if (!lot) continue;
        RecordKey scratch;
        resources->ForgetResource(As<ifaces::cITSLotInfo>(lot)->AsPersistResource()->GetKey(&scratch));
    }
    mLots.clear();
    mTexts.clear();
    mNextLotNumber = 1;
}

ifaces::cITSInventory *cTSNeighborhood::GetFamilyInventory(uint32_t id)
{
    if (mDelegate) return As<ifaces::cITSNeighborhood>(mDelegate)->GetFamilyInventory(id);
    const int16_t key = static_cast<int16_t>(id);
    auto found = mMembers2.lower_bound(key);
    if (found == mMembers2.end() || key < found->first) {
        Held member;
        cIGZCOM *framework = GZCOM();
        Drop(member.object);
        framework->GetClassObject(kHelperClass, kHelperInterface, &member.object);
        mMembers2[key].Assign(member.object);
        if (member.object) {
            auto *const inv = As<ifaces::cITSInventory>(member.object);
            inv->SetOwner(2u, id);
            inv->SetOwnerGroup(PersistGroup(PersistFace()));
        }
    }
    return As<ifaces::cITSInventory>(mMembers2[key].Get());
}

ifaces::cITSInventory *cTSNeighborhood::GetSimInventory(uint32_t id)
{
    if (mDelegate) return As<ifaces::cITSNeighborhood>(mDelegate)->GetSimInventory(id);
    const int16_t key = static_cast<int16_t>(id);
    auto found = mMembers3.lower_bound(key);
    if (found == mMembers3.end() || key < found->first) {
        Held member;
        cIGZCOM *framework = GZCOM();
        Drop(member.object);
        framework->GetClassObject(kHelperClass, kHelperInterface, &member.object);
        mMembers3[key].Assign(member.object);
        if (member.object) {
            auto *const inv = As<ifaces::cITSInventory>(member.object);
            inv->SetOwner(3u, id);
            if (void *first = TSGlobals()->GetNeighborManager()) {
                if (ifaces::cITSNeighbor *second = As<ifaces::cITSNeighborManager>(first)->GetNeighbor(static_cast<int32_t>(key), 1u)) {
                    ifaces::NbrPersonData *third = second->GetPersonData();
                    ifaces::NbrOwnerInfo *fourth = third->GetOwnerInfo();
                    inv->SetOwnerGroup(fourth->GetValue());
                }
            }
        }
    }
    return As<ifaces::cITSInventory>(mMembers3[key].Get());
}

void cTSNeighborhood::RefreshLotFlags()
{
    auto *const checker = As<cIFamilyMemberSlot>(As<ifaces::cITSGameStateController>(GetGameStateController())->GetActiveFamily());
    if (!checker) return;
    auto *list = static_cast<void ***>(TSGlobals()->GetObjectTable()->GetPersonsVector());
    for (void **item = list[0]; item != list[1]; ++item) {
        auto *const obj = As<cIPersonDataSlots>(*item);
        const uint16_t value = obj->GetPersonData(0x20u, 1u);
        const uint8_t blocked = checker->HasMemberObject(*item);
        obj->SetPersonData(0x20u, static_cast<uint32_t>(blocked ? 0 : value), 1u);
    }
}

// ---- adapters (the RVA hooks; src/hook/tables/cTSNeighborhood.cpp) ----

using Adapters = cTSNeighborhoodAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *memory, void *) { return ::new (memory) Self; }

void __fastcall Adapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

// The scalar deleting destructor has no name to call without dispatch: the two steps by hand.
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}


bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

bool __fastcall Adapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

bool __fastcall Adapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}

uint8_t __fastcall Adapters::Initialize(Self *self, void *, void *owner)
{
    [[msvc::forceinline_calls]] return self->Self::Initialize(owner);
}

uint8_t __fastcall Adapters::Shutdown(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Shutdown();
}

uint8_t __fastcall Adapters::Save(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Save();
}

uint8_t __fastcall Adapters::GetFlag0(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetFlag0();
}

void __fastcall Adapters::SetFlag0(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::SetFlag0();
}

void __fastcall Adapters::SetDelegate(Self *self, void *, void *object)
{
    [[msvc::forceinline_calls]] self->Self::SetDelegate(object);
}

void __fastcall Adapters::SetSecondOwner(Self *self, void *, void *object)
{
    [[msvc::forceinline_calls]] self->Self::SetSecondOwner(object);
}



void __fastcall Adapters::ResetLots(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ResetLots();
}

uint8_t __fastcall Adapters::SaveLots(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::SaveLots();
}


uint8_t __fastcall Adapters::SaveLot(Self *self, void *, void *lot)
{
    [[msvc::forceinline_calls]] return self->Self::SaveLot(lot);
}


uint16_t __fastcall Adapters::GetCodeWord(Self *self, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return self->Self::GetCodeWord(index);
}

void __fastcall Adapters::SetCodeWord(Self *self, void *, int32_t index, uint16_t value)
{
    [[msvc::forceinline_calls]] self->Self::SetCodeWord(index, value);
}

void __fastcall Adapters::RefreshLotFlags(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::RefreshLotFlags();
}





uint32_t __fastcall Adapters::GetGlobalWord(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGlobalWord();
}

float __fastcall Adapters::GetGlobalFloatB(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGlobalFloatB();
}

float __fastcall Adapters::GetGlobalFloatA(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGlobalFloatA();
}


void * __fastcall Adapters::GetStateHelperOrDelegated(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetStateHelperOrDelegated();
}


ifaces::cITSInventory *__fastcall Adapters::GetFamilyInventory(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::GetFamilyInventory(id);
}

ifaces::cITSInventory *__fastcall Adapters::GetSimInventory(Self *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->Self::GetSimInventory(id);
}

void __fastcall Adapters::ClearMemberMap1(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ClearMemberMap1();
}

void __fastcall Adapters::ClearMemberMap2(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ClearMemberMap2();
}

void __fastcall Adapters::ClearMemberMap3(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::ClearMemberMap3();
}

void __fastcall Adapters::NotifyMembers(Self *self, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] self->Self::NotifyMembers(value);
}

void ** __fastcall Adapters::MemberMap1Begin(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap1Begin(out);
}

void ** __fastcall Adapters::MemberMap1End(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap1End(out);
}

void ** __fastcall Adapters::MemberMap2Begin(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap2Begin(out);
}

void ** __fastcall Adapters::MemberMap2End(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap2End(out);
}

void ** __fastcall Adapters::MemberMap3Begin(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap3Begin(out);
}

void ** __fastcall Adapters::MemberMap3End(Self *self, void *, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::MemberMap3End(out);
}

float __fastcall Adapters::GetTerrainCellSize(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetTerrainCellSize();
}

void __fastcall Adapters::SetSize(Self *self, void *, uint32_t width, uint32_t height)
{
    [[msvc::forceinline_calls]] self->Self::SetSize(width, height);
}

void * __fastcall Adapters::RewindLots(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::RewindLots();
}

void * __fastcall Adapters::NextLot(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::NextLot();
}


void * __fastcall Adapters::GetLot(Self *self, void *, int32_t number)
{
    [[msvc::forceinline_calls]] return self->Self::GetLot(number);
}

void * __fastcall Adapters::FindLotAt(Self *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->Self::FindLotAt(x, y);
}

void * __fastcall Adapters::FindLotOverlapping(Self *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->Self::FindLotOverlapping(rect);
}

void __fastcall Adapters::CollectLotsOverlapping(Self *self, void *, const int32_t *rect, LotRecordVector *out)
{
    [[msvc::forceinline_calls]] self->Self::CollectLotsOverlapping(rect, out);
}




const char * __fastcall Adapters::GetNameText(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetNameText();
}




uint8_t __fastcall Adapters::FormatNumber(Self *self, void *, cRZString *out, uint32_t value, void *numberService)
{
    [[msvc::forceinline_calls]] return self->Self::FormatNumber(out, value, numberService);
}

uint8_t __fastcall Adapters::FormatNumberOf(Self *self, void *, cRZString *out, void *object, void *numberService)
{
    [[msvc::forceinline_calls]] return self->Self::FormatNumberOf(out, object, numberService);
}

uint8_t __fastcall Adapters::GetFlagByte(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetFlagByte();
}

void * __fastcall Adapters::GetStringTable(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetStringTable();
}

int32_t __fastcall Adapters::AdjustCounter(Self *self, void *, int32_t delta)
{
    [[msvc::forceinline_calls]] return self->Self::AdjustCounter(delta);
}

uint8_t __fastcall Adapters::LookupEntryText(Self *self, void *, int32_t entryId, void *out)
{
    [[msvc::forceinline_calls]] return self->Self::LookupEntryText(entryId, out);
}

// The key by value: the hidden return pointer is the stack argument, returned in eax (as the thiscall slot).
cGZPersistResourceKey *__fastcall Adapters::GetKey(cIGZPersistResource *face, void *, cGZPersistResourceKey *out)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object-to-face adjustment
    [[msvc::forceinline_calls]] *out = static_cast<Self &>(*face).Self::GetKey();
    return out;
}



bool __fastcall Adapters::SetKey(cIGZPersistResource *face, void *, const cGZPersistResourceKey &key)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetKey(key);
}

bool __fastcall Adapters::SetInstance(cIGZPersistResource *face, void *, uint32_t instance)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetInstance(instance);
}
