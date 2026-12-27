#include "ts/cTSFamilyRelationship.h"

#include "game/vtable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZVariant.h"
#include "ts/CountedRef.h"

#include <new>

cTSFamilyRelationship *cTSFamilyRelationship::Create() { return new cTSFamilyRelationship; }

// ---- cIGZUnknown ----

bool cTSFamilyRelationship::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kInterfaceId:
    case 1: *out = static_cast<cITSFamilyRelationship *>(this); break;
    case kPersistResourceId: *out = static_cast<cIGZPersistResource *>(this); break;
    case kSerializableId: *out = static_cast<cIGZSerializable *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cTSFamilyRelationship::AddRef() { return ++mRefCount; }

uint32_t cTSFamilyRelationship::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- cIGZPersistResource ----

bool cTSFamilyRelationship::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

bool cTSFamilyRelationship::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSFamilyRelationship::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSFamilyRelationship::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

// ---- cITSFamilyRelationship ----

// 0x4f2d50: the sim of the first tie of a type.
bool cTSFamilyRelationship::GetTie(int32_t type, uint16_t *outSim)
{
    auto found = mTies.find(type);
    if (found == mTies.end()) return false;
    if (outSim) *outSim = found->second;
    return true;
}

// 0x4f2d00: the type of the first tie to a sim (no null check of outType).
bool cTSFamilyRelationship::GetTieType(uint16_t sim, int32_t *outType)
{
    for (auto it = mTies.begin(); it != mTies.end(); ++it) {
        if (it->second == sim) {
            *outType = it->first;
            return true;
        }
    }
    return false;
}

// 0x4f2c90: appends the child sims to out (not cleared first); true if out is then non-empty.
bool cTSFamilyRelationship::GetChildren(SimIdVector *out)
{
    if (!out) return false;
    for (auto it = mTies.begin(); it != mTies.end(); ++it) {
        if (it->first == kFamilyTieChild) out->push_back(it->second);
    }
    return !out->empty();
}

// 0x4f2e10: as GetChildren for the siblings.
bool cTSFamilyRelationship::GetSiblings(SimIdVector *out)
{
    if (!out) return false;
    for (auto it = mTies.begin(); it != mTies.end(); ++it) {
        if (it->first == kFamilyTieSibling) out->push_back(it->second);
    }
    return !out->empty();
}

// 0x4f3cd0: lists (children, siblings) get the sim added unless it is already there; the other types replace the sim.
bool cTSFamilyRelationship::SetTie(int32_t type, uint16_t sim)
{
    if (type == kFamilyTieChild || type == kFamilyTieSibling) {
        for (auto it = mTies.begin(); it != mTies.end(); ++it) {
            if (it->first == type && it->second == sim) return false;
        }
    } else {
        auto found = mTies.find(type);
        if (found != mTies.end()) {
            found->second = sim;
            return true;
        }
    }
    const FamilyTieMap::value_type tie(type, sim);
    mTies.insert(tie);
    return true;
}

// 0x4f37e0: erases the first tie to a sim.
bool cTSFamilyRelationship::RemoveSim(uint16_t sim)
{
    for (auto it = mTies.begin(); it != mTies.end(); ++it) {
        if (it->second == sim) {
            mTies.erase(it);
            return true;
        }
    }
    return false;
}

// 0x4f3840: erases ONE tie of the type even when several share it.
bool cTSFamilyRelationship::RemoveTie(int32_t type)
{
    auto found = mTies.find(type);
    if (found == mTies.end()) return false;
    mTies.erase(found);
    return true;
}

// 0x4f3a90: the source's stream reader, read through the serializable face.
bool cTSFamilyRelationship::ReadFrom(cIGZUnknown *source)
{
    void *reader = nullptr;
    if (!source->QueryInterface(kStreamReaderId, &reader)) return false;
    fx::CountedRef<cIGZUnknown> stream;
    stream.Adopt(static_cast<cIGZUnknown *>(reader));
    return GetSerializable()->Read(As<ifaces::cIGZIStream>(stream.Get()));
}

// 0x4f3b90: the target's stream writer, written through the serializable face.
bool cTSFamilyRelationship::WriteTo(cIGZUnknown *target)
{
    void *writer = nullptr;
    if (!target->QueryInterface(kStreamWriterId, &writer)) return false;
    fx::CountedRef<cIGZUnknown> stream;
    stream.Adopt(static_cast<cIGZUnknown *>(writer));
    return GetSerializable()->Write(As<ifaces::cIGZOStream>(stream.Get()));
}

// ---- cIGZSerializable ----

// 0x4f3dc0: version, metadata, count, then (type u32, sim u16) per tie. Never reports a stream error.
bool cTSFamilyRelationship::Write(ifaces::cIGZOStream *stream)
{
    stream->SetUint32(kWriteVersion);
    stream->SetMetadata(new cRZVariant(uint32_t(kWriteVersion)));
    stream->SetUint32(static_cast<uint32_t>(mTies.size()));
    for (const auto &[type, sim] : mTies) {
        stream->SetUint32(type);
        stream->SetUint16(sim);
    }
    return true;
}

// 0x4f2f80: version (ignored), count, then (type u32, sim u16) per tie, added to what is there. Never clears the map or
// checks the stream; a failed read keeps the previous values.
bool cTSFamilyRelationship::Read(ifaces::cIGZIStream *stream)
{
    uint32_t version = 0, count = 0;
    stream->GetUint32(&version);
    stream->GetUint32(&count);
    uint32_t type = 0;
    uint16_t sim = 0;
    for (uint32_t i = 0; i < count; ++i) {
        stream->GetUint32(&type);
        stream->GetUint16(&sim);
        mTies.emplace(static_cast<int32_t>(type), sim);
    }
    return true;
}

// ---- adapters (the RVA hooks) ----

using Adapters = cTSFamilyRelationshipAdapters;

cTSFamilyRelationship *__fastcall Adapters::Construct(void *memory, void *) { return ::new (memory) cTSFamilyRelationship; }
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}
uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}
bool __fastcall Adapters::GetTie(Self *self, void *, int32_t type, uint16_t *outSim)
{
    [[msvc::forceinline_calls]] return self->Self::GetTie(type, outSim);
}
bool __fastcall Adapters::GetTieType(Self *self, void *, uint16_t sim, int32_t *outType)
{
    [[msvc::forceinline_calls]] return self->Self::GetTieType(sim, outType);
}
bool __fastcall Adapters::GetChildren(Self *self, void *, SimIdVector *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetChildren(out);
}
bool __fastcall Adapters::GetSiblings(Self *self, void *, SimIdVector *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetSiblings(out);
}
bool __fastcall Adapters::SetTie(Self *self, void *, int32_t type, uint16_t sim)
{
    [[msvc::forceinline_calls]] return self->Self::SetTie(type, sim);
}
bool __fastcall Adapters::RemoveSim(Self *self, void *, uint16_t sim)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveSim(sim);
}
bool __fastcall Adapters::RemoveTie(Self *self, void *, int32_t type)
{
    [[msvc::forceinline_calls]] return self->Self::RemoveTie(type);
}
bool __fastcall Adapters::ReadFrom(Self *self, void *, cIGZUnknown *source)
{
    [[msvc::forceinline_calls]] return self->Self::ReadFrom(source);
}
bool __fastcall Adapters::WriteTo(Self *self, void *, cIGZUnknown *target)
{
    [[msvc::forceinline_calls]] return self->Self::WriteTo(target);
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
