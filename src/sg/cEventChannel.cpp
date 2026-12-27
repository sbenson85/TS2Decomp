#include "sg/cEventChannel.h"

#include "game/game.h"
#include "rz/RZAutoRef.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag last on the stack).
#pragma comment(linker, "/alternatename:_AN_cEventChannel_Constructor=??0cEventChannel@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidPersist = 0xbb11a53e, kIidChannel = 0xfb426c63;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

void StoreWord(void *at, uint32_t value) { std::memcpy(at, &value, 4); }

// The channel face as the searches reach it: its count (slot 13) and keys (slot 6), each a call through the face.
struct ChannelView {
    cIEventChannel *face;
    uint32_t Count() const { return face->Count(); }
    void *At(uint32_t i) const { return face->KeyAt(i); }
};

} // namespace

// 0x9e2520. The original's operator new throws on failure, so its null branch is dead; its unwind (the block freed)
// covers a constructor that cannot throw.
cIEventChannel *cEventChannel::Create() { return new cEventChannel; }

// 0x9e2590.
uint32_t cEventChannel::TypeId() { return kTypeId; }

// 0x9e2290.
cEventChannel::cEventChannel() : mOwner(nullptr) {}

// 0x9e2330.
cEventChannel::~cEventChannel() {}

// 0x9e2b00 (also the channel face's slot 0, after its thunk 0x9e2ad8). The persist iid answers the persist face, the
// channel iid the channel face; either way the persist face is AddRef'd (its slot 1). No out pointer: false. Any other
// iid: the key list's QueryInterface. The image also answers null for an object at 0; a C++ `this` is never null, so
// ours has no such branch (no caller can reach it).
bool cEventChannel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIidPersist) *ppv = static_cast<cIGZPersistSerializableReferent *>(this);
    else if (riid == kIidChannel) *ppv = static_cast<cIEventChannel *>(this);
    else return cEventKeyList::QueryInterface(riid, ppv);
    static_cast<cIGZPersistSerializableReferent *>(this)->AddRef();
    return true;
}

// The list's (the image's shared bodies).
uint32_t cEventChannel::AddRef() { return cEventKeyList::AddRef(); }
uint32_t cEventChannel::Release() { return cEventKeyList::Release(); }
cIGZUnknown *cEventChannel::KeyAt(uint32_t index) { return cEventKeyList::KeyAt(index); }
cIGZUnknown *cEventChannel::GetAt(uint32_t index) { return cEventKeyList::GetAt(index); }
void cEventChannel::RemoveAt(uint32_t index) { cEventKeyList::RemoveAt(index); }
void cEventChannel::EraseFrom(uint32_t index) { cEventKeyList::EraseFrom(index); }
void cEventChannel::Clear() { cEventKeyList::Clear(); }
int32_t cEventChannel::Find(cIGZUnknown *key, uint32_t start) { return cEventKeyList::Find(key, start); }
uint32_t cEventChannel::Count() { return cEventKeyList::Count(); }

void cEventChannel::Read(ifaces::cIGZPersistReader *reader) { ReadChannel(reader); }

// 0x9e2b90: the reader's type record (slot 26), then the key list's Read. The record's string is released at the end
// (and on unwind of the list's Read; not when the record read throws). Returns the release's result, or without a
// record string the list Read's.
uint32_t cEventChannel::ReadChannel(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result;
    try {
        result = cEventKeyList::ReadList(reader);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) result = info.mName->Release(); // receiver: cRZString
    return result;
}

// 0x9e2ce0: the type record: a new cRZString "cEventChannel", AddRef'd, the type id and version 1.
cPersistTypeInfo cEventChannel::GetTypeInfo()
{
    ::cRZString *const name = new ::cRZString("cEventChannel");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

void cEventChannel::Write(ifaces::cIGZPersistWriter *writer) { WriteChannel(writer); }

// 0x9e2db0: the type record written (slot 28; its string released after, and on unwind), then the key list's Write,
// whose result it returns.
uint32_t cEventChannel::WriteChannel(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cEventChannel::GetTypeInfo();
    try {
        writer->WriteTypeInfo(&info);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) info.mName->Release(); // receiver: cRZString
    return cEventKeyList::WriteList(writer);
}

// 0x9e2c80: 0 without an owner; else the owner (read again) asked through its own persist face (its vbtable word 1)
// for the same slot: the root up the owner chain.
void *cEventChannel::GetOwnerInfo()
{
    cIEventChannel *const channel = this;
    if (!channel->GetOwner()) return 0;
    uint8_t *const owner = static_cast<uint8_t *>(channel->GetOwner());
    const int32_t *const vbtable = *reinterpret_cast<const int32_t *const *>(owner + 4); // the owner's vbptr
    return reinterpret_cast<cIGZPersistSerializableReferent *>(owner + 4 + vbtable[1])->GetOwnerInfo();
}

// 0x9e23d0 (after its thunks 0x9e23b0 / 0x9e23bb): the key placed by its time (slot 11): appended (primary slot 1)
// when there are no keys or it is at or after the last key's time, else inserted (primary slot 2) before the first key
// whose time is after it (the scan unbounded: a time before the last one's ends it). Returns the slot's result.
uint32_t cEventChannel::PushBack(cIGZUnknown *key)
{
    const float time = event_channel::KeyTime(key);
    cIEventChannel *const face = this;
    const uint32_t n = face->Count();
    // GetAt through slot 7 here (the same body as slot 6).
    if (n == 0 || time >= event_channel::KeyTime(face->GetAt(n - 1))) return Append(key);
    uint32_t i = 0;
    while (time >= event_channel::KeyTime(face->GetAt(i))) ++i;
    return Insert(key, i);
}

// 0x9e24e0 (after its thunk 0x9e24d8, in one function; slots 14 and 15): the persist face. The image's null answer for
// an object at 0 is dropped (as QueryInterface's).
cIGZPersistSerializableReferent *cEventChannel::AsPersist() { return this; }
cIGZPersistSerializableReferent *cEventChannel::AsPersistConst() { return this; }

// 0x9d8f10 and 0x9d5513 (the image's, shared).
void cEventChannel::SetOwner(void *owner) { mOwner = owner; }
void *cEventChannel::GetOwner() { return mOwner; }

// 0x9e2a20 (after its thunk 0x9e2a12, in one function).
uint32_t cEventChannel::FirstAfter(float time, uint32_t start)
{
    return event_channel::FirstAfter(ChannelView{this}, time, start);
}

// 0x9e2980 (after its thunk 0x9e2977, in one function).
uint32_t cEventChannel::FirstAtOrAfter(float time, uint32_t start)
{
    return event_channel::FirstAtOrAfter(ChannelView{this}, time, start);
}

// 0x9e25c0 (after its thunk 0x9e25b8, in one function).
int32_t cEventChannel::FindValue(uint32_t value, int32_t start, bool reverse)
{
    return event_channel::FindValue(ChannelView{this}, value, start, reverse);
}

// 0x9e2670 (after its thunk 0x9e265b): the property `key`'s text equal to `text`, ignoring case (_stricmp).
int32_t cEventChannel::FindValueText(uint32_t value, const char *key, const char *text, int32_t start, bool reverse)
{
    return event_channel::FindValueProperty(ChannelView{this}, value, key, start, reverse,
                                            [&](const char *s) { return _stricmp(s, text) == 0; });
}

// 0x9e2800 (after its thunk 0x9e27eb): the property `key`'s text, as atoi reads it, equal to `number`.
int32_t cEventChannel::FindValueNumber(uint32_t value, const char *key, int32_t number, int32_t start, bool reverse)
{
    return event_channel::FindValueProperty(ChannelView{this}, value, key, start, reverse,
                                            [&](const char *s) { return std::atoi(s) == number; });
}

// ---- the hooks' adapters ----

namespace {
cEventChannel *FromPersist(void *face)
{
    return reinterpret_cast<cEventChannel *>(Bytes(face) - cEventChannel::kPersistOffset);
}
cEventChannel *FromChannel(void *face)
{
    return reinterpret_cast<cEventChannel *>(Bytes(face) - cEventChannel::kChannelOffset);
}
} // namespace

void __fastcall cEventChannelAdapters::Destruct(cEventChannel *self, void *)
{
    [[msvc::forceinline_calls]] self->cEventChannel::~cEventChannel();
}
// The flag 4 is not read.
cEventChannel *__fastcall cEventChannelAdapters::DeletingDestructor(cEventChannel *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cEventChannel::~cEventChannel();
    if (flags & 1) ::operator delete(self, cEventChannel::kSize);
    return self;
}
bool __fastcall cEventChannelAdapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromPersist(face)->cEventChannel::QueryInterface(riid, ppv);
}
uint32_t __fastcall cEventChannelAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromPersist(face)->cEventChannel::ReadChannel(reader);
}
SharedChannelTypeName *__fastcall cEventChannelAdapters::GetTypeInfo(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromPersist(face)->cEventChannel::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall cEventChannelAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromPersist(face)->cEventChannel::WriteChannel(writer);
}
void *__fastcall cEventChannelAdapters::OwnerRoot(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromPersist(face)->cEventChannel::GetOwnerInfo();
}
uint32_t __fastcall cEventChannelAdapters::AddKey(void *face, void *, cIGZUnknown *key)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::PushBack(key);
}
void *__fastcall cEventChannelAdapters::PersistFace(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::AsPersist();
}
uint32_t __fastcall cEventChannelAdapters::FirstAfter(void *face, void *, float time, uint32_t start)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::FirstAfter(time, start);
}
uint32_t __fastcall cEventChannelAdapters::FirstAtOrAfter(void *face, void *, float time, uint32_t start)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::FirstAtOrAfter(time, start);
}
int32_t __fastcall cEventChannelAdapters::FindValue(void *face, void *, uint32_t value, int32_t start, bool reverse)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::FindValue(value, start, reverse);
}
int32_t __fastcall cEventChannelAdapters::FindValueText(void *face, void *, uint32_t value, const char *key,
                                                        const char *text, int32_t start, bool reverse)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::FindValueText(value, key, text, start, reverse);
}
int32_t __fastcall cEventChannelAdapters::FindValueNumber(void *face, void *, uint32_t value, const char *key,
                                                          int32_t number, int32_t start, bool reverse)
{
    [[msvc::forceinline_calls]] return FromChannel(face)->cEventChannel::FindValueNumber(value, key, number, start,
                                                                                         reverse);
}

} // namespace nGZSceneDBAnim
