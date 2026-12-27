#include "sg/cEventChannelConstProxy.h"

#include "rz/cRZString.h"
#include "sg/AnimChannels.h" // cEventKeyConst
#include "sg/cAnimResourceConst.h"

#include <cstdlib>
#include <cstring>

#pragma comment(linker, "/alternatename:_AN_cEventChannelConstProxy_Constructor=" \
                        "??0cEventChannelConstProxy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidUnknown = 1, kIidSerializable = 0x5b0aaa74, kIidEventKeyList = 0xbb427bfe,
                   kIidChannel = 0xfb426c63;
constexpr uint32_t kRecordSize = 14; // a cEventKeyConst in the image, without the compiler's tail padding

// What the searches shared with cEventChannel read: the channel's own count and keys.
struct ChannelView {
    cIEventChannel *channel;
    uint32_t Count() const { return channel->Count(); }
    void *At(uint32_t index) const { return channel->KeyAt(index); }
};

} // namespace

cEventChannelConstProxy::cEventChannelConstProxy() = default;

// 0xa29810: cIGZUnknown (iids 1 and 0x5b0aaa74), the key list's and the channel's iids answer this, AddRef'd. No out
// pointer, or any other iid: false.
bool cEventChannelConstProxy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown && riid != kIidSerializable && riid != kIidEventKeyList && riid != kIidChannel) return false;
    *ppv = this;
    AddRef();
    return true;
}

// The channel lives in its owner's image block: it is not counted, and the editing slots and persistence do nothing
// (the image's shared bodies: `mov eax, 1; ret` and `ret 4`).
uint32_t cEventChannelConstProxy::AddRef() { return 1; }
uint32_t cEventChannelConstProxy::Release() { return 1; }
void cEventChannelConstProxy::Read(ifaces::cIGZPersistReader *) {}
void cEventChannelConstProxy::Write(ifaces::cIGZPersistWriter *) {}
// The image's body leaves eax untouched; ours returns 0 because no caller reads the value.
uint32_t cEventChannelConstProxy::PushBack(cIGZUnknown *) { return 0; }
void cEventChannelConstProxy::RemoveAt(uint32_t) {}
void cEventChannelConstProxy::EraseFrom(uint32_t) {}
void cEventChannelConstProxy::Clear() {}
cIGZPersistSerializableReferent *cEventChannelConstProxy::AsPersist() { return nullptr; }
cIGZPersistSerializableReferent *cEventChannelConstProxy::AsPersistConst() { return nullptr; }
void cEventChannelConstProxy::SetOwner(void *) {}

// 0xa29870: a new cRZString "cEventChannelConstProxy" (AddRef'd), the type id and version 1.
cPersistTypeInfo cEventChannelConstProxy::GetTypeInfo()
{
    cRZString *const name = new cRZString("cEventChannelConstProxy");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

// 0xa29340: the record at `index` (not checked).
cIGZUnknown *cEventChannelConstProxy::KeyAt(uint32_t index)
{
    return reinterpret_cast<cEventKeyConst *>(mOwner->mEventKeys + index * kRecordSize);
}
cIGZUnknown *cEventChannelConstProxy::GetAt(uint32_t index) { return cEventChannelConstProxy::KeyAt(index); }

// 0xa29360: the first index from `start` (signed) whose record is `key` (the same pointer), or -1.
int32_t cEventChannelConstProxy::Find(cIGZUnknown *key, uint32_t start)
{
    const int32_t count = int32_t(Count());
    for (int32_t i = int32_t(start); i < count; ++i)
        if (KeyAt(uint32_t(i)) == key) return i;
    return -1;
}

// 0xa29800.
uint32_t cEventChannelConstProxy::Count() { return mOwner->mHeader->eventKeyCount; }

// The owner's animation face (null without an owner).
void *cEventChannelConstProxy::GetOwner() { return static_cast<cIAnimResourceConst *>(mOwner); }

// 0xa29780.
uint32_t cEventChannelConstProxy::FirstAfter(float time, uint32_t start)
{
    return event_channel::FirstAfter(ChannelView{this}, time, start);
}

// 0xa29700.
uint32_t cEventChannelConstProxy::FirstAtOrAfter(float time, uint32_t start)
{
    return event_channel::FirstAtOrAfter(ChannelView{this}, time, start);
}

// 0xa293b0.
int32_t cEventChannelConstProxy::FindValue(uint32_t value, int32_t start, bool reverse)
{
    return event_channel::FindValue(ChannelView{this}, value, start, reverse);
}

// 0xa29440: as the channel's (_stricmp of the property's text).
int32_t cEventChannelConstProxy::FindValueText(uint32_t value, const char *key, const char *text, int32_t start,
                                               bool reverse)
{
    return event_channel::FindValueProperty(ChannelView{this}, value, key, start, reverse,
                                            [&](const char *s) { return _stricmp(s, text) == 0; });
}

// 0xa295a0: as the channel's (atoi of the property's text).
int32_t cEventChannelConstProxy::FindValueNumber(uint32_t value, const char *key, int32_t number, int32_t start,
                                                 bool reverse)
{
    return event_channel::FindValueProperty(ChannelView{this}, value, key, start, reverse,
                                            [&](const char *s) { return std::atoi(s) == number; });
}

// The animation's root face (null without an owner).
void *cEventChannelConstProxy::GetOwnerInfo() { return static_cast<nGZSceneGraph::cISGResource *>(mOwner); }

} // namespace nGZSceneDBAnim
