#include "sg/cAnimTarget.h"

#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIKChain.h"
#include "sg/cSharedChannel.h"

#include <cstring>

#pragma comment(linker, "/alternatename:_AN_cAnimTarget_Constructor=??0cAnimTarget@nGZSceneDBAnim@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cAnimTarget_Destructor=??1cAnimTarget@nGZSceneDBAnim@@UAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kIidUnknown = 1, kIidSerializable = 0x5b0aaa74, kIidConstTarget = 0xbb11a53e;
constexpr uint32_t kIidChannel = 0xfb01a840, kIidChain = 0x1d55b138; // what Read asks the reader for
} // namespace

cAnimTarget::cAnimTarget() = default;
cAnimTarget::~cAnimTarget() = default;

// 0xa0df40. The original's operator new throws on failure, so its null branches are dead.
cIAnimTarget *cAnimTarget::Create() { return new cAnimTarget; }

// 0xa0e2e0: cIGZUnknown (iids 1 and 0x5b0aaa74), cIAnimTarget's iid and the constant target's (0xbb11a53e) all answer
// the face, AddRef'd. No out pointer, or any other iid: false.
bool cAnimTarget::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid && riid != kIidUnknown && riid != kIidSerializable && riid != kIidConstTarget) return false;
    *ppv = static_cast<cIAnimTarget *>(this);
    AddRef();
    return true;
}

// 0xa0de20.
uint32_t cAnimTarget::AddRef() { return ++mRefCount; }

// 0xa0e580: at 0 the object deletes itself (primary slot 0, flag 1) and 0 is returned; else the new count.
uint32_t cAnimTarget::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0xa0e340: the type record (its version not checked), the name, the kind, then the channels and the chains, each a
// count and that many objects, each added (AddChannel / AddIKChain) and released. The record's name is released at
// the end, the item being added on unwind. The original also builds an empty string per item and never uses it
// (no effect; not reproduced).
void cAnimTarget::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    fx::CountedRef<cIGZUnknown> typeName;
    typeName.Adopt(info.mName);

    reader->GetGZStr(&mName);
    mKind = reader->GetUint32();
    for (uint32_t i = 0, count = reader->GetUint32(); i < count; ++i) {
        void *raw = nullptr;
        reader->GetObjectRef(kIidChannel, &raw);
        fx::CountedRef<cISharedChannel> channel;
        channel.Adopt(static_cast<cISharedChannel *>(raw));
        AddChannel(channel.Get());
    }
    for (uint32_t i = 0, count = reader->GetUint32(); i < count; ++i) {
        void *raw = nullptr;
        reader->GetObjectRef(kIidChain, &raw);
        fx::CountedRef<cIIKChain> chain;
        chain.Adopt(static_cast<cIIKChain *>(raw));
        AddIKChain(chain.Get());
    }
}

// 0xa0e9f0: a new cRZString "cAnimTarget" (AddRef'd), the type id and version 3.
cPersistTypeInfo cAnimTarget::GetTypeInfo()
{
    cRZString *const name = new cRZString("cAnimTarget");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

// 0xa0eb50: the type record (0xa0e9f0 directly; its name released after), the name, the kind, then the channels and
// the chains: each a count and that many objects, the count asked again (signed) before each. Each item first formats
// a label it never uses (kept: a long label allocates).
void cAnimTarget::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cAnimTarget::GetTypeInfo();
        fx::CountedRef<cIGZUnknown> typeName;
        typeName.Adopt(info.mName);
        writer->WriteTypeInfo(&info);
    }
    writer->WriteGZStr(&mName);
    writer->SetUint32(Kind());
    writer->SetUint32(ChannelsCount());
    // Each item's label is formatted and never used; it stays because its allocation is observable (a failed
    // allocation throws out of Write before the item is written).
    for (int32_t i = 0; i < int32_t(ChannelsCount()); ++i) {
        cRZString label;
        label.Sprintf("SharedChannel(%d)", i);
        writer->WriteFlaggedObject(ChannelsAt(i));
    }
    writer->SetUint32(ChainsCount());
    for (int32_t i = 0; i < int32_t(ChainsCount()); ++i) {
        cRZString label;
        label.Sprintf("IKChain(%d)", i);
        writer->WriteFlaggedObject(ChainsAt(i));
    }
}

// 0xa0e750: the owner's answer (through its virtual base), or null without an owner.
void *cAnimTarget::GetOwnerInfo() { return mOwner ? mOwner->GetOwnerInfo() : nullptr; }

// Slots whose image bodies are shared with other classes' tables.
void cAnimTarget::SetOwner(cIAnimResource *owner) { mOwner = owner; }
void cAnimTarget::SetKind(uint32_t kind) { mKind = kind; }
cISharedChannel *cAnimTarget::ChannelsAt(uint32_t index) { return mChannels[index].Get(); }
cISharedChannel *cAnimTarget::ChannelsAtConst(uint32_t index) { return mChannels[index].Get(); }
cIIKChain *cAnimTarget::ChainsAt(uint32_t index) { return mChains[index].Get(); }
cIIKChain *cAnimTarget::ChainsAtConst(uint32_t index) { return mChains[index].Get(); }
cIAnimResource *cAnimTarget::Owner() { return mOwner; }
uint32_t cAnimTarget::Kind() { return mKind; }
uint32_t cAnimTarget::ChannelsCount() { return uint32_t(mChannels.size()); }
uint32_t cAnimTarget::ChainsCount() { return uint32_t(mChains.size()); }

// 0xa0e7a0: the name assigned; the name returned.
cIGZString *cAnimTarget::SetName(const char *name)
{
    mName = name;
    return &mName;
}

// 0xa0de30: the channel counted into the channels (a counted local held while the vector takes its own counted copy),
// then told its target.
// ORIGINAL-BUG: a null channel is appended and then called (a null dereference).
void cAnimTarget::AddChannel(cISharedChannel *channel)
{
    mChannels.push_back(fx::CountedRef<cISharedChannel>(channel));
    channel->SetOwner(static_cast<cIAnimTarget *>(this));
}

// 0xa0e680: the channel (ChannelsAtConst) told it has no target, then erased (not checked).
void cAnimTarget::RemoveChannel(uint32_t index)
{
    ChannelsAtConst(index)->SetOwner(nullptr);
    mChannels.erase(mChannels.begin() + index);
}

// 0xa0e930: the first channel (ChannelsAt, fetched again for the name and the answer) whose target word is `type` and
// whose name equals `name` ignoring case; null when none.
cISharedChannel *cAnimTarget::FindChannelByName(const char *name, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAt(i)->ChannelTypeId() == type && _stricmp(ChannelsAt(i)->GetName(), name) == 0)
            return ChannelsAt(i);
    return nullptr;
}

// 0xa0e8c0: as FindChannelByName, each channel fetched once (ChannelsAtConst).
cISharedChannel *cAnimTarget::FindChannelByNameConst(const char *name, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i) {
        cISharedChannel *const channel = ChannelsAtConst(i);
        if (channel->ChannelTypeId() == type && _stricmp(channel->GetName(), name) == 0) return channel;
    }
    return nullptr;
}

// 0xa0e830: the first channel (ChannelsAt, fetched again for the type and the answer) whose name CRC is `nameCrc` and
// target word `type`.
cISharedChannel *cAnimTarget::FindChannel(uint32_t nameCrc, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAt(i)->GetNameCrc() == nameCrc && ChannelsAt(i)->ChannelTypeId() == type) return ChannelsAt(i);
    return nullptr;
}

// 0xa0e7c0: as FindChannel, each channel fetched once (ChannelsAtConst).
cISharedChannel *cAnimTarget::FindChannelConst(uint32_t nameCrc, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i) {
        cISharedChannel *const channel = ChannelsAtConst(i);
        if (channel->GetNameCrc() == nameCrc && channel->ChannelTypeId() == type) return channel;
    }
    return nullptr;
}

// 0xa0dd70: as AddChannel, into the chains.
// ORIGINAL-BUG: a null chain is appended and then called (a null dereference).
void cAnimTarget::AddIKChain(cIIKChain *chain)
{
    mChains.push_back(fx::CountedRef<cIIKChain>(chain));
    chain->SetOwner(static_cast<cIAnimTarget *>(this));
}

// 0xa0e5b0: as RemoveChannel, through ChainsAtConst.
void cAnimTarget::RemoveIKChain(uint32_t index)
{
    ChainsAtConst(index)->SetOwner(nullptr);
    mChains.erase(mChains.begin() + index);
}

// 0xa0e0f0: the first chain (ChainsAt, fetched again for the answer) whose name equals `name` ignoring case; null
// when none. 0xa0e080 is the same through ChainsAtConst.
cIIKChain *cAnimTarget::FindChainByName(const char *name)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (_stricmp(ChainsAt(i)->GetName(), name) == 0) return ChainsAt(i);
    return nullptr;
}
cIIKChain *cAnimTarget::FindChainByNameConst(const char *name)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (_stricmp(ChainsAtConst(i)->GetName(), name) == 0) return ChainsAtConst(i);
    return nullptr;
}

// 0xa0e000: the first chain (ChainsAt, fetched again for the answer) whose name CRC is `nameCrc`. 0xa0df90 is the
// same through ChainsAtConst.
cIIKChain *cAnimTarget::FindChainByNameCrc(uint32_t nameCrc)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->GetNameCrc() == nameCrc) return ChainsAt(i);
    return nullptr;
}
cIIKChain *cAnimTarget::FindChainByNameCrcConst(uint32_t nameCrc)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChainsAtConst(i)->GetNameCrc() == nameCrc) return ChainsAtConst(i);
    return nullptr;
}

// 0xa0e9d0.
const char *cAnimTarget::NameText() { return mName.ToChar(); }

// 0xa0e2b0.
bool cAnimTarget::IsValidKind() { return mKind >= 1 && mKind <= 6; }

// 0xa0e1b0 / 0xa0e170: the index of the first slot holding the item, or -1.
int32_t cAnimTarget::ChannelIndex(const cISharedChannel *channel)
{
    for (uint32_t i = 0; i < mChannels.size(); ++i)
        if (mChannels[i].Get() == channel) return int32_t(i);
    return -1;
}
int32_t cAnimTarget::ChainIndex(const cIIKChain *chain)
{
    for (uint32_t i = 0; i < mChains.size(); ++i)
        if (mChains[i].Get() == chain) return int32_t(i);
    return -1;
}

// 0xa0e1f0: true unless some chain holds a target tagged with channel `index`'s name CRC and target word. The channel
// is fetched (ChannelsAt) for each read; the original asks its name first and does not use it.
bool cAnimTarget::ChannelFreeOfChains(uint32_t index)
{
    ChannelsAt(index)->GetName(); // 0xa0e1f0 makes this call (answer unused); the difftest fakes count it
    const uint32_t nameCrc = ChannelsAt(index)->GetNameCrc();
    const uint32_t type = ChannelsAt(index)->ChannelTypeId();
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->FindTagged(nameCrc, type)) return false;
    return true;
}

// 0xa0eab0: true when some chain has a target that accepts channel `index`'s name CRC (the name asked first, unused).
bool cAnimTarget::ChannelInAnyChain(uint32_t index)
{
    ChannelsAt(index)->GetName(); // 0xa0eab0 makes this call (answer unused); the difftest fakes count it
    const uint32_t nameCrc = ChannelsAt(index)->GetNameCrc();
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->AnyTargetAccepts(nameCrc)) return true;
    return false;
}

// 0xa0dee0: true when some chain has `flag`.
bool cAnimTarget::AnyChainMatches(uint32_t flag)
{
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->HasFlag(flag)) return true;
    return false;
}

} // namespace nGZSceneDBAnim
