// nTSCASCore::cTSCASLockedObjectData (/O2): how a worn mesh hangs on a Sim's face, and its stream form. See
// cas/cTSCASLockedObjectData.h.
#include "cas/cTSCASLockedObjectData.h"

#include "cas/cTSCASBodyPartSystemResources.h" // IsSameKey
#include "cas/cTSSimOutfitData.h"              // OutfitCategory
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"


namespace nTSCASCore {
namespace {

using ifaces::cIGZIStream;
using ifaces::cIGZOStream;

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kSerializableIid = 0xe4fda3d4;

constexpr uint32_t kVersionWithLinks = 2;
constexpr uint32_t kVersionWithOuterwear = 3;

uint32_t ReadUint32(cIGZIStream *stream)
{
    uint32_t value = 0;
    stream->GetUint32(&value);
    return value;
}

template <class Container> void WriteCount(cIGZOStream *stream, const Container &container)
{
    stream->SetUint32(static_cast<uint32_t>(container.size()));
}

// The four words as they lie in memory.
void WriteKeyWords(cIGZOStream *stream, const cGZPersistResourceKey &key)
{
    stream->SetUint32(key.type);
    stream->SetUint32(key.group);
    stream->SetUint32(key.instance);
    stream->SetUint32(key.resource);
}

cGZPersistResourceKey ReadKeyWords(cIGZIStream *stream)
{
    cGZPersistResourceKey key;
    key.type = ReadUint32(stream);
    key.group = ReadUint32(stream);
    key.instance = ReadUint32(stream);
    key.resource = ReadUint32(stream);
    return key;
}

// The key of a resource, which these streams store with its group first.
void WriteResourceKey(cIGZOStream *stream, const cGZPersistResourceKey &key)
{
    stream->SetUint32(key.group);
    stream->SetUint32(key.type);
    stream->SetUint32(key.instance);
    stream->SetUint32(key.resource);
}

cGZPersistResourceKey ReadResourceKey(cIGZIStream *stream)
{
    cGZPersistResourceKey key;
    key.group = ReadUint32(stream);
    key.type = ReadUint32(stream);
    key.instance = ReadUint32(stream);
    key.resource = ReadUint32(stream);
    return key;
}

void WritePoints(cIGZOStream *stream, const PartPointVector &points)
{
    WriteCount(stream, points);
    for (const PartPoint &point : points) {
        for (const float coordinate : point.mXyz) stream->SetFloat32(coordinate);
    }
}

void ReadPoints(cIGZIStream *stream, PartPointVector &points)
{
    const uint32_t count = ReadUint32(stream);
    points.clear();
    for (uint32_t i = 0; i < count; ++i) {
        PartPoint point{};
        for (float &coordinate : point.mXyz) stream->GetFloat32(&coordinate);
        points.push_back(point);
    }
}

} // namespace

// ---- LockedObjectKey ----

// 0xcfded0
LockedObjectKey::LockedObjectKey() {}

// 0xcfde80
LockedObjectKey::LockedObjectKey(uint32_t age, uint32_t gender, uint32_t species, uint32_t parts, uint32_t levelOfDetail,
                                 const cGZPersistResourceKey &skinTone, const cGZPersistResourceKey &hairTone,
                                 const cGZPersistResourceKey &part)
    : mAge(age), mGender(gender), mSpecies(species), mParts(parts), mLevelOfDetail(levelOfDetail), mSkinTone(skinTone),
      mHairTone(hairTone), mPart(part)
{
}

// 0xcfe480
bool LockedObjectKey::operator==(const LockedObjectKey &other) const
{
    return mAge == other.mAge && mGender == other.mGender && mSpecies == other.mSpecies && mParts == other.mParts &&
           mLevelOfDetail == other.mLevelOfDetail && parts::IsSameKey(mSkinTone, other.mSkinTone) &&
           parts::IsSameKey(mHairTone, other.mHairTone) && parts::IsSameKey(mPart, other.mPart);
}

// 0xd04900
bool LockedObjectKey::Write(cIGZOStream *stream) const
{
    stream->SetUint32(mAge);
    stream->SetUint32(mGender);
    stream->SetUint32(mSpecies);
    stream->SetUint32(mParts);
    stream->SetUint32(mLevelOfDetail);
    WriteKeyWords(stream, mSkinTone);
    WriteKeyWords(stream, mHairTone);
    WriteKeyWords(stream, mPart);
    return true;
}

// 0xd020f0
bool LockedObjectKey::Read(cIGZIStream *stream)
{
    mAge = ReadUint32(stream);
    mGender = ReadUint32(stream);
    mSpecies = ReadUint32(stream);
    mParts = ReadUint32(stream);
    mLevelOfDetail = ReadUint32(stream);
    mSkinTone = ReadKeyWords(stream);
    mHairTone = ReadKeyWords(stream);
    mPart = ReadKeyWords(stream);
    return true;
}

// ---- construction ----

// 0xcfdc40
cTSCASLockedObjectData::cTSCASLockedObjectData() {}

// 0xcfe260
cTSCASLockedObjectData::~cTSCASLockedObjectData() {}

// 0xcff0d0
cTSCASLockedObjectData *__cdecl cTSCASLockedObjectData::Create() { return new cTSCASLockedObjectData; }

// ---- cIGZUnknown ----

// 0xd01760
bool cTSCASLockedObjectData::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownIid:
    case kPersistResourceIid:
    case kClassId:
        *out = static_cast<cIGZPersistResource *>(this);
        break;
    case kSerializableIid:
        *out = static_cast<cIGZSerializable *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

// 0xcfe740
uint32_t cTSCASLockedObjectData::AddRef() { return ++mRefCount; }

// 0xd02250
uint32_t cTSCASLockedObjectData::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

// 0xcff140
cGZPersistResourceKey cTSCASLockedObjectData::GetKey() { return mKey; }

// 0xd022a0
bool cTSCASLockedObjectData::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSCASLockedObjectData::GetType() { return mKey.type; }
uint32_t cTSCASLockedObjectData::GetGroup() { return mKey.group; }
uint32_t cTSCASLockedObjectData::GetInstance() { return mKey.instance; }

// 0xd022c0
bool cTSCASLockedObjectData::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

// 0xd02280
bool cTSCASLockedObjectData::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

// 0xd02290
bool cTSCASLockedObjectData::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSCASLockedObjectData::GetRefCount() { return mRefCount; }

// ---- cIGZSerializable ----

// 0xd04410
bool cTSCASLockedObjectData::Write(cIGZOStream *stream)
{
    stream->SetUint32(kCurrentVersion);
    stream->SetUint32(mCategory);
    stream->SetUint32(mSubtype);
    mWornBy.Write(stream);
    WriteResourceKey(stream, mShapeKey);

    WriteCount(stream, mMaterials);
    for (const SubsetMaterial &entry : mMaterials) {
        cRZString subset;
        cRZString material;
        if (entry.mSubset && entry.mMaterial) {
            subset = entry.mSubset->ToChar();
            material = entry.mMaterial->ToChar();
        }
        stream->SetGZStr(&subset);
        stream->SetGZStr(&material);
    }

    WritePoints(stream, mPoints);
    WritePoints(stream, mNormals);

    WriteCount(stream, mPointIds);
    for (const uint32_t id : mPointIds) stream->SetUint32(id);

    WriteCount(stream, mAnchors);
    for (const LockedPointAnchor &anchor : mAnchors) {
        stream->SetUint32(anchor.mPoint);
        stream->SetUint32(anchor.mKind);
        stream->SetUint32(anchor.mGroup);
        stream->SetUint32(anchor.mVertex);
    }

    WriteCount(stream, mLinks);
    for (const LockedPointLink &link : mLinks) {
        stream->SetUint32(link.mPoint);
        stream->SetUint32(link.mSeamVertexId);
    }

    WriteCount(stream, mMaterialsByCoatColor);
    for (auto &[coatColor, materials] : mMaterialsByCoatColor) {
        stream->SetUint32(static_cast<uint32_t>(coatColor));
        WriteCount(stream, materials);
        for (LockedMaterial &entry : materials) {
            stream->SetGZStr(&entry.mSubset);
            WriteResourceKey(stream, entry.mMaterial);
        }
    }
    return true;
}

// 0xd017c0
bool cTSCASLockedObjectData::Read(cIGZIStream *stream)
{
    const uint32_t version = ReadUint32(stream);
    if (version == 0) return false;

    mCategory = ReadUint32(stream);
    // Outerwear became a category of its own with version 3; what was worn every day was worn there as well.
    if (version < kVersionWithOuterwear && (mCategory & kCategoryCasual1)) mCategory |= kCategoryOuterwear;
    mSubtype = ReadUint32(stream);
    mWornBy.Read(stream);
    mShapeKey = ReadResourceKey(stream);

    const uint32_t materialCount = ReadUint32(stream);
    mMaterials.clear();
    cRZString subset;
    cRZString material;
    for (uint32_t i = 0; i < materialCount; ++i) {
        stream->GetGZStr(&subset);
        stream->GetGZStr(&material);
        mMaterials.push_back({cRZAutoRefCount<cRZString>(new cRZString(subset)),
                              cRZAutoRefCount<cRZString>(new cRZString(material))});
    }

    ReadPoints(stream, mPoints);
    ReadPoints(stream, mNormals);

    const uint32_t idCount = ReadUint32(stream);
    mPointIds.clear();
    for (uint32_t i = 0; i < idCount; ++i) mPointIds.push_back(ReadUint32(stream));

    const uint32_t anchorCount = ReadUint32(stream);
    mAnchors.clear();
    for (uint32_t i = 0; i < anchorCount; ++i) {
        LockedPointAnchor anchor{};
        anchor.mPoint = static_cast<uint16_t>(ReadUint32(stream));
        anchor.mKind = ReadUint32(stream);
        anchor.mGroup = static_cast<uint8_t>(ReadUint32(stream));
        anchor.mVertex = static_cast<uint16_t>(ReadUint32(stream));
        mAnchors.push_back(anchor);
    }

    if (version >= kVersionWithLinks) {
        const uint32_t linkCount = ReadUint32(stream);
        mLinks.clear();
        for (uint32_t i = 0; i < linkCount; ++i) {
            LockedPointLink link;
            link.mPoint = ReadUint32(stream);
            link.mSeamVertexId = ReadUint32(stream);
            mLinks.push_back(link);
        }
    }

    const uint32_t coatColorCount = ReadUint32(stream);
    mMaterialsByCoatColor.clear();
    for (uint32_t i = 0; i < coatColorCount; ++i) {
        std::vector<LockedMaterial> &materials = mMaterialsByCoatColor[static_cast<int32_t>(ReadUint32(stream))];
        const uint32_t count = ReadUint32(stream);
        for (uint32_t j = 0; j < count; ++j) {
            LockedMaterial entry;
            stream->GetGZStr(&entry.mSubset);
            entry.mMaterial = ReadResourceKey(stream);
            materials.push_back(entry);
        }
    }
    return true;
}

// 0xcff130
uint32_t cTSCASLockedObjectData::GetGZCLSID() { return kClassId; }

} // namespace nTSCASCore
