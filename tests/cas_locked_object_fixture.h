#pragma once
// Shared by the tests of the locked objects (cas_locked_object_data.cpp, cas_locked_object_build.cpp and
// cas_locked_object_manager.cpp): a cTSCASLockedObjectData of either side, filled and written out. See cas_data_fixture.h for
// how the two sides run.
#include "cas_data_fixture.h"

#include "cas/cTSCASLockedObjectData.h"

namespace casdata {

using nTSCASCore::cTSCASLockedObjectData;
using nTSCASCore::LockedMaterial;
using nTSCASCore::LockedObjectKey;
using nTSCASCore::PartPointVector;
inline void LogWornBy(const LockedObjectKey &key)
{
    for (const uint32_t word : {key.mAge, key.mGender, key.mSpecies, key.mParts, key.mLevelOfDetail}) Ev(word);
    LogKey(key.mSkinTone);
    LogKey(key.mHairTone);
    LogKey(key.mPart);
}

inline void LogCountedText(const cRZAutoRefCount<cRZString> &text)
{
    cRZString *const string = text.Get();
    Ev(string != nullptr);
    if (!string) return;
    propfx::LogText(string->ToChar());
    Ev(string->AddRef());
    string->Release();
}

inline void LogLocked(const cTSCASLockedObjectData *data, int side, bool fresh = false)
{
    LogVTable(data, 0, side, cTSCASLockedObjectData::kVTable);
    LogVTable(data, 4, side, cTSCASLockedObjectData::kSerializableVTable);
    LogKey(data->mFamily);
    if (!fresh) {
        Ev(data->mCategory);
        Ev(data->mSubtype);
    }
    LogWornBy(data->mWornBy);
    LogKey(data->mShapeKey);
    Ev(uint32_t(data->mMaterials.size()));
    for (const nTSCASCore::SubsetMaterial &entry : data->mMaterials) {
        LogCountedText(entry.mSubset);
        LogCountedText(entry.mMaterial);
    }
    LogPoints(data->mPoints);
    LogPoints(data->mNormals);
    Ev(uint32_t(data->mPointIds.size()));
    for (const uint32_t id : data->mPointIds) Ev(id);
    Ev(uint32_t(data->mAnchors.size()));
    for (const nTSCASCore::LockedPointAnchor &anchor : data->mAnchors) {
        Ev(anchor.mPoint);
        Ev(anchor.mKind);
        Ev(anchor.mGroup);
        Ev(anchor.mVertex);
    }
    Ev(uint32_t(data->mLinks.size()));
    for (const nTSCASCore::LockedPointLink &link : data->mLinks) {
        Ev(link.mPoint);
        Ev(link.mSeamVertexId);
    }
    Ev(uint32_t(data->mMaterialsByCoatColor.size()));
    for (const auto &[coatColor, materials] : data->mMaterialsByCoatColor) {
        Ev(uint32_t(coatColor));
        Ev(uint32_t(materials.size()));
        for (const LockedMaterial &entry : materials) {
            propfx::LogText(entry.mSubset.ToChar());
            LogKey(entry.mMaterial);
        }
    }
    Ev(data->mRefCount);
    LogKey(data->mKey);
}

inline cTSCASLockedObjectData *Make(difftest::Context &ctx, int side)
{
    return side ? cTSCASLockedObjectData::Create() : ctx.Original<cTSCASLockedObjectData *(__cdecl *)()>(0xcff0d0)();
}

inline const char *RandomText(std::mt19937 &rng)
{
    static const char *const kTexts[] = {"", "face", "glasses", "a subset name longer than the string's own sixteen bytes", "b"};
    return kTexts[rng() % std::size(kTexts)];
}

inline PartPointVector RandomPoints(std::mt19937 &rng)
{
    PartPointVector points(rng() % 5);
    for (nTSCASCore::PartPoint &point : points)
        for (float &f : point.mXyz) f = float(int(rng() % 2001) - 1000) / 16.0f;
    return points;
}

inline void FillKey(LockedObjectKey &key, std::mt19937 &rng)
{
    key.mAge = rng();
    key.mGender = rng();
    key.mSpecies = rng();
    key.mParts = rng();
    key.mLevelOfDetail = rng();
    key.mSkinTone = RandomKey(rng);
    key.mHairTone = RandomKey(rng);
    key.mPart = RandomKey(rng);
}

// The same content on either side's object (the containers and strings have the game's layouts).
inline void Fill(cTSCASLockedObjectData *data, std::mt19937 &rng)
{
    data->mFamily = RandomKey(rng);
    data->mCategory = rng();
    data->mSubtype = rng();
    FillKey(data->mWornBy, rng);
    data->mShapeKey = RandomKey(rng);
    for (uint32_t i = rng() % 4; i > 0; --i) {
        nTSCASCore::SubsetMaterial entry;
        if (rng() % 6) entry.mSubset = cRZAutoRefCount<cRZString>(new cRZString(RandomText(rng)));
        if (rng() % 6) entry.mMaterial = cRZAutoRefCount<cRZString>(new cRZString(RandomText(rng)));
        data->mMaterials.push_back(entry);
    }
    data->mPoints = RandomPoints(rng);
    data->mNormals = RandomPoints(rng);
    for (uint32_t i = rng() % 5; i > 0; --i) data->mPointIds.push_back(rng());
    for (uint32_t i = rng() % 5; i > 0; --i) {
        nTSCASCore::LockedPointAnchor anchor{};
        anchor.mPoint = uint16_t(rng());
        anchor.mKind = rng();
        anchor.mGroup = uint8_t(rng());
        anchor.mVertex = uint16_t(rng());
        data->mAnchors.push_back(anchor);
    }
    for (uint32_t i = rng() % 5; i > 0; --i) data->mLinks.push_back({uint32_t(rng()), uint32_t(rng())});
    for (uint32_t i = rng() % 4; i > 0; --i) {
        std::vector<LockedMaterial> &materials = data->mMaterialsByCoatColor[int32_t(rng() % 6) - 2];
        for (uint32_t j = rng() % 3; j > 0; --j) {
            LockedMaterial entry;
            entry.mSubset = RandomText(rng);
            entry.mMaterial = RandomKey(rng);
            materials.push_back(entry);
        }
    }
    data->mRefCount = 1;
    data->mKey = RandomKey(rng);
}

} // namespace casdata
