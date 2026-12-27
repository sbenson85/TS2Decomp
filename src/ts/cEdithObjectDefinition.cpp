#include "ts/cEdithObjectDefinition.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <algorithm>
#include <iterator>

cEdithObjectDefinition::cEdithObjectDefinition() = default;

cEdithObjectDefinition::~cEdithObjectDefinition() = default;

bool cEdithObjectDefinition::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cEdithObjectDefinition::AddRef()
{
    return ++mRefCount;
}

uint32_t cEdithObjectDefinition::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

int32_t cEdithObjectDefinition::GetField(uint32_t index)
{
    int32_t value = 0;
    TryGetField(index, &value);
    return value;
}

bool cEdithObjectDefinition::TryGetField(uint32_t index, int32_t *out)
{
    *out = -1;
    if (index < kWordFieldCount) {
        *out = mWordFields[index];
        return true;
    }
    if (index >= kFirstWideField && index - kFirstWideField < kWideFieldCount) {
        *out = *mWideFields[index - kFirstWideField];
        return true;
    }
    return false;
}

int32_t cEdithObjectDefinition::GetWordField(uint32_t index)
{
    if (index - kFirstWideField < kWideFieldCount) return -1;
    return GetField(index);
}

bool cEdithObjectDefinition::SetField(uint32_t index, int32_t value)
{
    if (index < kWordFieldCount) {
        mWordFields[index] = static_cast<int16_t>(value);
        return true;
    }
    if (index >= kFirstWideField && index - kFirstWideField < kWideFieldCount) {
        *mWideFields[index - kFirstWideField] = value;
        return true;
    }
    return false;
}

void *cEdithObjectDefinition::GetFieldAddress(uint32_t index)
{
    if (index >= kFirstWideField) {
        return index - kFirstWideField < kWideFieldCount ? mWideFields[index - kFirstWideField] : nullptr;
    }
    switch (index) {
    // The high words of the wide pairs (the low words are fields 0, 0xe, 0x15, 0x17, 0x1d, 0x34, 0x40, 0x46, 0x48, 0x5c):
    // the pair's address.
    case 0x01: case 0x0f: case 0x16: case 0x18: case 0x1e: case 0x35: case 0x41: case 0x47: case 0x49: case 0x5d:
        return GetFieldAddress(index - 1);
    }
    if (index < kWordFieldCount) return &mWordFields[index];
    return nullptr;
}

bool cEdithObjectDefinition::IsSingleTile()
{
    return mWordFields[kFieldMultiTileMasterId] == 0;
}

bool cEdithObjectDefinition::IsMultiTileLead()
{
    return !IsSingleTile() && mWordFields[kFieldMultiTileSubIndex] == -1;
}

void cEdithObjectDefinition::GetMultiTileSubIndex(int32_t *high, int32_t *low)
{
    const int32_t subIndex = mWordFields[kFieldMultiTileSubIndex];
    *high = subIndex >> 8;
    *low = subIndex & 0xff;
}

int32_t cEdithObjectDefinition::MakeMultiTileSubIndex(int32_t high, int32_t low)
{
    return (high << 8) | static_cast<uint8_t>(low);
}

bool cEdithObjectDefinition::HasMiscFlag1()
{
    return (mWordFields[kFieldMiscFlags] & 1) != 0;
}

bool cEdithObjectDefinition::HasMiscFlag2()
{
    return (mWordFields[kFieldMiscFlags] & 2) != 0;
}

bool cEdithObjectDefinition::GetName(cIGZString *out)
{
    out->Copy(mName);
    return true;
}

void cEdithObjectDefinition::SetName(const cIGZString &name)
{
    static_cast<cIGZString &>(mName).Copy(name);
}

bool cEdithObjectDefinition::Write(ifaces::cIGZOStream *stream)
{
    const uint32_t nameBytes = std::min(mName.Strlen(), kRecordNameBytes);
    stream->SetVoid(mName.ToChar(), nameBytes);
    for (uint32_t i = nameBytes; i < kRecordNameBytes; ++i) stream->SetUint8(0);
    stream->SetSint32(kVersion);
    stream->SetVoid(&mWordFields[kFirstRecordField], sizeof mWordFields - kFirstRecordField * sizeof mWordFields[0]);
    stream->SetGZStr(&mName);
    return true;
}

bool cEdithObjectDefinition::Read(ifaces::cIGZIStream *stream)
{
    constexpr uint32_t kRecordBytes = sizeof mWordFields - kFirstRecordField * sizeof mWordFields[0];
    constexpr uint32_t kOldestRecordBytes = 0x9c;

    char name[kRecordNameBytes] = {};
    stream->GetVoid(name, kRecordNameBytes);
    name[kRecordNameBytes - 1] = '\0';
    mName = name;

    int32_t version = 0; // DEVIATION(init): 0x41b7dc hands the stream an unset local
    stream->GetSint32(&version);
    *mWideFields[0] = version;
    if (version == kOldestVersion) {
        std::fill(std::begin(mWordFields) + kFirstRecordField, std::end(mWordFields), int16_t(0));
        stream->GetVoid(&mWordFields[kFirstRecordField], kOldestRecordBytes);
    } else if (version > kOldestVersion && version <= kVersion) {
        stream->GetVoid(&mWordFields[kFirstRecordField], kRecordBytes);
    }

    if (version < 0x8c) SetField(kValidPacksField, 1);
    if (version < 0x8d) {
        SetField(kPlacementFlagsField, 0);
        SetField(kPlacementFlags2Field, 0);
    }
    return true;
}

bool cTSPersistObjectDefinition::Create(uint32_t riid, void **out)
{
    const cRZAutoRefCount<cEdithObjectDefinition> definition(new cTSPersistObjectDefinition);
    return definition->QueryInterface(riid, out);
}

bool cTSPersistObjectDefinition::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    if (riid == kPersistResourceIid) {
        face = static_cast<cIGZPersistResource *>(this);
    } else if (riid == kSerializableIid) {
        face = static_cast<cIGZSerializable *>(this);
    } else {
        return cEdithObjectDefinition::QueryInterface(riid, out);
    }
    *out = face;
    static_cast<cEdithObjectDefinition *>(this)->AddRef();
    return true;
}
