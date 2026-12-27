#include "ts/cTSEffectsResource.h"

#include "game/game.h"
#include "game/original.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSParticlesDescription.h"

#include <bit>
#include <cstring>
#include <new>

// cTSEffectsResource (lane IT). Calls into code nobody has replaced yet go through OriginalFunction (the status entries list
// them).

namespace {

// The text the reads go through (the original's is a function-local static shared by Read and 0xbd8a70; a string read that
// fails leaves the previous text in it, which both keep).
cRZString &ReadBuffer()
{
    struct Buffer {
        cRZString text;
        Buffer() { text.Construct(); } // the cRZString vtable, empty, count 0
    };
    static Buffer buffer;
    return buffer.text;
}

// The description factories by table (type - 1): each news its cTSCompDescriptionBaseT<D, type> (all ours: the particle
// kinds in src/ts/cTSParticlesDescription.h, the others in src/ts/cTSCompDescription.h).
cITSComponentDescription *CreateDescription(uint32_t table)
{
    switch (table) {
    case 0: return cTSParticlesComponentDescription::Create();     // particles (0xbe7ba0)
    case 1: return cTSMetaParticlesComponentDescription::Create(); // meta particles (0xbf1a70)
    case 2: return cTSDecalComponentDescription::Create();
    case 3: return cTSBrushComponentDescription::Create();
    case 4: return cTSScrubberComponentDescription::Create();
    case 5: return cTSSequenceComponentDescription::Create();
    case 6: return cTSSoundComponentDescription::Create();
    case 7: return cTSCameraComponentDescription::Create();
    case 8: return cTSGameComponentDescription::Create();
    case 9: return cTSModelComponentDescription::Create();
    case 10: return cTSScreenComponentDescription::Create();
    case 11: return cTSWaterComponentDescription::Create();
    default: return cTSLightComponentDescription::Create();
    }
}

} // namespace

// The same buffer for the description serializers (src/ts/cTSCompDescription.cpp), as the originals share theirs.
cRZString &EffectsReadBuffer()
{
    return ReadBuffer();
}

// ---- construction ----

// 0xbd2ba0: the collection, the persist resource, the name and the string list empty.
cTSEffectsResource::cTSEffectsResource() = default;

// 0xbd2da0: the string list, the name, then the persist resource and the collection.
cTSEffectsResource::~cTSEffectsResource() = default;

// 0xbd2f90 (cdecl)
cTSEffectsResource *cTSEffectsResource::Create()
{
    return new (std::nothrow) cTSEffectsResource;
}

// ---- cIGZUnknown ----

// 0xbd3090 (ret 8): the collection's id gives +4, the resource's +0 (both counted through slot 1); anything else is the
// persist face's (1 and its id give +0x78).
bool cTSEffectsResource::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cTSEffectsCollection::kInterfaceId) {
        *out = static_cast<cTSEffectsCollection *>(this);
        AddRef();
        return true;
    }
    if (riid == kInterfaceId) {
        *out = static_cast<cITSEffectsResource *>(this);
        AddRef();
        return true;
    }
    return cGZPersistResource::QueryInterface(riid, out);
}

// 0xbd2ea0 / 0xbd4010: the persist face's count (atomic).
uint32_t cTSEffectsResource::AddRef()
{
    return cGZPersistResource::AddRef();
}

uint32_t cTSEffectsResource::Release()
{
    return cGZPersistResource::Release();
}

// ---- cITSEffectsResource ----

// 0xbd4190 (ret 4)
void cTSEffectsResource::SetName(const char *name)
{
    mName.assign(name, std::strlen(name));
}

// 0xbd3070
const char *cTSEffectsResource::GetName()
{
    return mName.c_str();
}

// 0xbd2ec0 (ret 4): the collection's merge.
void cTSEffectsResource::MergeInto(cTSEffectsCollection *target)
{
    cTSEffectsCollection::MergeInto(target);
}

namespace {

// 0xbf9b00 (cdecl): a component; before version 3 (the stream's metadata, slot 20, its slot 74) the debug value and mask are
// 16-bit. The rotation goes column by column (0x1a5910).
void ReadComponent(cIGZIStream *stream, EffectComponent &component)
{
    // The metadata is a cRZVariant holding the resource's version.
    const uint16_t version = *stream->GetOwner()->AsUint16Ref();
    ReadParticleText(stream, &component.mName);
    uint8_t type = 0;
    fxdesc::GetUint8(stream, &type);
    component.mType = type;
    uint32_t word = 0;
    fxdesc::GetUint32(stream, &word);
    component.mComponentFlags = word & 0x3f;
    fxdesc::GetUint8(stream, &component.mPlacement.flags);
    fx::EffectsTransform &placement = component.mPlacement;
    fxdesc::GetFloat(stream, &placement.scale);
    for (int column = 0; column < 3; ++column)
        for (int row = 0; row < 3; ++row) fxdesc::GetFloat(stream, &placement.m[row][column]);
    auto translation = std::bit_cast<fxdesc::Vector3>(placement.translation);
    fxdesc::GetVector3(stream, &translation);
    placement.translation = std::bit_cast<fx::Vector3>(translation);
    fxdesc::GetUint8(stream, &component.mMinDetail);
    fxdesc::GetUint8(stream, &component.mMaxDetail);
    for (int i = 0; i < 6; ++i) fxdesc::GetFloat(stream, &component.mBlend[i]);
    if (version < 3) {
        uint16_t half = 0;
        fxdesc::GetUint16(stream, &half);
        component.mDebugValue = half;
        fxdesc::GetUint16(stream, &half);
        component.mDebugMask = half;
    } else {
        fxdesc::GetUint32(stream, &component.mDebugValue);
        fxdesc::GetUint32(stream, &component.mDebugMask);
    }
    fxdesc::GetUint16(stream, &component.mChoiceGroup);
    fxdesc::GetUint16(stream, &component.mChoiceWeight);
    fxdesc::GetFloat(stream, &component.mWeight);
    stream->GetSint32(&component.mIndex);
}

// 0xbf9c60 (cdecl): the reverse, the two words always 32-bit (0x1a5950 the rotation).
void WriteComponent(cIGZOStream *stream, const EffectComponent &component)
{
    stream->SetRZCharStr(component.mName.c_str());
    fxdesc::PutUint8(stream, static_cast<uint8_t>(component.mType));
    stream->SetUint32(component.mComponentFlags);
    fxdesc::PutUint8(stream, component.mPlacement.flags);
    const fx::EffectsTransform &placement = component.mPlacement;
    fxdesc::PutFloat(stream, placement.scale);
    for (int column = 0; column < 3; ++column)
        for (int row = 0; row < 3; ++row) fxdesc::PutFloat(stream, placement.m[row][column]);
    fxdesc::PutVector3(stream, std::bit_cast<fxdesc::Vector3>(placement.translation));
    fxdesc::PutUint8(stream, component.mMinDetail);
    fxdesc::PutUint8(stream, component.mMaxDetail);
    for (int i = 0; i < 6; ++i) fxdesc::PutFloat(stream, component.mBlend[i]);
    stream->SetUint32(component.mDebugValue);
    stream->SetUint32(component.mDebugMask);
    stream->SetUint16(component.mChoiceGroup);
    stream->SetUint16(component.mChoiceWeight);
    fxdesc::PutFloat(stream, component.mWeight);
    stream->SetSint32(component.mIndex);
}

} // namespace

// 0xbf9da0: the flags (17 bits), the variant, the first parameter (16-bit before version 3), two more, a vector pair, the
// components, resized to their count.
__declspec(noinline) void cTSEffectsResource::ReadEffect(cIGZIStream *stream, uint32_t version, EffectEntry *entry)
{
    uint32_t word = 0;
    stream->GetUint32(&word);
    entry->mFlags = word & 0x1ffff;
    stream->GetUint16(&entry->mVariant);
    if (static_cast<int32_t>(version) < 3) {
        uint16_t half = 0;
        stream->GetUint16(&half);
        entry->mParams[0] = half;
    } else {
        stream->GetUint32(&entry->mParams[0]);
    }
    stream->GetUint32(&entry->mParams[1]);
    stream->GetUint32(&entry->mParams[2]);
    auto range = std::bit_cast<fxdesc::Vector2>(entry->GetDistanceRange());
    fxdesc::GetVector2(stream, &range);
    entry->SetDistanceRange({range.x, range.y});
    uint32_t count = 0;
    stream->GetUint32(&count);
    entry->mComponents.resize(count);
    for (uint32_t i = 0; i < count; ++i) ReadComponent(stream, entry->mComponents[i]);
}

// 0xbf9ee0: the reverse (the first parameter always 32-bit).
__declspec(noinline) void cTSEffectsResource::WriteEffect(cIGZOStream *stream, const EffectEntry *entry)
{
    stream->SetUint32(entry->mFlags);
    stream->SetUint16(entry->mVariant);
    stream->SetUint32(entry->mParams[0]);
    stream->SetUint32(entry->mParams[1]);
    stream->SetUint32(entry->mParams[2]);
    fxdesc::PutVector2(stream, std::bit_cast<fxdesc::Vector2>(entry->GetDistanceRange()));
    const uint32_t count = static_cast<uint32_t>(entry->mComponents.size());
    stream->SetUint32(count);
    for (uint32_t i = 0; i < count; ++i) WriteComponent(stream, entry->mComponents[i]);
}

// 0xbd41c0 (ret 4): version 0, the 13 description tables (count, then each description's slot 5); version 3, the effects
// (0xbf9ee0 each); the name index in list order ending with "end" and -1; the aliases; version 0, the triggers.
bool cTSEffectsResource::Write(cIGZOStream *stream)
{
    stream->SetUint16(0);
    for (uint32_t t = 0; t < kTypeCount; ++t) {
        const std::vector<EffectDescriptionRef> &descriptions = mTables[t].mDescriptions;
        stream->SetUint32(static_cast<uint32_t>(descriptions.size()));
        for (uint32_t i = 0; i < descriptions.size(); ++i) {
            cITSComponentDescription *description = descriptions[i].Get();
            description->Write(stream);
        }
    }
    stream->SetUint16(3);
    stream->SetUint32(static_cast<uint32_t>(mEffects.size()));
    for (uint32_t i = 0; i < mEffects.size(); ++i)
        WriteEffect(stream, &mEffects[i]);
    for (auto it = mEffectsByName.begin(); it != mEffectsByName.end(); ++it) {
        stream->SetRZCharStr(it->first.c_str());
        stream->SetUint32(it->second);
    }
    stream->SetRZCharStr("end");
    stream->SetUint32(0xffffffffu);
    stream->SetUint32(static_cast<uint32_t>(mMessageAliases.size()));
    for (uint32_t i = 0; i < mMessageAliases.size(); ++i) {
        const EffectMessageAlias &alias = mMessageAliases[i];
        stream->SetRZCharStr(alias.mEffect.c_str());
        stream->SetUint32(alias.mFirst);
        stream->SetUint32(alias.mSecond);
    }
    stream->SetUint16(0);
    stream->SetUint32(static_cast<uint32_t>(mMessageTriggers.size()));
    for (uint32_t i = 0; i < mMessageTriggers.size(); ++i) WriteEffectTrigger(stream, &mMessageTriggers[i]);
    return true;
}

// 0xbd30f0 (ret 4): the reverse of Write. A first version other than 0 fails before anything is read. Each table is resized
// to its count and every entry replaced by a new description of the table's type that reads itself (slot 4); the second
// version goes to the stream as its metadata (a cRZVariant of it); the effects are read by 0xbf9da0 with it; the name index
// is read until "end" with -1 (entries added to the map); the aliases; the third version is the triggers'.
bool cTSEffectsResource::Read(cIGZIStream *stream)
{
    uint16_t version = 0;
    stream->GetUint16(&version);
    if (version != 0) return false;
    for (uint32_t t = 0; t < kTypeCount; ++t) {
        std::vector<EffectDescriptionRef> &descriptions = mTables[t].mDescriptions;
        uint32_t count = 0;
        stream->GetUint32(&count);
        descriptions.resize(count);
        for (uint32_t i = 0; i < descriptions.size(); ++i) {
            cITSComponentDescription *created = CreateDescription(t);
            descriptions[i] = created;
            cITSComponentDescription *description = descriptions[i].Get();
            description->Read(stream);
        }
    }
    stream->GetUint16(&version);
    stream->SetOwner(new cRZVariant(version)); // the version the components read back
    uint32_t count = 0;
    stream->GetUint32(&count);
    mEffects.resize(count);
    for (uint32_t i = 0; i < mEffects.size(); ++i)
        ReadEffect(stream, version, &mEffects[i]);
    for (;;) {
        cRZString &text = ReadBuffer();
        stream->GetGZStr(&text);
        std::string name(text.mString);
        uint32_t index = 0;
        stream->GetUint32(&index);
        if (name == "end" && index == 0xffffffffu) break;
        const std::pair<std::string, uint32_t> entry(name, index);
        mEffectsByName.emplace(entry);
    }
    stream->GetUint32(&count);
    mMessageAliases.resize(count);
    for (uint32_t i = 0; i < mMessageAliases.size(); ++i) {
        EffectMessageAlias &alias = mMessageAliases[i];
        cRZString &text = ReadBuffer();
        stream->GetGZStr(&text);
        if (&alias.mEffect != &text.mString) alias.mEffect.assign(text.mString.c_str(), text.mString.size());
        stream->GetUint32(&alias.mFirst);
        stream->GetUint32(&alias.mSecond);
    }
    stream->GetUint16(&version);
    stream->GetUint32(&count);
    mMessageTriggers.resize(count);
    for (uint32_t i = 0; i < mMessageTriggers.size(); ++i) ReadEffectTrigger(stream, version, &mMessageTriggers[i]);
    return true;
}

// 0xbd3050
uint32_t cTSEffectsResource::GetClassId()
{
    return kClassId;
}

// ---- the trigger serializers ----

// 0xbd8dc0 (cdecl)
void WriteEffectTrigger(cIGZOStream *stream, const EffectMessageTrigger *trigger)
{
    stream->SetUint32(trigger->mMessage);
    stream->SetRZCharStr(trigger->mEffect.c_str());
}

// 0xbd8a70 (cdecl)
void ReadEffectTrigger(cIGZIStream *stream, uint32_t, EffectMessageTrigger *trigger)
{
    stream->GetUint32(&trigger->mMessage);
    cRZString &text = ReadBuffer();
    stream->GetGZStr(&text);
    if (&trigger->mEffect != &text.mString) trigger->mEffect.assign(text.mString.c_str(), text.mString.size());
}

// ---- adapters (RVA hooks) ----

using Adapters = cTSEffectsResourceAdapters;
using Res = cTSEffectsResource;

Res *__fastcall Adapters::Construct(Self *memory, void *)
{
    return ::new (memory) Res;
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    self->Res::~Res();
}

#define IT_ADAPT(ret, name, params, args)                                                                                   \
    ret __fastcall Adapters::name params { [[msvc::forceinline_calls]] return self->Res::name args; }

IT_ADAPT(void, SetName, (Self * self, void *, const char *name), (name))
IT_ADAPT(uint32_t, GetClassId, (Self * self, void *), ())
#undef IT_ADAPT
