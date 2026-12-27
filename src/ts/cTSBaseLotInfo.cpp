#include "ts/cTSBaseLotInfo.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace {

constexpr uint32_t kPersistInterface = 0x456b8f1d;
constexpr uint32_t kSerializableInterface = 0xe4fda3d4;
constexpr uint32_t kDescribeInterface = 0x51f85085;

constexpr uint32_t kLotTypeHidden = 5;        // reported as kLotTypeShown unless kShowHiddenOption is set
constexpr uint32_t kLotTypeShown = 1;
constexpr uint32_t kShowHiddenOption = 0x400; // application option bit
constexpr uint32_t kLotTypeWithoutClass = 8;    // lots of this type have no lot class
constexpr uint32_t kSideCount = 4;

} // namespace

// ---- construction and destruction ----

cTSBaseLotInfo::cTSBaseLotInfo()
    : mWidth(0), mDepth(0), mLotType(0), mRoadSides(0), mRotation(0), mFlags(kNewFlags), mExtraFlags(0), mKey{},
      mRoadHeight(0.0f), mApartmentCount(0), mRentLow(0), mRentHigh(0), mLotClass(0), mLotClassOverridden(false)
{
}

// ORIGINAL-BUG: 0x4c83d0 never writes +0x9c / +0xa0, and builds the road byte +0x24 by setting and clearing only its four
// side bits, leaving the rest as the allocation held it; all start at zero here.
cTSBaseLotInfo::cTSBaseLotInfo(cITSBaseLotInfo *source) : cTSBaseLotInfo()
{
    mLotType = source->GetLotType();
    mRotation = static_cast<uint8_t>(source->GetRotation());
    const cIGZString *name = source->GetName();
    const uint32_t nameLength = name->Strlen();
    mName.mString.assign(name->Data(), nameLength);
    const cIGZString *description = source->GetDescription();
    const uint32_t descriptionLength = description->Strlen();
    mDescription.mString.assign(description->Data(), descriptionLength);
    mFlags = source->GetFlags();
    mExtraFlags = source->GetExtraFlags();
    mRoadHeight = source->GetRoadHeight();
    mApartmentCount = source->GetApartmentCount();
    mRentLow = source->GetRentLow();
    mRentHigh = source->GetRentHigh();
    source->GetSize(&mWidth, &mDepth);
    for (uint32_t side = 0; side < kSideCount; ++side)
        cTSBaseLotInfo::SetRoadOnSide(side, source->HasRoadOnSide(side));
    LotHeightVector heights;
    if (source->GetHeights(&heights)) {
        mHeights.resize(heights.size());
        std::copy(heights.begin(), heights.end(), mHeights.begin());
    }
}

cTSBaseLotInfo::cTSBaseLotInfo(const cTSBaseLotInfo &other)
    : rz::cRZUnknown(), cITSBaseLotInfo(), cIGZSerializable(), cIGZPersistResource(), cIGZSelfDescribing(),
      mWidth(other.mWidth), mDepth(other.mDepth), mLotType(other.mLotType), mRoadSides(other.mRoadSides),
      mRotation(other.mRotation), mName(other.mName), mDescription(other.mDescription), mFlags(other.mFlags),
      mExtraFlags(other.mExtraFlags), mKey(other.mKey), mHeights(other.mHeights), mRoadHeight(other.mRoadHeight),
      mApartmentCount(other.mApartmentCount), mRentLow(other.mRentLow), mRentHigh(other.mRentHigh), mLotClass(other.mLotClass),
      mLotClassOverridden(other.mLotClassOverridden)
{
    // ORIGINAL-BUG: 0x4c8120 copies the source's reference count into the copy.
    mRefCount = other.mRefCount;
}

cTSBaseLotInfo::~cTSBaseLotInfo() = default;

cITSBaseLotInfo *cTSBaseLotInfo::Create()
{
    return new (std::nothrow) cTSBaseLotInfo;
}

// ---- cIGZUnknown ----

// `out` is never null (the cIGZUnknown contract; 0x4ca000 writes through it unchecked).
bool cTSBaseLotInfo::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kInterfaceId:
        *out = static_cast<cITSBaseLotInfo *>(this);
        break;
    case kPersistInterface:
        *out = static_cast<cIGZPersistResource *>(this);
        break;
    case kDescribeInterface:
        *out = static_cast<cIGZSelfDescribing *>(this);
        break;
    case kSerializableInterface:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

uint32_t cTSBaseLotInfo::AddRef() { return rz::cRZUnknown::AddRef(); }
uint32_t cTSBaseLotInfo::Release() { return rz::cRZUnknown::Release(); }

// ---- cITSBaseLotInfo ----

cITSBaseLotInfo *cTSBaseLotInfo::Clone()
{
    return new (std::nothrow) cTSBaseLotInfo(*this);
}

void cTSBaseLotInfo::SetSize(int32_t width, int32_t depth)
{
    mWidth = width;
    mDepth = depth;
    mFlags |= kChanged;
}

void cTSBaseLotInfo::GetSize(int32_t *width, int32_t *depth)
{
    *width = mWidth;
    *depth = mDepth;
}

void cTSBaseLotInfo::GetInnerSize(int32_t *width, int32_t *depth)
{
    *width = mWidth;
    *depth = mDepth;
    // Sides 0 and 2 take from the width, 1 and 3 from the depth.
    for (uint32_t side = 0; side < kSideCount; ++side) {
        if (!HasRoadOnSide(side)) continue;
        int32_t *size = side % 2 == 0 ? width : depth;
        *size = static_cast<int32_t>(static_cast<uint32_t>(*size) - 1);
    }
}

void cTSBaseLotInfo::SetLotType(uint32_t type)
{
    mLotType = type;
    mFlags |= kChanged;
}

uint32_t cTSBaseLotInfo::GetLotType()
{
    // Only the low byte of the answer is the yes/no; 0x4c9c20 tests AL.
    if (!static_cast<uint8_t>(appinit::HasOptionBits(kShowHiddenOption)) && mLotType == kLotTypeHidden) return kLotTypeShown;
    return mLotType;
}

void cTSBaseLotInfo::SetRotation(uint8_t rotation)
{
    mRotation = rotation;
    mFlags |= kChanged;
}

uint32_t cTSBaseLotInfo::GetRotation() { return mRotation; }

void cTSBaseLotInfo::SetRoadHeight(float value)
{
    mRoadHeight = value;
    mFlags |= kChanged;
}

float cTSBaseLotInfo::GetRoadHeight() { return mRoadHeight; }

void cTSBaseLotInfo::SetRoadOnSide(uint32_t side, bool road)
{
    const uint8_t bit = static_cast<uint8_t>(1u << (side & 31));
    if (road)
        mRoadSides |= bit;
    else
        mRoadSides &= static_cast<uint8_t>(~bit);
    mFlags |= kChanged;
}

bool cTSBaseLotInfo::HasRoadOnSide(uint32_t side)
{
    return (mRoadSides & static_cast<uint8_t>(1u << (side & 31))) != 0;
}

bool cTSBaseLotInfo::SetHeights(const LotHeightVector &heights)
{
    const size_t count = HeightCount();
    if (heights.size() != count) return false;
    mHeights.resize(count);
    std::copy(heights.begin(), heights.end(), mHeights.begin());
    mFlags |= kChanged;
    return true;
}

bool cTSBaseLotInfo::GetHeights(LotHeightVector *heights)
{
    if (mHeights.empty()) return false;
    const size_t count = HeightCount();
    if (mHeights.size() != count) return false;
    heights->resize(count);
    std::copy(mHeights.begin(), mHeights.end(), heights->begin());
    return true;
}

void cTSBaseLotInfo::SetName(const cIGZString &name)
{
    mName.Copy(name);
    mFlags |= kChanged;
}

void cTSBaseLotInfo::SetNameText(const char *name)
{
    mName.FromChar(name, static_cast<uint32_t>(std::strlen(name)));
    mFlags |= kChanged;
}

cIGZString *cTSBaseLotInfo::GetName() { return &mName; }

void cTSBaseLotInfo::SetDescription(const cIGZString &text)
{
    mDescription.Copy(text);
    mFlags |= kChanged;
}

cIGZString *cTSBaseLotInfo::GetDescription() { return &mDescription; }

void cTSBaseLotInfo::MarkChanged(uint32_t bits) { mFlags |= bits | kChanged; }

void cTSBaseLotInfo::ClearFlags(uint32_t bits)
{
    mFlags &= ~bits;
    if (bits != kChanged) mFlags |= kChanged;
}

bool cTSBaseLotInfo::HasFlags(uint32_t bits) { return (mFlags & bits) == bits; }

uint32_t cTSBaseLotInfo::GetFlags() { return mFlags; }

void cTSBaseLotInfo::SetExtraFlags(uint32_t bits)
{
    mExtraFlags |= bits;
    MarkChanged(kChanged);
}

void cTSBaseLotInfo::ClearExtraFlags(uint32_t bits)
{
    mExtraFlags &= ~bits;
    if (bits != kChanged) MarkChanged(kChanged);
}

bool cTSBaseLotInfo::HasExtraFlags(uint32_t bits) { return (mExtraFlags & bits) == bits; }

uint32_t cTSBaseLotInfo::GetExtraFlags() { return mExtraFlags; }

void cTSBaseLotInfo::ResetExtraFlags()
{
    mExtraFlags = 0;
    MarkChanged(kChanged);
}

uint8_t cTSBaseLotInfo::GetApartmentCount() { return mApartmentCount; }

void cTSBaseLotInfo::SetApartmentCount(uint8_t value)
{
    mApartmentCount = value;
    MarkChanged(kChanged);
}

uint32_t cTSBaseLotInfo::GetRentHigh() { return mRentHigh; }

void cTSBaseLotInfo::SetRentHigh(uint32_t value)
{
    mRentHigh = value;
    MarkChanged(kChanged);
}

uint32_t cTSBaseLotInfo::GetRentLow() { return mRentLow; }

void cTSBaseLotInfo::SetRentLow(uint32_t value)
{
    mRentLow = value;
    MarkChanged(kChanged);
}

cIGZSerializable *cTSBaseLotInfo::AsSerializable() { return this; }

cIGZPersistResource *cTSBaseLotInfo::AsPersistResource() { return this; }

uint32_t cTSBaseLotInfo::GetLotClass() { return mLotClass; }

void cTSBaseLotInfo::SetLotClass(uint32_t value, bool lock)
{
    if (GetLotType() == kLotTypeWithoutClass) return;
    if (lock || !mLotClassOverridden) {
        mLotClass = value;
        mLotClassOverridden = lock;
    }
    mFlags |= kChanged;
}

void cTSBaseLotInfo::ResetLotClass()
{
    mLotClassOverridden = false;
    mLotClass = 0;
}

// ---- cIGZSerializable ----

bool cTSBaseLotInfo::Write(ifaces::cIGZOStream *out)
{
    out->SetUint16(kVersion);
    out->SetUint32(static_cast<uint32_t>(mWidth));
    out->SetUint32(static_cast<uint32_t>(mDepth));
    out->SetUint8(static_cast<uint8_t>(mLotType));
    out->SetUint8(mRoadSides);
    out->SetUint8(mRotation);
    out->SetUint32(mFlags);
    out->SetGZStr(&mName);
    out->SetGZStr(&mDescription);
    out->SetUint32(static_cast<uint32_t>(mHeights.size()));
    for (size_t i = 0; i < mHeights.size(); ++i) out->SetFloat32(mHeights[i]);
    out->SetFloat32(mRoadHeight);
    out->SetUint32(mExtraFlags);
    out->SetSint8(static_cast<int8_t>(mApartmentCount));
    out->SetSint32(static_cast<int32_t>(mRentHigh));
    out->SetSint32(static_cast<int32_t>(mRentLow));
    out->SetSint32(static_cast<int32_t>(mLotClass));
    out->SetUint8(mLotClassOverridden);
    return true;
}

bool cTSBaseLotInfo::Read(ifaces::cIGZIStream *stream)
{
    cIGZIStream *in = As<cIGZIStream>(stream);
    uint16_t version = 0;
    in->GetUint16(&version);
    in->GetUint32(reinterpret_cast<uint32_t *>(&mWidth));
    in->GetUint32(reinterpret_cast<uint32_t *>(&mDepth));
    uint8_t type = 0;
    in->GetUint8(&type);
    mLotType = type;
    in->GetUint8(&mRoadSides);
    in->GetUint8(&mRotation);
    if (version < 5)
        mFlags = 0;
    else
        in->GetUint32(&mFlags);
    if (version >= 6) {
        in->GetGZStr(&mName);
        in->GetGZStr(&mDescription);
    }
    if (version >= 4) {
        uint32_t count = 0;
        in->GetUint32(&count);
        // Not bounded, as in 0x4ca120: the count comes from the game's own saved record.
        mHeights.resize(count);
        float height = 0.0f; // a failed read repeats the one before
        for (uint32_t i = 0; i < count; ++i) {
            in->GetFloat32(&height);
            mHeights[i] = height;
        }
    }
    if (version >= 7) in->GetFloat32(&mRoadHeight);
    if (version >= 8) in->GetUint32(&mExtraFlags);
    if (version >= 9) {
        in->GetSint8(reinterpret_cast<int8_t *>(&mApartmentCount));
        in->GetSint32(reinterpret_cast<int32_t *>(&mRentHigh));
        in->GetSint32(reinterpret_cast<int32_t *>(&mRentLow));
    }
    if (version >= 10) in->GetSint32(reinterpret_cast<int32_t *>(&mLotClass));
    if (version >= 11) {
        // 0x4ca120 stores the byte as read; Write only ever puts out 0 or 1, and a bool may hold nothing else.
        uint8_t overridden = mLotClassOverridden;
        in->GetUint8(&overridden);
        mLotClassOverridden = overridden != 0;
    }
    return true;
}

uint32_t cTSBaseLotInfo::GetGZCLSID() { return kClassId; }

// ---- cIGZPersistResource ----

cGZPersistResourceKey cTSBaseLotInfo::GetKey() { return mKey; }

bool cTSBaseLotInfo::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSBaseLotInfo::GetType() { return mKey.type; }
uint32_t cTSBaseLotInfo::GetGroup() { return mKey.group; }
uint32_t cTSBaseLotInfo::GetInstance() { return mKey.instance; }

bool cTSBaseLotInfo::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSBaseLotInfo::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSBaseLotInfo::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSBaseLotInfo::GetRefCount() { return rz::cRZUnknown::RefCount(); }

// ---- cIGZSelfDescribing ----

bool cTSBaseLotInfo::Describe(void *target)
{
    *static_cast<cIGZString *>(target) = mName;
    return true;
}

bool cTSBaseLotInfo::DescribeMore(void *) { return false; }

// ---- adapters (the RVA hooks) ----

using Adapters = cTSBaseLotInfoAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *memory, void *) { return ::new (memory) Self; }

Adapters::Self *__fastcall Adapters::ConstructFrom(Self *memory, void *, cITSBaseLotInfo *source)
{
    return ::new (memory) Self(source);
}

Adapters::Self *__fastcall Adapters::CopyConstruct(Self *memory, void *, const Self *other) { return ::new (memory) Self(*other); }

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

cITSBaseLotInfo *__fastcall Adapters::Clone(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::Clone();
}

void __fastcall Adapters::SetSize(cITSBaseLotInfo *face, void *, int32_t width, int32_t depth)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetSize(width, depth);
}

void __fastcall Adapters::GetInnerSize(cITSBaseLotInfo *face, void *, int32_t *width, int32_t *depth)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::GetInnerSize(width, depth);
}

void __fastcall Adapters::SetLotType(cITSBaseLotInfo *face, void *, uint32_t type)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetLotType(type);
}

uint32_t __fastcall Adapters::GetLotType(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetLotType();
}

void __fastcall Adapters::SetRotation(cITSBaseLotInfo *face, void *, uint8_t rotation)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRotation(rotation);
}

uint32_t __fastcall Adapters::GetRotation(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRotation();
}

void __fastcall Adapters::SetRoadHeight(cITSBaseLotInfo *face, void *, float value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRoadHeight(value);
}

float __fastcall Adapters::GetRoadHeight(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetRoadHeight();
}

void __fastcall Adapters::SetRoadOnSide(cITSBaseLotInfo *face, void *, uint32_t side, bool road)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRoadOnSide(side, road);
}

bool __fastcall Adapters::HasRoadOnSide(cITSBaseLotInfo *face, void *, uint32_t side)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::HasRoadOnSide(side);
}

bool __fastcall Adapters::SetHeights(cITSBaseLotInfo *face, void *, const LotHeightVector &heights)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::SetHeights(heights);
}

bool __fastcall Adapters::GetHeights(cITSBaseLotInfo *face, void *, LotHeightVector *heights)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::GetHeights(heights);
}

void __fastcall Adapters::SetName(cITSBaseLotInfo *face, void *, const cIGZString &name)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetName(name);
}

void __fastcall Adapters::SetNameText(cITSBaseLotInfo *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetNameText(name);
}

void __fastcall Adapters::SetDescription(cITSBaseLotInfo *face, void *, const cIGZString &text)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetDescription(text);
}

void __fastcall Adapters::MarkChanged(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::MarkChanged(bits);
}

void __fastcall Adapters::ClearFlags(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::ClearFlags(bits);
}

bool __fastcall Adapters::HasFlags(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::HasFlags(bits);
}

void __fastcall Adapters::SetExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetExtraFlags(bits);
}

void __fastcall Adapters::ClearExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::ClearExtraFlags(bits);
}

bool __fastcall Adapters::HasExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->Self::HasExtraFlags(bits);
}

void __fastcall Adapters::ResetExtraFlags(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::ResetExtraFlags();
}

void __fastcall Adapters::SetApartmentCount(cITSBaseLotInfo *face, void *, uint8_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetApartmentCount(value);
}

void __fastcall Adapters::SetRentHigh(cITSBaseLotInfo *face, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRentHigh(value);
}

void __fastcall Adapters::SetRentLow(cITSBaseLotInfo *face, void *, uint32_t value)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetRentLow(value);
}

void __fastcall Adapters::SetLotClass(cITSBaseLotInfo *face, void *, uint32_t value, bool lock)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::SetLotClass(value, lock);
}

void __fastcall Adapters::ResetLotClass(cITSBaseLotInfo *face, void *)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->Self::ResetLotClass();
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
