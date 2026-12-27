#include "rz/RZMessageServer.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSBaseLotInfo.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "app/AppInit.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/TokenExpander.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/ServiceGetters.h"
#include "rz/cGZAllocatorService.h"

#include <cstring>
#include <new>
#include "ifaces/BconTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/TokenLanguageService.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPersistContext.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSSaveGameInfo.h"
#include "ifaces/cITSStringSet.h"
#include "gz/PadSlots.h"
#include "gz/cRZAutoRefCount.h"

namespace {

constexpr uint32_t kPersistInterface = 0x456b8f1d;      // the +0x10 face
constexpr uint32_t kSerializableInterface = 0xe4fda3d4; // the +0xc face
constexpr uint32_t kDescribeInterface = 0x51f85085;     // the +0x14 face

constexpr uint32_t kLotTypeDeferred = 9; // connections live in another lot info (slot 57)
constexpr uint32_t kLotTypeOwn = 8;      // connections live here

constexpr uint32_t kLotResourceKind = 0x49ff7d76;   // slot 26's third argument to the persist system's slot 36
constexpr uint32_t kLotResourceType = 0x53545223;   // the resource type of slot 31's key
constexpr uint32_t kStringSetClassId = 0xdb4cb0f9;  // the STR# resource class created by StoreNamesInResource
constexpr uint32_t kResourceInterface = 0xfb4cb0de; // the interface slot 31 asks the found resource for
constexpr float kUnknownElevation = -3.4028234663852886e38f; // -FLT_MAX (0xda1eb8): elevation not computed yet
constexpr uint32_t kExtraInfoKind = 0xb21be28b;      // the extra info object's class id and the first word of its key
constexpr uint32_t kExtraInfoInterface = 0xd21be2b7; // the interface slot 35 asks the finder and the framework for
constexpr uint32_t kExtraInfoFinderId = 0x5058ffb2;  // what the current lot object (cache 0x10cc2a8) is asked for (its slot 34)
constexpr uint32_t kLotSegmentHandleInterface = 0x3b2271bb; // wrapper returned by OpenSegment in CreateNewLotInfo
constexpr uint32_t kLotCopyFilterClassId = 0xedbf32a7;
constexpr uint32_t kLotCopyFilterInterface = 0xdbf32ca;
constexpr uint32_t kLotFileHolderClassId = 0xb54e37d;
constexpr uint32_t kLotFileHolderInterface = 0xeb54e473;
constexpr uint32_t kBaseLotInfoClassId = 0x6c589723;
constexpr uint32_t kBaseLotInfoInterface = 0x6c58971c;
constexpr uint32_t kRecordStreamInterface = 0x51b11bd;
constexpr uint32_t kSaveGameInfoClassId = 0xcdcbe0e3;
constexpr uint32_t kSaveGameInfoInterface = 0xcdcbe0dd;
// Internal developer debug strings (0xdccd40, 0xdccd58); localized player-facing UI text lives in .package STR# resources.
constexpr const char *kExtraInfoTitleFormat = "WeatherInfo for lot %s";
// DEVIATION(prose): 0xdccd58 a placeholder of our own
constexpr const char *kNoticeText = "Lot";
constexpr uint32_t kListingQuery = 0x6ced477c;       // what the common implementation is asked (slot 4, with an empty text)
constexpr uint32_t kValueChangedMessage = 0xeb425393; // the message slot 56 posts (slot 11 = 7, slot 16 = the id)

// Extra weather/lot info object attached to cTSLotInfo::mExtraInfo (class 0xb21be28b, iid 0xd21be2b7).
// It is cITSWeatherInfo (cTSWeatherInfo.h): the names below are that interface's.
class cITSLotExtraInfo : public padslots::PurePadAfter<cIGZUnknown, 10> {
public:
    virtual void SetName(const cIGZString *title) = 0;            // 13
    virtual void IsDirty() = 0;                         // 14
    virtual void SetDirty() = 0;                         // 15
    virtual void CopyFrom() = 0;                         // 16
    virtual uint32_t GetSeason() = 0;                // 17
    virtual void SetSeason(int32_t level, uint32_t unused) = 0;     // 18
    virtual uint32_t GetSeasonQuadrant() = 0;                // 19
    virtual void SetSeasonQuadrant() = 0;                         // 20
    virtual void GetSeasonDaysStandard() = 0;                         // 21
    virtual void SetSeasonDaysStandard(int32_t value, uint32_t unused) = 0; // 22
};

// Target passed to cIGZSelfDescribing::Describe (slot 16 receives the lot's base name string).
class cISelfDescribingTarget : public padslots::PurePadAfter<cIGZUnknown, 13> {
public:
    virtual void SetName(const void *name) = 0; // 16
};

// Wrapper returned by cITSPersistSystem::OpenSegment for iid 0x3b2271bb (slot 3 returns the underlying segment).
class cILotSegmentHandle : public cIGZUnknown {
public:
    virtual ifaces::cIGZPersistDBSegment *GetSegment() = 0; // 3
};

// Helper object (class 0xedbf32a7, iid 0xdbf32ca) created by CreateNewLotInfo to filter/map copied segment resources.
class cILotCopyFilter : public cIGZUnknown {
public:
    virtual void *GetResourceMapper(uint32_t unused) = 0;      // 3
    virtual void SetGroupRange(uint32_t from, uint32_t to) = 0; // 4
};

// Helper object (class 0xb54e37d, iid 0xeb54e473) that opens a lot package file for reading its base lot info record.
class cILotFileHolder : public padslots::PurePadAfter<cIGZUnknown, 3> {
public:
    virtual uint32_t Open(const cRZString *path, uint32_t mode) = 0; // 6
};

// Builds a new cTSBaseLotInfo (one made from the source lot info's base, or a default one) and returns its +8 face; null when
// the allocation fails. The source's base comes through its slot 4, asked only once the memory is there.
cITSBaseLotInfo *NewBase(const cTSLotInfo *source)
{
    cITSBaseLotInfo *base = source
        ? new (std::nothrow) cTSBaseLotInfo(static_cast<cITSBaseLotInfo *>(const_cast<cTSLotInfo *>(source)->GetBaseLotInfo()))
        : new (std::nothrow) cTSBaseLotInfo;
    return base;
}

} // namespace

cITSBaseLotInfo *cTSLotInfo::BaseInfo() const { return static_cast<cITSBaseLotInfo *>(mBase); }

void cTSLotInfo::MarkChanged() { BaseInfo()->MarkChanged(kChanged); }

// ---- construction and destruction ----

// 0x4c8a40 (called by the creator 0x4c9180): the compiler installs our five vtables after cRZUnknown's constructor; the texts
// are built by cRZString's (the game's string vtable, an empty string, a zero count).
cTSLotInfo::cTSLotInfo()
    : mOriginX(0), mOriginY(0), mElevation(-3.4028234663852886e38f), mLotNumber(-1), mRotation(0), mOwnerNeighborId(0), mKey{},
      mBase(nullptr), mExtraInfo(nullptr), mLotId(0), mUnidentifiedA0(0), mUnidentifiedA4(0), mUnidentifiedA8(0)
{
    mName.Construct();
    mDescription.Construct();
    new (&mConnections) LotInfoConnections();
    new (&mValues) LotInfoValueMap();
    cTSLotInfo::SetBaseLotInfo(NewBase(nullptr));
}

// 0x4c8800 (called by Clone 0x4c90b0)
cTSLotInfo::cTSLotInfo(const cTSLotInfo &other)
    : rz::cRZUnknown(), cITSLotInfo(), cIGZSerializable(), cIGZPersistResource(), cIGZSelfDescribing(), mOriginX(other.mOriginX),
      mOriginY(other.mOriginY), mElevation(other.mElevation), mLotNumber(other.mLotNumber), mRotation(0),
      mOwnerNeighborId(other.mOwnerNeighborId), mKey{}, mBase(nullptr), mExtraInfo(nullptr), mLotId(other.mLotId),
      mUnidentifiedA0(other.mUnidentifiedA0), mUnidentifiedA4(other.mUnidentifiedA4), mUnidentifiedA8(other.mUnidentifiedA8)
{
    mName.Construct();
    mDescription.Construct(other.mDescription, 0, 0xffffffffu);
    new (&mConnections) LotInfoConnections();
    new (&mValues) LotInfoValueMap();
    cTSLotInfo::SetBaseLotInfo(NewBase(&other));
}

// 0x4c8c30: the members in reverse order, then cRZUnknown's destructor (the compiler's).
cTSLotInfo::~cTSLotInfo()
{
    mValues.~LotInfoValueMap();
    mConnections.~LotInfoConnections();
    if (mExtraInfo) As<cIGZUnknown>(mExtraInfo)->Release();
    if (mBase) As<cIGZUnknown>(mBase)->Release();
    mDescription.Destruct();
    mName.Destruct();
}

// 0x4c9180
cITSLotInfo *cTSLotInfo::Create()
{
    return new (std::nothrow) cTSLotInfo;
}

// ---- cIGZUnknown ----

// 0x4ca090: the faces by interface id with the null test of a base-class conversion, counted through slot 1; the describe face
// counted with cRZUnknown's AddRef called directly; other ids go to cRZUnknown's answer (id 1).
bool cTSLotInfo::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kInterfaceId:
        *out = static_cast<cITSLotInfo *>(this);
        break;
    case kPersistInterface:
        *out = static_cast<cIGZPersistResource *>(this);
        break;
    case kDescribeInterface:
        *out = static_cast<cIGZSelfDescribing *>(this);
        rz::cRZUnknown::AddRef();
        return true;
    case kSerializableInterface:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

// folded 0x146a50 / 0x1f9aa0: cRZUnknown's (Release deletes through the destructor slot at a count of 1 or below).
uint32_t cTSLotInfo::AddRef()
{
    return rz::cRZUnknown::AddRef();
}

uint32_t cTSLotInfo::Release()
{
    return rz::cRZUnknown::Release();
}

// ---- the cITSLotInfo face ----

// folded 0x4656a0
void cTSLotInfo::SetBaseLotInfo(void *face)
{
    void *old = mBase;
    if (face == old) return;
    if (face) As<cIGZUnknown>(face)->AddRef();
    mBase = face;
    if (old) As<cIGZUnknown>(old)->Release();
}

void *cTSLotInfo::GetBaseLotInfo() { return mBase; }

cITSLotInfo *cTSLotInfo::Clone()
{
    return new (std::nothrow) cTSLotInfo(*this);
}

void cTSLotInfo::SetName(void *text)
{
    As<cIGZString>(&mName)->Copy(*static_cast<const cIGZString *>(text));
    MarkChanged();
}

void cTSLotInfo::SetNameText(const char *text)
{
    As<cIGZString>(&mName)->FromChar(text, uint32_t(std::strlen(text)));
    MarkChanged();
}

cRZString *cTSLotInfo::GetName() { return &mName; }

void cTSLotInfo::SetOrigin(int32_t x, int32_t y)
{
    mOriginX = x;
    mOriginY = y;
    MarkChanged();
}

// folded 0x4c9530
void cTSLotInfo::GetOrigin(int32_t *x, int32_t *y)
{
    *x = mOriginX;
    *y = mOriginY;
}

void cTSLotInfo::GetSize(int32_t *width, int32_t *depth)
{
    cITSBaseLotInfo *const base = BaseInfo();
    base->GetSize(width, depth);
    const uint32_t baseRotation = base->GetRotation(); // the whole register is subtracted
    if ((uint32_t(mRotation) - baseRotation) & 1) {
        const int32_t swap = *width;
        *width = *depth;
        *depth = swap;
    }
}

void cTSLotInfo::GetBounds(int32_t *rect)
{
    int32_t width, depth;
    GetSize(&width, &depth);
    rect[0] = mOriginX;
    rect[1] = mOriginY;
    rect[2] = mOriginX + width;
    rect[3] = mOriginY + depth;
}

// Shared walk of slots 13 / 14: side i (0..3) of the base, turned by the relative rotation.
template <class Adjust> void cTSLotInfo::AdjustBySides(int32_t *rect, Adjust adjust)
{
    GetBounds(rect);
    const uint32_t turn = GetRelativeRotation();
    cITSBaseLotInfo *const base = BaseInfo();
    for (int32_t side = 0; side < 4; ++side) {
        if (base->HasRoadOnSide(static_cast<uint32_t>(side))) adjust(rect, (side + turn) & 3);
    }
}

void cTSLotInfo::GetInnerBounds(int32_t *rect)
{
    AdjustBySides(rect, [](int32_t *r, uint32_t which) {
        switch (which) {
        case 0: r[0] += 1; break;
        case 1: r[3] -= 1; break;
        case 2: r[2] -= 1; break;
        case 3: r[1] += 1; break;
        }
    });
}

void cTSLotInfo::GetEdgeStrip(int32_t *rect)
{
    AdjustBySides(rect, [](int32_t *r, uint32_t which) {
        switch (which) {
        case 0: r[2] = r[0] + 1; break;
        case 1: r[1] = r[3] - 1; break;
        case 2: r[0] = r[2] - 1; break;
        case 3: r[3] = r[1] + 1; break;
        }
    });
}

void cTSLotInfo::SetElevation(float value)
{
    mElevation = value;
    MarkChanged();
}

float cTSLotInfo::GetElevation()
{
    if (mElevation == kUnknownElevation) {
        ifaces::cITSGlobals *const singleton = As<ifaces::cITSGlobals>(TSGlobals());
        ifaces::cITSNHoodTerrain *const terrain = singleton->GetNeighborhoodTerrain();
        if (terrain) {
            int32_t rect[4];
            GetBounds(rect);
            float height, other;
            terrain->GetHeightRange(reinterpret_cast<uint32_t *>(rect), &height, &other);
            mElevation = height;
        }
    }
    return mElevation;
}

void cTSLotInfo::SetLotNumber(int32_t value)
{
    mLotNumber = value;
    MarkChanged();
}

int32_t cTSLotInfo::GetLotNumber() { return mLotNumber; }

void *cTSLotInfo::GetBaseName() { return BaseInfo()->GetName(); }

void *cTSLotInfo::GetEffectiveBaseName()
{
    if (GetLotType() == kLotTypeDeferred) {
        cITSLotInfo *other = GetDeferredLotInfo();
        if (other) return other->GetBaseName();
    }
    return GetBaseName();
}

void cTSLotInfo::SetRotation(uint8_t value)
{
    mRotation = value;
    MarkChanged();
}

uint8_t cTSLotInfo::GetRotation() { return mRotation; }

uint8_t cTSLotInfo::GetRelativeRotation()
{
    const uint8_t baseRotation = static_cast<uint8_t>(BaseInfo()->GetRotation());
    return uint8_t(mRotation - baseRotation) & 3;
}

cIGZSerializable *cTSLotInfo::AsSerializable() { return static_cast<cIGZSerializable *>(this); }

cIGZPersistResource *cTSLotInfo::AsPersistResource() { return static_cast<cIGZPersistResource *>(this); }

void cTSLotInfo::SetDescription(void *text)
{
    As<cIGZString>(&mDescription)->Copy(*static_cast<const cIGZString *>(text));
    MarkChanged();
}

cRZString *cTSLotInfo::GetDescription() { return &mDescription; }

uint32_t cTSLotInfo::GetLotType() { return BaseInfo()->GetLotType(); }

int32_t cTSLotInfo::GetUnidentified4C() { return mOwnerNeighborId; }

void cTSLotInfo::SetUnidentified4C(int32_t value)
{
    if (mOwnerNeighborId == value) return;
    mOwnerNeighborId = value;
    MarkChanged();
}

int32_t cTSLotInfo::GetLotId() { return mLotId; }

void cTSLotInfo::SetLotId(int32_t value)
{
    if (mLotId == value) return;
    mLotId = value;
    MarkChanged();
}

// The type test the connection slots start with: the deferred-to lot info for type 9 (null when there is none or the type is
// neither), or this lot's own list for type 8 (own = true).
cITSLotInfo *cTSLotInfo::DeferredFor(bool &own)
{
    own = false;
    cITSBaseLotInfo *const base = static_cast<cITSBaseLotInfo *>(GetBaseLotInfo());
    if (base->GetLotType() == kLotTypeDeferred) return GetDeferredLotInfo();
    own = base->GetLotType() == kLotTypeOwn;
    return nullptr;
}

uint8_t cTSLotInfo::AddConnection(int32_t a, int32_t b)
{
    bool own;
    cITSLotInfo *other = DeferredFor(own);
    if (other) return other->AddConnection(a, b);
    if (!own) return 0;
    mConnections.push_back(LotInfoConnection{a, b, 0, 0});
    BaseInfo()->MarkChanged(kChanged);
    return 1;
}

template <class Forward, class Match>
uint8_t cTSLotInfo::RemoveConnection(int32_t value, Forward forward, Match match)
{
    bool own;
    cITSLotInfo *other = DeferredFor(own);
    if (other) return forward(other, value);
    if (!own) return 0;
    for (auto it = mConnections.begin(); it != mConnections.end(); ++it) {
        if (match(*it, value)) {
            mConnections.erase(it);
            BaseInfo()->MarkChanged(kChanged);
            return 1;
        }
    }
    return 0;
}

template <class Forward, class Get> int32_t cTSLotInfo::ConnectionWord(int32_t index, Forward forward, Get get)
{
    bool own;
    cITSLotInfo *other = DeferredFor(own);
    if (other) return forward(other, index);
    if (!own) return 0;
    return get(mConnections.data()[index]);
}

template <class Forward, class Set>
uint8_t cTSLotInfo::SetConnectionWord(int16_t key, int16_t value, Forward forward, Set set)
{
    bool own;
    cITSLotInfo *other = DeferredFor(own);
    if (other) return forward(other, key, value);
    if (!own) return 0;
    for (size_t i = 0; i < mConnections.size(); ++i) {
        if (mConnections[i].mFamilyId == int32_t(key)) {
            set(mConnections[i], int32_t(value));
            BaseInfo()->MarkChanged(kChanged);
            return 1;
        }
    }
    return 0;
}

uint8_t cTSLotInfo::RemoveConnectionBySecond(int32_t value)
{
    return RemoveConnection(
        value, [](cITSLotInfo *other, int32_t v) { return other->RemoveConnectionBySecond(v); },
        [](const LotInfoConnection &c, int32_t v) { return c.mFamilyId == v; });
}

uint8_t cTSLotInfo::RemoveConnectionByFirst(int32_t value)
{
    return RemoveConnection(
        value, [](cITSLotInfo *other, int32_t v) { return other->RemoveConnectionByFirst(v); },
        [](const LotInfoConnection &c, int32_t v) { return c.mApartmentLot == v; });
}

int32_t cTSLotInfo::GetConnectionCount()
{
    bool own;
    cITSLotInfo *other = DeferredFor(own);
    if (other) return other->GetConnectionCount();
    if (!own) return 0;
    return int32_t(mConnections.size());
}

int32_t cTSLotInfo::GetConnectionUnidentified0(int32_t index)
{
    return ConnectionWord(
        index, [](cITSLotInfo *other, int32_t i) { return other->GetConnectionUnidentified0(i); },
        [](const LotInfoConnection &c) { return c.mApartmentLot; });
}
int32_t cTSLotInfo::GetConnectionUnidentified1(int32_t index)
{
    return ConnectionWord(
        index, [](cITSLotInfo *other, int32_t i) { return other->GetConnectionUnidentified1(i); },
        [](const LotInfoConnection &c) { return c.mFamilyId; });
}
int32_t cTSLotInfo::GetConnectionUnidentified2(int32_t index)
{
    return ConnectionWord(
        index, [](cITSLotInfo *other, int32_t i) { return other->GetConnectionUnidentified2(i); },
        [](const LotInfoConnection &c) { return c.mControlRoom; });
}
int32_t cTSLotInfo::GetConnectionUnidentified3(int32_t index)
{
    return ConnectionWord(
        index, [](cITSLotInfo *other, int32_t i) { return other->GetConnectionUnidentified3(i); },
        [](const LotInfoConnection &c) { return c.mRoommateId; });
}

uint8_t cTSLotInfo::GetCappedBaseByte()
{
    const uint8_t value = BaseInfo()->GetApartmentCount();
    if (GetConnectionCount() > 0 && int8_t(value) > 4) return 4;
    return value;
}

void cTSLotInfo::SetBaseApartmentCount(uint8_t value)
{
    BaseInfo()->SetApartmentCount(value);
}
uint32_t cTSLotInfo::GetBaseRentHigh()
{
    return BaseInfo()->GetRentHigh();
}
void cTSLotInfo::SetBaseRentHigh(uint32_t value)
{
    BaseInfo()->SetRentHigh(value);
}
uint32_t cTSLotInfo::GetBaseRentLow() { return BaseInfo()->GetRentLow(); }
void cTSLotInfo::SetBaseRentLow(uint32_t value)
{
    BaseInfo()->SetRentLow(value);
}

uint8_t cTSLotInfo::SetConnectionUnidentified2(int16_t key, int16_t value)
{
    return SetConnectionWord(
        key, value, [](cITSLotInfo *other, int16_t k, int16_t v) { return other->SetConnectionUnidentified2(k, v); },
        [](LotInfoConnection &c, int32_t v) { c.mControlRoom = v; });
}

uint8_t cTSLotInfo::SetConnectionUnidentified3(int16_t key, int16_t value)
{
    return SetConnectionWord(
        key, value, [](cITSLotInfo *other, int16_t k, int16_t v) { return other->SetConnectionUnidentified3(k, v); },
        [](LotInfoConnection &c, int32_t v) { c.mRoommateId = v; });
}

uint32_t cTSLotInfo::GetMappedValue(int16_t id)
{
    if (id == 0) return 100;
    const auto it = mValues.find(id);
    if (it == mValues.end()) return 100;
    return uint16_t(it->second);
}

// 0x4cb630: the map's operator[] (0x485ec0 in the game), then a standard message (RZMalloc 0x1c03b7, constructor 0x1c033d;
// counted while it is used) posted to the cached message server.
void cTSLotInfo::SetMappedValue(int16_t id, int16_t value)
{
    mValues[id] = value;
    gscmsg::MessageRef message;
    message.SetId(kValueChangedMessage);
    auto *const standard = As<cIGZMessage2Standard>(message.mMessage);
    standard->SetData1(7);
    standard->SetData2(static_cast<uint32_t>(int32_t(id)));
    As<cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(standard, false);
}

cITSLotInfo *cTSLotInfo::GetDeferredLotInfo()
{
    ifaces::cITSGlobals *const singleton = As<ifaces::cITSGlobals>(TSGlobals());
    ifaces::cITSNeighborhood *const lots = singleton->GetNeighborhood();
    if (!lots) return nullptr;
    return reinterpret_cast<cITSLotInfo *>(lots->GetLot(mLotId));
}

uint8_t cTSLotInfo::HasLotResources()
{
    void *persist = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    ServiceBlockVector found = {};
    void *name = GetName();
    // cITSPersistSystem slot 11 takes one argument (ret 4) and slot 36 three (ret 0xc); the original pushes
    // slot 36's last argument before the slot 11 call, so the stack only balances with these arities.
    const uint32_t id = As<ifaces::cITSPersistSystem>(persist)->GetGroupIdForPath(name);
    const bool any = As<ifaces::cITSPersistSystem>(persist)->ListKeys(&found, id, kLotResourceKind) != 0;
    if (found.mFirst) FreeThroughAllocatorService(found.mFirst, 0);
    return any;
}

uint8_t cTSLotInfo::QueryLotResource(uint32_t instance, uint32_t group, uint32_t interfaceId, void **out)
{
    void *persist = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    void *resource = nullptr;
    uint32_t key[4] = {kLotResourceType, group, instance | 0x8000, 0};
    uint8_t answer = 0;
    if (As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const ::Key16 *>(key), kResourceInterface, &resource, 0, 0))
        answer = As<cIGZUnknown>(resource)->QueryInterface(interfaceId, out);
    if (resource) As<cIGZUnknown>(resource)->Release();
    return answer;
}

namespace {
// Finds the lot resource {0x53545223, group, instance | 0x8000, 0} (slots 30 / 31); the found object, or null.
uint8_t FindLotResource(uint32_t instance, uint32_t group, void **resource)
{
    void *persist = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    uint32_t key[4] = {kLotResourceType, group, instance | 0x8000, 0};
    return As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const ::Key16 *>(key), kResourceInterface, resource, 0, 0);
}

// A copy of the text the resource's slot 6 hands out for the index (length through slot 7, then the characters through
// slot 6 of the text).
void CopyResourceText(cRZString &copy, void *resource, uint32_t index)
{
    auto *const text = As<cIGZString>(As<ifaces::cITSStringSet>(resource)->GetString(index, 0xffffffffu));
    const uint32_t length = text->Strlen();
    const char *data = text->Data();
    copy.Construct();
    copy.mString.assign(data, length);
}
} // namespace

uint8_t cTSLotInfo::LoadNamesFromResource(uint32_t instance, uint32_t group)
{
    uint8_t loaded = 0;
    void *resource = nullptr;
    if (FindLotResource(instance, group, &resource)) {
        cRZString name, description;
        CopyResourceText(name, resource, 1);
        CopyResourceText(description, resource, 2);
        cITSBaseLotInfo *const base = BaseInfo();
        if (name.Strlen()) base->SetName(*As<cIGZString>(&name));
        if (description.Strlen()) base->SetDescription(*As<cIGZString>(&description));
        loaded = 1;
    }
    if (resource) As<cIGZUnknown>(resource)->Release();
    return loaded;
}

uint8_t cTSLotInfo::StoreNamesInResource(uint32_t instance, uint32_t group)
{
    cITSBaseLotInfo *const base = BaseInfo();
    void *name = base->GetName();
    void *description = base->GetDescription();
    void *persist = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    void *resource = nullptr;
    uint32_t key[4] = {kLotResourceType, group, instance | 0x8000, 0};
    if (!As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const ::Key16 *>(key), kResourceInterface, &resource, 0, 0)) {
        cIGZCOM *framework = GZCOM();
        if (resource) {
            void *old = resource;
            resource = nullptr;
            As<cIGZUnknown>(old)->Release();
        }
        framework->GetClassObject(kStringSetClassId, kResourceInterface, &resource);
        As<ifaces::cITSStringSet>(resource)->GetPersistResource()->SetKey(key);
    }
    auto *const stringSet = As<ifaces::cITSStringSet>(resource);
    stringSet->SetString(name, 1, -1);
    stringSet->SetString(description, 2, -1);
    auto *const languages = As<ifaces::TokenLanguageService>(tokens::GetSecondLanguageService());
    if (languages->GetLanguageId() != 1) {
        stringSet->SetString(name, 1, 0);
        stringSet->SetString(description, 2, 0);
    }
    const uint8_t stored = stringSet->Commit() == 0;
    if (resource) stringSet->Release();
    return stored;
}

uint8_t cTSLotInfo::GetOrCreateExtraInfo(void **out, uint8_t create)
{
    void **slot = &mExtraInfo;
    ifaces::cITSPersistContext *finder = nullptr; // counted, the object that finds / stores the extra info
    bool built = false;
    uint32_t key[4] = {0, 0, 0, 0};
    uint8_t result;
    bool have = *slot != nullptr;
    if (!have) {
        void *persist = CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
        void *lotName = GetName();
        const uint32_t resolved = As<ifaces::cITSPersistSystem>(persist)->GetGroupIdForPath(lotName);
        key[0] = kExtraInfoKind;
        key[1] = resolved;
        key[2] = 1;
        key[3] = 2;
        void *current = GetGameStateController();
        if (current) As<cIGZUnknown>(current)->AddRef();
        if (current) {
            finder = As<ifaces::cITSGameStateController>(current)->GetPersistContext(kExtraInfoFinderId);
            if (finder) {
                As<cIGZUnknown>(finder)->AddRef();
                if (*slot) {
                    void *old = *slot;
                    *slot = nullptr;
                    As<cIGZUnknown>(old)->Release();
                }
                finder->GetResource(key, kExtraInfoInterface, slot);
                if (*slot) {
                    have = true;
                } else if (create) {
                    cIGZCOM *framework = GZCOM();
                    if (*slot) {
                        void *old = *slot;
                        *slot = nullptr;
                        As<cIGZUnknown>(old)->Release();
                    }
                    framework->GetClassObject(kExtraInfoKind, kExtraInfoInterface, slot);
                    if (*slot) {
                        cRZString title;
                        title.Construct();
                        auto *const name = As<cIGZString>(GetBaseName());
                        title.Sprintf(kExtraInfoTitleFormat, name->ToChar());
                        As<cITSLotExtraInfo>(*slot)->SetName(As<cIGZString>(&title));
                        built = true;
                        have = true;
                    }
                }
            }
        }
        if (current) As<cIGZUnknown>(current)->Release();
    }
    if (!have) {
        result = 0;
    } else {
        auto *const info = As<cITSLotExtraInfo>(*slot);
        int32_t level = 1;
        const uint32_t configured = info->GetSeasonQuadrant();
        GetNeighborhoodInfoSlotValue(configured, &level);
        info->SetSeason(level, 0);
        if (built) {
            if (info->GetSeason() == 1) {
                info->SetSeasonDaysStandard(1, 0);
            } else {
                int16_t value = 5;
                const uint32_t fetched = info->GetSeason();
                LookupLotWeatherConstant(static_cast<int32_t>(fetched), &value);
                info->SetSeasonDaysStandard(value, 0);
            }
            As<ifaces::cIGZPersistResource>(info)->SetKey(key);
            finder->AddResource(*slot, 0, 0, static_cast<uint32_t>(-1));
        }
        *out = *slot;
        As<cIGZUnknown>(*slot)->AddRef();
        result = 1;
    }
    if (finder) finder->Release();
    return result;
}

uint8_t cTSLotInfo::CreateNewLotInfo(void **out, const cIGZString *flag)
{
    auto *const app = As<ifaces::cITSGlobals>(TSGlobals());
    auto *const persist = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    app->GetLotCatalog();
    ifaces::cITSNeighborhood *const lots = app->GetNeighborhood();
    ifaces::cITSGameStateController *const current = app->GetGameStateController();
    if (!lots || !current) return 0;
    cIGZCOM *framework = GZCOM();
    framework->GetClassObject(cTSLotInfo::kClassId, kInterfaceId, out);
    auto *const newLot = static_cast<cITSLotInfo *>(*out);
    const uint32_t nameKey = persist->GetGroupIdForPath(GetName());

    cRZString heading, notice, listing;
    heading.Construct();
    notice.Construct();
    notice.mString.assign(kNoticeText);
    const uint32_t kind = static_cast<uint32_t>(lots->NextFreeLotNumber());
    ifaces::cITSNeighborhoodInfo *const zone = current->GetNeighborhoodInfo();
    lots->FormatNumber(&heading, kind, zone);
    newLot->SetLotNumber(static_cast<int32_t>(kind));
    newLot->SetName(&heading);
    listing.Construct();
    appinit::GetAppOptionText(kListingQuery, &listing, 1, 0, 0xffffffffu);

    void *foundRaw = nullptr;
    persist->OpenSegment(kLotSegmentHandleInterface, &foundRaw, 1u, &listing, &heading, 1u, 1u);
    auto *const found = As<cILotSegmentHandle>(foundRaw);
    ServiceRefVector shown = {};
    ifaces::cIGZPersistDBSegment *const first = found->GetSegment();
    if (first) first->AddRef();
    shown.PushBack(first);
    if (first) first->Release();
    persist->FlushRollbackSegments(static_cast<void *const *>(static_cast<const void *>(&shown)));
    const uint32_t lotId = persist->GetGroupIdForPath(&heading);
    ifaces::cIGZPersistDBSegment *const record = found->GetSegment();
    uint8_t result = 0;
    bool failed = false;
    if (record) {
        TSGlobals();
        auto *const scan = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
        ServiceBlockVector blocks = {};
        record->GetResourceKeyList(&blocks, nullptr);
        constexpr uint32_t kKeyBytes = sizeof(::cGZPersistResourceKey);
        const uint32_t count =
            static_cast<uint32_t>((static_cast<char *>(blocks.mLast) - static_cast<char *>(blocks.mFirst)) / kKeyBytes);
        for (uint32_t i = 0; i < count; ++i) {
            record->DeleteRecord(
                reinterpret_cast<const ::cGZPersistResourceKey *>(static_cast<char *>(blocks.mFirst) + i * kKeyBytes));
        }
        void *listRaw = nullptr;
        framework = GZCOM();
        if (!framework->GetClassObject(kLotCopyFilterClassId, kLotCopyFilterInterface, &listRaw)) {
            if (listRaw) As<cIGZUnknown>(listRaw)->Release();
            blocks.FreeBlock();
            failed = true;
        } else {
            auto *const list = As<cILotCopyFilter>(listRaw);
            list->SetGroupRange(nameKey, lotId);
            scan->LockSystem();
            ServiceRefVector others = {};
            scan->GetSegmentsForGroup(nameKey, &others);
            for (void **it = others.mFirst, **end = others.mLast; it != end; ++it) {
                void *const mapper = list->GetResourceMapper(0u);
                scan->CopySegmentResources(record, *it, mapper, nullptr);
            }
            scan->UnlockSystem();
            others.ReleaseAndFree();
            list->Release();
            blocks.FreeBlock();
        }
    }
    if (!failed) {
        persist->CommitSegmentsWithBackup(&shown, 1u);
        void *holderRaw = nullptr;   // the object that reads the lot's file
        void *settingsRaw = nullptr; // the object the new lot info gets attached
        framework = GZCOM();
        if (framework->GetClassObject(kLotFileHolderClassId, kLotFileHolderInterface, &holderRaw) &&
            As<cILotFileHolder>(holderRaw)->Open(&heading, 0u) == 0) {
            void *loaded = nullptr;
            if (persist->OpenRecordFromFileRef(holderRaw, kBaseLotInfoClassId, 0u, kRecordStreamInterface, &loaded, nullptr)) {
                framework = GZCOM();
                if (framework->GetClassObject(kBaseLotInfoClassId, kBaseLotInfoInterface, &settingsRaw)) {
                    cIGZSerializable *const target = As<cITSBaseLotInfo>(settingsRaw)->AsSerializable();
                    target->Read(As<ifaces::cIGZIStream>(loaded));
                }
            }
            if (loaded) As<cIGZUnknown>(loaded)->Release();
        }
        int32_t x = 0, y = 0;
        GetOrigin(&x, &y);
        newLot->SetOrigin(x, y);
        newLot->SetRotation(GetRotation());
        newLot->SetBaseLotInfo(settingsRaw);
        auto *const settings = As<cITSBaseLotInfo>(settingsRaw);
        settings->ClearFlags(1u);
        settings->SetName(*flag);
        settings->SetDescription(*As<cIGZString>(&notice));
        cITSBaseLotInfo *const owner = BaseInfo();
        settings->SetRotation(static_cast<uint8_t>(owner->GetRotation()));
        settings->MarkChanged(0x10u);
        void *extraRaw = nullptr;
        framework = GZCOM();
        framework->GetClassObject(kSaveGameInfoClassId, kSaveGameInfoInterface, &extraRaw);
        if (extraRaw) {
            auto *const extra = As<ifaces::cITSSaveGameInfo>(extraRaw);
            extra->Fill();
            extra->Save(lotId, 1u);
        }
        lots->AddLot(reinterpret_cast<ifaces::cITSLotInfo *>(newLot));
        result = 1;
        if (extraRaw) As<cIGZUnknown>(extraRaw)->Release();
        if (settingsRaw) As<cIGZUnknown>(settingsRaw)->Release();
        if (holderRaw) As<cIGZUnknown>(holderRaw)->Release();
    }
    shown.ReleaseAndFree();
    if (found) found->Release();
    return result;
}

// ---- the cIGZSerializable face ----

uint32_t cTSLotInfo::GetGZCLSID() { return kClassId; }

bool cTSLotInfo::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint16(kVersion);
    cIGZSerializable *const baseRecord = BaseInfo()->AsSerializable();
    baseRecord->Write(stream);
    stream->SetUint32(uint32_t(mOriginX));
    stream->SetUint32(uint32_t(mOriginY));
    stream->SetFloat32(mElevation);
    stream->SetSint32(mLotNumber);
    stream->SetUint8(mRotation);
    stream->SetGZStr(&mDescription);
    stream->SetUint8(0);
    stream->SetSint32(mOwnerNeighborId);
    stream->SetSint32(mLotId);
    stream->SetSint8(static_cast<int8_t>(mUnidentifiedA0));
    stream->SetSint32(mUnidentifiedA4);
    stream->SetSint32(mUnidentifiedA8);
    const int32_t count = int32_t(mConnections.size());
    stream->SetSint32(count);
    for (int32_t i = 0; i < count; ++i) {
        const LotInfoConnection &c = mConnections[i];
        stream->SetSint32(c.mApartmentLot);
        stream->SetSint32(c.mFamilyId);
        stream->SetSint32(c.mControlRoom);
        stream->SetSint32(c.mRoommateId);
    }
    stream->SetSint32(int32_t(mValues.size()));
    for (const auto &entry : mValues) {
        stream->SetSint16(entry.first);
        stream->SetSint16(entry.second);
    }
    return true;
}

bool cTSLotInfo::Read(ifaces::cIGZIStream *stream)
{
    uint16_t version = 0;
    bool result = true; // the base record's answer when it is read (its byte as it is: declared bool, not normalised)
    stream->GetUint16(&version);
    if (version > 6) {
        cIGZSerializable *const baseRecord = BaseInfo()->AsSerializable();
        result = baseRecord->Read(stream);
        if (!result) return false;
        if (version < 10) {
            // Old records carried the base's name here.
            cRZString name;
            name.Construct();
            stream->GetGZStr(&name);
            BaseInfo()->SetName(*As<cIGZString>(&name));
        }
        stream->GetUint32(reinterpret_cast<uint32_t *>(&mOriginX));
        stream->GetUint32(reinterpret_cast<uint32_t *>(&mOriginY));
        stream->GetFloat32(&mElevation);
        if (version < 0xc) {
            uint32_t word = 0;
            stream->GetUint32(&word);
            BaseInfo()->MarkChanged(word);
        }
        stream->GetSint32(&mLotNumber);
        if (version < 8)
            mRotation = static_cast<uint8_t>(BaseInfo()->GetRotation());
        else
            stream->GetUint8(&mRotation);
        if (version < 0xb)
            mDescription.mString.clear();
        else
            stream->GetGZStr(&mDescription);
    }
    if (version > 0xc) {
        uint8_t unused = 0;
        stream->GetUint8(&unused);
    }
    if (version > 0xd) stream->GetSint32(&mOwnerNeighborId);
    if (version > 0xe) {
        mConnections.clear();
        stream->GetSint32(&mLotId);
        if (version > 0xf) {
            stream->GetSint8(&mUnidentifiedA0);
            stream->GetSint32(&mUnidentifiedA4);
            stream->GetSint32(&mUnidentifiedA8);
        }
        int32_t count = 0;
        stream->GetSint32(&count);
        int32_t read = 0;
        for (; read < count; ++read) {
            LotInfoConnection c{};
            stream->GetSint32(&c.mApartmentLot);
            stream->GetSint32(&c.mFamilyId);
            if (version < 0x10) c.mControlRoom = 0;
            else stream->GetSint32(&c.mControlRoom);
            if (version < 0x11) c.mRoommateId = 0;
            else stream->GetSint32(&c.mRoommateId);
            mConnections.push_back(c);
        }
        if (version > 0x11) {
            mValues.clear();
            int32_t entries = 0;
            stream->GetSint32(&entries);
            // ORIGINAL-BUG (0x4ca2a0): the original reads the id into its stream argument's stack slot and the value
            // into the connection count register, keeping both across entries so a failed read carries over the previous
            // value. Here id starts at 0 rather than mimicking per-run stack pointer bits.
            int16_t id = 0;
            int16_t value = int16_t(read);
            for (int32_t i = 0; i < entries; ++i) {
                stream->GetSint16(&id);
                stream->GetSint16(&value);
                mValues[id] = value;
            }
        }
    }
    return result;
}

// ---- the cIGZPersistResource face ----

cGZPersistResourceKey cTSLotInfo::GetKey() { return mKey; }

bool cTSLotInfo::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSLotInfo::GetType() { return mKey.type; }
uint32_t cTSLotInfo::GetGroup() { return mKey.group; }
uint32_t cTSLotInfo::GetInstance() { return mKey.instance; }

bool cTSLotInfo::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSLotInfo::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSLotInfo::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSLotInfo::GetRefCount() { return rz::cRZUnknown::RefCount(); }

// ---- the cIGZSelfDescribing face ----

bool cTSLotInfo::Describe(void *target)
{
    As<cISelfDescribingTarget>(target)->SetName(GetBaseName());
    return true;
}

bool cTSLotInfo::DescribeMore(void *) { return false; }

// ---- adapters (the RVA hooks) ----

using Adapters = cTSLotInfoAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *memory, void *) { return ::new (memory) Self; }

Adapters::Self *__fastcall Adapters::CopyConstruct(Self *memory, void *, const Self *other) { return ::new (memory) Self(*other); }

void __fastcall Adapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

// 0x4c8ee0: the destructor and, with bit 0, the sized delete (the compiler's scalar deleting destructor, by hand).
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

// The +8 face's slots.
cITSLotInfo *__fastcall Adapters::Clone(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Clone();
}

void __fastcall Adapters::SetName(cITSLotInfo *face, void *, void *text)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetName(text);
}

void __fastcall Adapters::SetNameText(cITSLotInfo *face, void *, const char *text)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetNameText(text);
}

void __fastcall Adapters::SetOrigin(cITSLotInfo *face, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetOrigin(x, y);
}

void __fastcall Adapters::GetSize(cITSLotInfo *face, void *, int32_t *width, int32_t *depth)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetSize(width, depth);
}

void __fastcall Adapters::GetBounds(cITSLotInfo *face, void *, int32_t *rect)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetBounds(rect);
}

void __fastcall Adapters::GetInnerBounds(cITSLotInfo *face, void *, int32_t *rect)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetInnerBounds(rect);
}

void __fastcall Adapters::GetEdgeStrip(cITSLotInfo *face, void *, int32_t *rect)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetEdgeStrip(rect);
}

void __fastcall Adapters::SetElevation(cITSLotInfo *face, void *, float value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetElevation(value);
}

float __fastcall Adapters::GetElevation(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetElevation();
}

void __fastcall Adapters::SetLotNumber(cITSLotInfo *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetLotNumber(value);
}

void *__fastcall Adapters::GetBaseName(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetBaseName();
}

void *__fastcall Adapters::GetEffectiveBaseName(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetEffectiveBaseName();
}

void __fastcall Adapters::SetRotation(cITSLotInfo *face, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRotation(value);
}

uint8_t __fastcall Adapters::GetRotation(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRotation();
}

uint8_t __fastcall Adapters::GetRelativeRotation(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRelativeRotation();
}

uint8_t __fastcall Adapters::HasLotResources(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::HasLotResources();
}

void __fastcall Adapters::SetDescription(cITSLotInfo *face, void *, void *text)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetDescription(text);
}

uint8_t __fastcall Adapters::StoreNamesInResource(cITSLotInfo *face, void *, uint32_t instance, uint32_t group)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::StoreNamesInResource(instance, group);
}

uint8_t __fastcall Adapters::LoadNamesFromResource(cITSLotInfo *face, void *, uint32_t instance, uint32_t group)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::LoadNamesFromResource(instance, group);
}

uint8_t __fastcall Adapters::QueryLotResource(cITSLotInfo *face, void *, uint32_t instance, uint32_t group, uint32_t interfaceId, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::QueryLotResource(instance, group, interfaceId, out);
}

uint32_t __fastcall Adapters::GetLotType(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetLotType();
}

void __fastcall Adapters::SetUnidentified4C(cITSLotInfo *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetUnidentified4C(value);
}

uint8_t __fastcall Adapters::GetOrCreateExtraInfo(cITSLotInfo *face, void *, void **out, uint8_t create)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetOrCreateExtraInfo(out, create);
}

void __fastcall Adapters::SetLotId(cITSLotInfo *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetLotId(value);
}

uint8_t __fastcall Adapters::AddConnection(cITSLotInfo *face, void *, int32_t a, int32_t b)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::AddConnection(a, b);
}

uint8_t __fastcall Adapters::RemoveConnectionBySecond(cITSLotInfo *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::RemoveConnectionBySecond(value);
}

uint8_t __fastcall Adapters::RemoveConnectionByFirst(cITSLotInfo *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::RemoveConnectionByFirst(value);
}

uint8_t __fastcall Adapters::CreateNewLotInfo(cITSLotInfo *face, void *, void **out, const cIGZString *flag)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::CreateNewLotInfo(out, flag);
}

int32_t __fastcall Adapters::GetConnectionCount(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetConnectionCount();
}

int32_t __fastcall Adapters::GetConnectionUnidentified0(cITSLotInfo *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetConnectionUnidentified0(index);
}

int32_t __fastcall Adapters::GetConnectionUnidentified1(cITSLotInfo *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetConnectionUnidentified1(index);
}

int32_t __fastcall Adapters::GetConnectionUnidentified2(cITSLotInfo *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetConnectionUnidentified2(index);
}

int32_t __fastcall Adapters::GetConnectionUnidentified3(cITSLotInfo *face, void *, int32_t index)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetConnectionUnidentified3(index);
}

uint8_t __fastcall Adapters::GetCappedBaseByte(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetCappedBaseByte();
}

void __fastcall Adapters::SetBaseApartmentCount(cITSLotInfo *face, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetBaseApartmentCount(value);
}

uint32_t __fastcall Adapters::GetBaseRentHigh(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetBaseRentHigh();
}

void __fastcall Adapters::SetBaseRentHigh(cITSLotInfo *face, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetBaseRentHigh(value);
}

uint32_t __fastcall Adapters::GetBaseRentLow(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetBaseRentLow();
}

void __fastcall Adapters::SetBaseRentLow(cITSLotInfo *face, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetBaseRentLow(value);
}

uint8_t __fastcall Adapters::SetConnectionUnidentified2(cITSLotInfo *face, void *, int16_t key, int16_t value)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetConnectionUnidentified2(key, value);
}

uint8_t __fastcall Adapters::SetConnectionUnidentified3(cITSLotInfo *face, void *, int16_t key, int16_t value)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetConnectionUnidentified3(key, value);
}

uint32_t __fastcall Adapters::GetMappedValue(cITSLotInfo *face, void *, int16_t id)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetMappedValue(id);
}

void __fastcall Adapters::SetMappedValue(cITSLotInfo *face, void *, int16_t id, int16_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetMappedValue(id, value);
}

cITSLotInfo *__fastcall Adapters::GetDeferredLotInfo(cITSLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetDeferredLotInfo();
}

bool __fastcall Adapters::Write(cIGZSerializable *face, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Write(stream);
}

bool __fastcall Adapters::Read(cIGZSerializable *face, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Read(stream);
}

uint32_t __fastcall Adapters::GetGZCLSID(cIGZSerializable *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetGZCLSID();
}

bool __fastcall Adapters::Describe(cIGZSelfDescribing *face, void *, void *target)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Describe(target);
}

namespace {

constexpr uint32_t kBconTableIid = 0x5b267c89;
constexpr uint32_t kLotWeatherObjectGuid = 0x322e8b61;
constexpr uint32_t kLotWeatherBconId = 0x1016;
constexpr int16_t kDefaultLotWeatherConstant = 5;

// Object definition resource source face (slot 29 = 0x74 returns bool, matching 0x54a290's test al, al).
class cIObjectDefTuningSource : public padslots::PurePadAfter<cIGZUnknown, 26> {
public:
    virtual bool GetTuningTable(uint32_t resourceId, uint32_t iid, void **out) = 0; // 29
};

} // namespace

// 0x54a290
bool __cdecl LookupObjectBconValue(uint32_t objectDefGuid, uint32_t resourceId, int32_t index, int16_t *out)
{
    auto *const globals = As<ifaces::cITSGlobals>(TSGlobals());
    ifaces::GscObjectDefTable *const defTable = globals->GetObjectDefTable();
    void *const record = defTable->FindRecord(objectDefGuid);
    cRZAutoRefCount<cIGZUnknown> defRef(static_cast<cIGZUnknown *>(record));
    if (!defRef) return false;

    auto *const tuningSource = As<cIObjectDefTuningSource>(As<ifaces::NbrPersonData>(record)->GetSimDefinition());
    cRZAutoRefCount<cIGZUnknown> tableRef;
    if (!tuningSource->GetTuningTable(resourceId, kBconTableIid, tableRef.AsPPVoid())) return false;
    if (index < 0) return false;

    auto *const table = As<ifaces::BconTable>(tableRef.Get());
    if (index >= table->GetCount()) return false;
    *out = static_cast<int16_t>(table->GetValue(static_cast<uint32_t>(index)));
    return true;
}

// 0x55d4d0
void __cdecl LookupLotWeatherConstant(int32_t index, int16_t *out)
{
    if (!LookupObjectBconValue(kLotWeatherObjectGuid, kLotWeatherBconId, index, out)) {
        *out = kDefaultLotWeatherConstant;
    }
}

// 0x55d500
bool __cdecl GetNeighborhoodInfoSlotValue(uint32_t index, int32_t *out)
{
    auto *const globals = As<ifaces::cITSGlobals>(TSGlobals());
    ifaces::cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    cRZAutoRefCount<cIGZUnknown> nhoodRef(As<cIGZUnknown>(neighborhood));
    if (!nhoodRef) return false;

    ifaces::cITSNeighborhoodInfo *const info = neighborhood->GetInfo();
    cRZAutoRefCount<cIGZUnknown> infoRef(As<cIGZUnknown>(info));
    if (!infoRef) return false;

    *out = info->GetSlotValue(index);
    return true;
}
