// A cTSObject's serialization cluster (lane 261220r): Write (slot 3, 0x53ebf0), Read (slot 4, 0x53b0b0),
// WriteWithModel (slot 286, 0x53a990), ReadWithModel (slot 287, 0x53a430), and their four private helpers:
// WriteMaterialOverrides (0x53f220), ReadPositionData (0x53c0a0), ReadSlots (0x53c850) and ReadMaterialOverrides
// (0x53c2f0). Field map and conventions: src/ts/cTSObject.h. Calls on the object's virtual slots go through its
// vtable, as the original's do; the four private helpers and Write / Read from slots 286 / 287 are called directly.
#include "ts/cTSObject.h"

#include "cas/cTSMaterialBase.h"
#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "sg/EffectKeys.h"
#include "sg/cObject.h"
#include "simantics/ServiceRefVector.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeStack.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSSlot.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSParticleEffectDescriptor.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSStringSet.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>

using tsobject_held::HeldVirtualBase;

namespace {

constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kEffectsExtensionClassId = 0xabb263da;
constexpr uint32_t kObjectSlotClassId = 0xfba4da53;

constexpr float kFixedToFloat = 1.0f / 65536.0f;
constexpr float kFloatToFixed = 65536.0f;
constexpr float kLegacyPosScale = 0.0625f;
constexpr uint32_t kSentinelUnset = 0xdeadbeefu;

constexpr int16_t kSlotFormatCurrent = -101;
constexpr int16_t kSlotFormatWithExtra = -100;
constexpr size_t kMinObjectArrayCapacity = 16;

constexpr uint32_t kObjectIdAttribute = 0xb;
constexpr uint32_t kOwnIdAttribute = 0x13;
constexpr uint32_t kOwnerTable2CountAttribute = 0x4f;
constexpr uint32_t kInitFlagMaterialObject = 1;

constexpr int32_t kDataTablesReadMinVersion = 4;

// A MaterialList on the allocator service that releases its elements and frees its block on scope exit.
struct LocalMaterialList : MaterialList {
    LocalMaterialList() { mFirst = mLast = mEnd = nullptr; }
    LocalMaterialList(const LocalMaterialList &) = delete;
    LocalMaterialList &operator=(const LocalMaterialList &) = delete;
    ~LocalMaterialList() { ReleaseAndFree(); }
};

cITSMaterialCatalog *MaterialCatalog()
{
    return CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, 0xac6965bc, 0x6c69658c>();
}

uint32_t StreamVersion(cIGZIStream *stream)
{
    return *stream->GetOwner()->AsUint32Ref();
}

// How many words of mData[0x72] a save of `version` (for version >= 0xb) contains.
int32_t SavedAttributeCount(uint32_t version)
{
    if (version < 0x7d) return 0x48;
    if (version < 0x7e) return 0x4e;
    if (version < 0x86) return 0x4f;
    if (version < 0x89) return 0x50;
    if (version < 0x91) return 0x53;
    if (version < 0x94) return 0x54;
    if (version < 0x98) return 0x55;
    if (version < 0x99) return 0x56;
    if (version < 0xa3) return 0x57;
    if (version < 0xb2) return 0x58;
    if (version < 0xb3) return 0x62;
    if (version < 0xb6) return 0x63;
    if (version < 0xbb) return 0x65;
    if (version < 0xbc) return 0x66;
    if (version < 0xbf) return 0x67;
    if (version < 0xc0) return 0x68;
    if (version < 0xc6) return 0x6c;
    if (version < 0xc8) return 0x6f;
    if (version < 0xc9) return 0x70;
    return version < 0xd6 ? 0x71 : 0x72;
}

// Grows `slots` (allocator-service storage) until `index` is in range, creating cITSObjectSlot entries via GZCOM.
void EnsureContainmentSlot(ServiceRefVector &slots, uint32_t index)
{
    while (slots.Size() <= index) {
        cRZAutoRefCount<cITSObjectSlot> slot;
        GZCOM()->GetClassObject(kObjectSlotClassId, cITSObjectSlot::kIid, slot.AsPPVoid());
        slots.PushBack(slot.Get());
    }
}

} // namespace

// ---- private helpers ----

void cTSObject::WriteMaterialOverrides(cIGZOStream *stream)
{
    stream->SetSint16(static_cast<int16_t>(mMaterialOverrides.size()));
    for (const auto &[subsetKey, entryRef] : mMaterialOverrides) {
        const cRZAutoRefCount<cITSModelMaterialEntry> entry(entryRef.Get());
        if (!entry) {
            const cRZString empty;
            stream->SetGZStr(&empty);
            stream->SetGZStr(&empty);
            stream->SetGZStr(&empty);
            continue;
        }
        // Each name is fetched twice (length then text), matching the original's call order.
        const cRZString modelName(entry->GetModelName().c_str(), entry->GetModelName().size());
        const cRZString subsetName(entry->GetSubsetName().c_str(), entry->GetSubsetName().size());
        const cRZString materialName(entry->GetMaterialBase()->GetName());
        stream->SetGZStr(&modelName);
        stream->SetGZStr(&subsetName);
        stream->SetGZStr(&materialName);
    }
}

void cTSObject::ReadPositionData(cIGZIStream *stream)
{
    const uint32_t version = StreamVersion(stream);
    if (version <= 0x66) {
        int32_t value = 0;
        stream->GetSint32(&value);
        stream->GetSint32(&value);
        stream->GetSint32(&value);
        stream->GetSint32(&value);
        stream->GetSint32(&value);
        mPosition[1] = static_cast<int32_t>(static_cast<float>(value) * kLegacyPosScale * kFloatToFixed);
        stream->GetSint32(&value);
        mPosition[0] = static_cast<int32_t>(static_cast<float>(value) * kLegacyPosScale * kFloatToFixed);
    } else {
        float value = 0.0f;
        stream->GetFloat32(&value);
        stream->GetFloat32(&value);
        stream->GetFloat32(&value);
        stream->GetFloat32(&value);
        stream->GetFloat32(&value);
        mPosition[1] = static_cast<int32_t>(value * kFloatToFixed);
        stream->GetFloat32(&value);
        mPosition[0] = static_cast<int32_t>(value * kFloatToFixed);
    }
    if (version >= 0x19) {
        int32_t level = 0;
        stream->GetSint32(&level);
        if (static_cast<uint32_t>(level) != kSentinelUnset)
            As<ifaces::cTSObject>(this)->SetLevel(static_cast<uint32_t>(level));
    }

    if (version < 0x2f) {
        int16_t id = 0;
        stream->GetSint16(&id);
        mObjectId = static_cast<uint16_t>(id);
        mData[kObjectIdAttribute] = static_cast<uint16_t>(id);
        int16_t skipped = 0;
        stream->GetSint16(&skipped);
        mStandingHeight = 0.0f;
        mObjectGroupId = 0xffffffffu;
        mCompanionObjectId = 0;
        mHeightOffset = 0.0f;
        return;
    }

    int16_t skipped = 0;
    stream->GetSint16(&skipped);
    if (version == 0x37) {
        uint32_t flags = 0;
        stream->GetUint32(&flags);
        if (flags != kSentinelUnset) mStateFlags = flags;
    }
    if (version < 0x69) {
        mStandingHeight = 0.0f;
    } else {
        stream->GetFloat32(&mStandingHeight);
    }
    if (version < 0x74) {
        mObjectGroupId = 0xffffffffu;
    } else {
        stream->GetSint32(reinterpret_cast<int32_t *>(&mObjectGroupId));
    }
    if (version < 0x86) {
        mCompanionObjectId = 0;
    } else {
        stream->GetSint16(reinterpret_cast<int16_t *>(&mCompanionObjectId));
    }
    if (version < 0xd7) {
        mHeightOffset = 0.0f;
    } else {
        stream->GetFloat32(&mHeightOffset);
    }
}

void cTSObject::ReadSlots(cIGZIStream *stream)
{
    if (StreamVersion(stream) < 5) return;
    int16_t header = 0;
    stream->GetSint16(&header);
    if (header < 0) {
        if (header == kSlotFormatWithExtra) {
            int16_t skipped = 0;
            stream->GetSint16(&skipped);
        }
        int16_t count = 0;
        stream->GetSint16(&count);
        for (int16_t i = 0; i < count; ++i) {
            EnsureContainmentSlot(mSlots, static_cast<uint32_t>(i));
            int16_t occupant = 0;
            stream->GetSint16(&occupant);
            static_cast<cITSObjectSlot *>(mSlots.mFirst[i])->SetOccupantId(occupant);
        }
        return;
    }

    if (header > 0) {
        int16_t skippedA = 0;
        int16_t skippedB = 0;
        stream->GetSint16(&skippedA);
        stream->GetSint16(&skippedB);
    }
    const int16_t count = static_cast<int16_t>(header - 1);
    for (int32_t i = 0; i < count; ++i) {
        EnsureContainmentSlot(mSlots, static_cast<uint32_t>(i));
        int16_t skipped = 0;
        int16_t occupant = 0;
        stream->GetSint16(&skipped);
        stream->GetSint16(&occupant);
        static_cast<cITSObjectSlot *>(mSlots.mFirst[i])->SetOccupantId(occupant);
    }
}

void cTSObject::ReadMaterialOverrides(cIGZIStream *stream)
{
    int16_t count = 0;
    stream->GetSint16(&count);
    if (count == 0) return;

    cRZString modelName;
    cRZString subsetName;
    cRZString materialName;
    LocalMaterialList candidates;
    for (int32_t i = 0; i < count; ++i) {
        stream->GetGZStr(&modelName);
        stream->GetGZStr(&subsetName);
        stream->GetGZStr(&materialName);
        if (cITSMaterialCatalog *const catalog = MaterialCatalog()) {
            const std::string subsetFilter(subsetName.Data());
            const std::string modelKey(modelName.Data());
            catalog->GetByName(&candidates, modelKey, &subsetFilter, nullptr);
            for (void *const *it = candidates.mFirst; it != candidates.mLast; ++it) {
                const cRZAutoRefCount<cITSModelMaterialEntry> entry(static_cast<cITSModelMaterialEntry *>(*it));
                if (entry && materialName.IsEqual(entry->GetMaterialBase()->GetName(), 0xffffffffu, true)) {
                    mMaterialOverrides[subsetName] = entry;
                    break;
                }
            }
        }
    }
}

// ---- slot 3: Write ----

bool cTSObject::Write(ifaces::cIGZOStream *streamIface)
{
    auto *const stream = As<cIGZOStream>(streamIface);
    auto *const self = As<ifaces::cTSObject>(this);
    stream->SetFloat32(0.0f);
    stream->SetFloat32(0.0f);
    stream->SetFloat32(0.0f);
    stream->SetFloat32(0.0f);
    const int32_t *const posForY = static_cast<const int32_t *>(self->GetFixedPosition());
    stream->SetFloat32(static_cast<float>(posForY[1]) * kFixedToFloat);
    const int32_t *const posForX = static_cast<const int32_t *>(self->GetFixedPosition());
    stream->SetFloat32(static_cast<float>(posForX[0]) * kFixedToFloat);
    stream->SetSint32(static_cast<int32_t>(self->GetCategory()));
    stream->SetSint16(1);
    stream->SetFloat32(mStandingHeight);
    stream->SetSint32(static_cast<int32_t>(mObjectGroupId));
    stream->SetSint16(static_cast<int16_t>(mCompanionObjectId));
    stream->SetFloat32(mHeightOffset);

    const int16_t count1 = mOwnerTable1Count;
    stream->SetSint16(count1);
    for (int32_t i = 0; i < count1; ++i) stream->SetSint16(static_cast<int16_t>(mOwnerTable1[i]));

    const int16_t count2 = mOwnerTable2Count;
    stream->SetSint16(count2);
    for (int32_t i = 0; i < count2; ++i) stream->SetSint16(static_cast<int16_t>(mOwnerTable2[i]));

    for (const uint16_t word : mTemps) stream->SetSint16(static_cast<int16_t>(word));
    for (const uint16_t word : mData) stream->SetSint16(static_cast<int16_t>(word));

    for (size_t i = 0; i < sizeof(mInventoryEntry) / sizeof(int16_t); ++i) {
        int16_t word;
        std::memcpy(&word, mInventoryEntry + i * sizeof(int16_t), sizeof(word));
        stream->SetSint16(word);
    }
    mInventoryCursor->Write(As<ifaces::cIGZOStream>(stream));

    stream->SetSint16(static_cast<int16_t>(mObjectArrays.size()));
    for (const TSObjectWordArray &array : mObjectArrays) {
        const int16_t length = static_cast<int16_t>(array.size());
        stream->SetSint16(length);
        for (int32_t j = 0; j < length; ++j) stream->SetSint16(array[static_cast<size_t>(j)]);
    }

    stream->SetSint16(static_cast<int16_t>(mObjectArrayCursors.size()));
    for (size_t i = 0; i < mObjectArrayCursors.size(); ++i) stream->SetSint16(mObjectArrayCursors[i]);

    stream->SetSint32(static_cast<int32_t>(mUnidentified194));

    stream->SetSint16(static_cast<int16_t>(mStringSet->GetStringCount(0)));
    for (int32_t i = 0; i < static_cast<int32_t>(mStringSet->GetStringCount(0)); ++i) {
        const cIGZString *const entry = mStringSet->GetString(static_cast<uint32_t>(i), -1);
        const uint32_t length = entry->Strlen();
        const cRZString copy(entry->Data(), length);
        stream->SetGZStr(&copy);
    }

    stream->SetUint16(mSecondaryFlags);

    cITSObjectFolder *const defTable = As<cITSObjectFolder>(mContext->GetObjectDefTable());
    cITSTreeStack *const stack = static_cast<cITSTreeSim *>(this)->GetStack();
    stack->Write(stream, defTable->GetBehaviorFinder());

    As<cITSRelationshipTable>(self->GetUseCounters())
        ->WriteForPerson(As<ifaces::cIGZOStream>(stream),
                         static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(mObjectId))));

    stream->SetSint16(kSlotFormatCurrent);
    const int16_t slotCount = static_cast<int16_t>(mSlots.Size());
    stream->SetSint16(slotCount);
    for (int32_t i = 0; i < slotCount; ++i)
        stream->SetSint16(static_cast<cITSObjectSlot *>(mSlots.mFirst[i])->GetOccupantId());

    {
        HeldVirtualBase heldModel;
        nGZSceneGraph::cITSEffectsExtension *effects = nullptr;
        if (self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, heldModel.Out())) {
            auto *const model = static_cast<nTSSG::cIObject *>(heldModel.Get());
            // The original drops its temporary reference to the extension before calling WriteRecords (the model keeps
            // the extension alive while heldModel is held).
            HeldVirtualBase heldExt;
            model->FindExtension(nGZSceneGraph::cITSEffectsExtension::kIid, heldExt.Out(), nullptr);
            effects = static_cast<nGZSceneGraph::cITSEffectsExtension *>(heldExt.Get());
        }
        if (effects) {
            stream->SetSint16(1);
            effects->WriteRecords(stream);
        } else {
            stream->SetSint16(0);
        }
    }

    WriteMaterialOverrides(stream);
    self->WriteAlarms(As<ifaces::cIGZOStream>(stream));
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// ---- slot 4: Read ----

bool cTSObject::Read(ifaces::cIGZIStream *streamIface)
{
    auto *const stream = As<cIGZIStream>(streamIface);
    auto *const self = As<ifaces::cTSObject>(this);
    const uint32_t version = StreamVersion(stream);
    ReadPositionData(stream);

    if (version == 0) {
        for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mOwnerTable1[i]));
        for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mTemps[i]));
        // ORIGINAL-BUG: version 0 reads 32 words starting at mTemps (+0x96), spilling 24 words into mData[0..23],
        // which the following loop overwrites with 32 words into mData[0..31] (0x53b122).
        for (int32_t i = 0; i < 24; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mData[i]));
        for (int32_t i = 0; i < 32; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mData[i]));
    } else if (version <= 0xa) {
        for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mOwnerTable1[i]));
        for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mTemps[i]));
        for (int32_t i = 0; i < 0x24; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mData[i]));
    } else {
        if (version < 0x18) {
            for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mOwnerTable1[i]));
        } else {
            int16_t count1 = 0;
            stream->GetSint16(&count1);
            if (count1 >= 0) {
                delete[] mOwnerTable1;
                mOwnerTable1Count = count1;
                mOwnerTable1 = nullptr;
                mOwnerTable1 = new uint16_t[static_cast<size_t>(count1)];
            }
            for (int32_t i = 0; i < count1; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mOwnerTable1[i]));

            if (version >= 0x7a) {
                int16_t count2 = 0;
                stream->GetSint16(&count2);
                if (count2 > mOwnerTable2Count) {
                    delete[] mOwnerTable2;
                    mOwnerTable2 = nullptr;
                    mOwnerTable2Count = count2;
                    self->SetAttribute(kOwnerTable2CountAttribute, static_cast<uint16_t>(count2));
                    mOwnerTable2 = new uint16_t[static_cast<size_t>(mOwnerTable2Count)];
                }
                int32_t i = 0;
                for (; i < count2; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mOwnerTable2[i]));
                for (; i < mOwnerTable2Count; ++i) mOwnerTable2[i] = 0;
            }
        }

        for (int32_t i = 0; i < 8; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mTemps[i]));

        const int32_t attrCount = SavedAttributeCount(version);
        for (int32_t i = 0; i < attrCount; ++i) stream->GetSint16(reinterpret_cast<int16_t *>(&mData[i]));
        for (int32_t i = attrCount; i < 0x72; ++i) mData[i] = 0;

        if (version < 0x7d) {
            mData[0x47] = 0;
            mData[0x48] = 0xff;
            mData[0x49] = 0xff;
            mData[0x4a] = 0xff;
            mData[0x4b] = 0xff;
        }
        if (version >= 0x66) {
            for (size_t i = 0; i < sizeof(mInventoryEntry) / sizeof(int16_t); ++i) {
                int16_t word = 0;
                stream->GetSint16(&word);
                std::memcpy(mInventoryEntry + i * sizeof(int16_t), &word, sizeof(word));
            }
            mInventoryCursor->Read(As<ifaces::cIGZIStream>(stream));
        }
        if (version < 0xb1) mData[0x39] = 0xff;

        if (version >= 0x71) {
            int16_t arrayCount = 0;
            stream->GetSint16(&arrayCount);
            if (arrayCount > 0) {
                const size_t total = static_cast<size_t>(arrayCount);
                const size_t fillCount = std::min(mObjectArrays.size(), total);
                for (size_t i = 0; i < fillCount; ++i) {
                    int16_t elemCount = 0;
                    stream->GetSint16(&elemCount);
                    TSObjectWordArray &array = mObjectArrays[i];
                    if (array.capacity() < kMinObjectArrayCapacity) array.reserve(kMinObjectArrayCapacity);
                    array.resize(static_cast<size_t>(static_cast<int32_t>(elemCount)));
                    for (int32_t j = 0; j < elemCount; ++j) stream->GetSint16(&array[static_cast<size_t>(j)]);
                }
                for (size_t i = fillCount; i < total; ++i) {
                    int16_t elemCount = 0;
                    stream->GetSint16(&elemCount);
                    for (int32_t j = 0; j < elemCount; ++j) {
                        int16_t skipped = 0;
                        stream->GetSint16(&skipped);
                    }
                }
            }

            int16_t cursorCount = 0;
            stream->GetSint16(&cursorCount);
            if (cursorCount > 0) {
                const size_t total = static_cast<size_t>(cursorCount);
                const size_t fillCount = std::min(mObjectArrayCursors.size(), total);
                for (size_t i = 0; i < fillCount; ++i) stream->GetSint16(&mObjectArrayCursors[i]);
                for (size_t i = fillCount; i < total; ++i) {
                    int16_t skipped = 0;
                    stream->GetSint16(&skipped);
                }
            }
        }
    }

    if (version == 0x8e || version == 0x8f) {
        int32_t skipped = 0;
        stream->GetSint32(&skipped);
    }
    if (version >= 0x8f) stream->GetSint32(reinterpret_cast<int32_t *>(&mUnidentified194));
    if (version >= 0x81) {
        int16_t stringCount = 0;
        stream->GetSint16(&stringCount);
        for (int32_t i = 0; i < stringCount; ++i) {
            cRZString text;
            stream->GetGZStr(&text);
            mStringSet->SetString(&text, static_cast<uint32_t>(i), -1);
        }
    }

    uint16_t secondaryFlags = 0;
    stream->GetUint16(&secondaryFlags);
    mSecondaryFlags = version < 0xab ? 0 : secondaryFlags;

    ifaces::GscObjectDefTable *const defTable = mContext->GetObjectDefTable();
    cITSTreeStack *const stack = static_cast<cITSTreeSim *>(this)->GetStack();
    stack->Read(stream, As<cITSObjectFolder>(defTable)->GetBehaviorFinder(), mObjectId);

    if (version >= 5) {
        const uint32_t personId = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(mObjectId)));
        if (version < 7) {
            stream->SetOwner(new cRZVariant(uint32_t{0}));
            As<cITSRelationshipTable>(self->GetUseCounters())
                ->ReadForPerson(As<ifaces::cIGZIStream>(stream), personId);
            stream->SetOwner(new cRZVariant(version));
        } else {
            As<cITSRelationshipTable>(self->GetUseCounters())
                ->ReadForPerson(As<ifaces::cIGZIStream>(stream), personId);
        }
    }
    if (version < 0xd) {
        mData[9] = 0;
        mData[10] = 0;
    }
    if (version < 0x22) {
        mData[0x10] = 0;
        mData[0x11] = 0;
    }
    ReadSlots(stream);
    if (version < 0x34) {
        mData[0x43] = static_cast<uint16_t>(self->GetSlotCount());
        mData[0x37] = static_cast<uint16_t>(self->GetContainerSlotCount());
    }

    if (version >= 0x1b && version <= 0x67) {
        int16_t skippedCount = 0;
        stream->GetSint16(&skippedCount);
        for (int32_t i = 0; i < skippedCount; ++i) {
            int16_t skipped = 0;
            stream->GetSint16(&skipped);
        }
    }

    if (version >= 0x93) {
        int16_t hasEffects = 0;
        stream->GetSint16(&hasEffects);
        if (hasEffects != 0) {
            HeldVirtualBase heldModel;
            if (self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, heldModel.Out())) {
                auto *const model = static_cast<nTSSG::cIObject *>(heldModel.Get());
                nTSSG::EffectManagerOf(model)->ReadRecords(stream);
            } else {
                HeldVirtualBase heldExt;
                GZCOM()->GetClassObject(
                    kEffectsExtensionClassId, nGZSceneGraph::cITSEffectsExtension::kIid, heldExt.Out());
                static_cast<nGZSceneGraph::cITSEffectsExtension *>(heldExt.Get())->ReadRecords(stream);
            }
        }
        if (version >= 0x95) ReadMaterialOverrides(stream);
        if (version >= 0x96) self->ReadAlarms(As<ifaces::cIGZIStream>(stream));
    } else if (version >= 0x65) {
        uint32_t unused = 0;
        int32_t descriptorCount = 0;
        stream->GetUint32(&unused);
        stream->GetSint32(&descriptorCount);
        for (int32_t i = 0; i < descriptorCount; ++i) {
            cRZAutoRefCount<cITSParticleEffectDescriptor> descriptor;
            GZCOM()->GetClassObject(
                cTSParticleEffectDescriptor::kClass, cTSParticleEffectDescriptor::kClass, descriptor.AsPPVoid());
            descriptor->Read(As<ifaces::cIGZIStream>(stream));
        }
    }

    if (As<ifaces::cITSObjectSelector>(mSelector) == defTable->GetXmtoSelector() &&
        (mInitFlags & kInitFlagMaterialObject) != 0) {
        int32_t skippedDword = 0;
        int16_t skippedWord = 0;
        for (int i = 0; i < 6; ++i) stream->GetSint32(&skippedDword);
        stream->GetSint16(&skippedWord);
    } else {
        self->SetAttribute(kOwnIdAttribute, mObjectId);
    }

    if (version >= 0xc0) {
        const uint16_t packed = mData[0x6b];
        self->LoadInteractionTable(static_cast<uint8_t>(packed), static_cast<uint8_t>(packed >> 8), 0);
    }

    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// ---- slot 286: WriteWithModel ----

bool cTSObject::WriteWithModel(cIGZOStream *stream, bool includeModel)
{
    if (!cTSObject::Write(As<ifaces::cIGZOStream>(stream))) return false;
    auto *const self = As<ifaces::cTSObject>(this);
    auto *const tables = static_cast<cITSDataTables *>(self->GetDataTables());
    tables->GetSerializable()->Write(As<ifaces::cIGZOStream>(stream));
    if (includeModel) {
        HeldVirtualBase heldModel;
        if (self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, heldModel.Out())) {
            auto *const model = static_cast<nTSSG::cIObject *>(heldModel.Get());
            if (!model->WriteState(As<ifaces::cIGZOStream>(stream))) return false;
        }
    }
    return true;
}

// ---- slot 287: ReadWithModel ----

bool cTSObject::ReadWithModel(cIGZIStream *stream, std::map<int16_t, int16_t> *idMap, bool includeModel,
                              int32_t version)
{
    const int16_t oldObjectId = static_cast<int16_t>(mObjectId);
    const bool readOk = cTSObject::Read(As<ifaces::cIGZIStream>(stream));
    (*idMap)[static_cast<int16_t>(mData[kObjectIdAttribute])] = oldObjectId;
    if (!readOk) return false;
    auto *const self = As<ifaces::cTSObject>(this);
    if (version >= kDataTablesReadMinVersion) {
        auto *const tables = static_cast<cITSDataTables *>(self->GetDataTables());
        tables->GetSerializable()->Read(As<ifaces::cIGZIStream>(stream));
        tables->SetDirty(1);
    }
    if (includeModel) {
        HeldVirtualBase heldModel;
        if (self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, heldModel.Out())) {
            auto *const model = static_cast<nTSSG::cIObject *>(heldModel.Get());
            if (!model->ReadState(As<ifaces::cIGZIStream>(stream), static_cast<uint32_t>(version))) return false;
        }
    }
    return true;
}
