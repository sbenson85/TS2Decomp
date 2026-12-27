#include "sg/cAnimTargetConstProxy.h"

#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cIKChain.h"
#include "sg/cSharedChannel.h"

#include <cstring>

#pragma comment(linker, \
                "/alternatename:_AN_cAnimTargetConstProxy_Constructor=??0cAnimTargetConstProxy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {
constexpr uint32_t kIidUnknown = 1, kIidSerializable = 0x5b0aaa74, kIidConstTarget = 0xbb11a53e;
} // namespace

cAnimTargetConstProxy::cAnimTargetConstProxy() = default;

// 0xa32a50: cIGZUnknown (iids 1 and 0x5b0aaa74), cIAnimTarget's and the constant target's iids answer this, AddRef'd.
// No out pointer, or any other iid: false.
bool cAnimTargetConstProxy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid && riid != kIidUnknown && riid != kIidSerializable && riid != kIidConstTarget) return false;
    *ppv = this;
    AddRef();
    return true;
}

// The record lives in its owner's image block: it is not counted, and the setters and persistence do nothing (the
// image's shared bodies: `mov eax, 1; ret` and `ret 4`).
uint32_t cAnimTargetConstProxy::AddRef() { return 1; }
uint32_t cAnimTargetConstProxy::Release() { return 1; }
void cAnimTargetConstProxy::Read(ifaces::cIGZPersistReader *) {}
void cAnimTargetConstProxy::Write(ifaces::cIGZPersistWriter *) {}
void cAnimTargetConstProxy::SetOwner(cIAnimResource *) {}
// The image's body leaves eax untouched; ours returns null because no caller reads the value.
cIGZString *cAnimTargetConstProxy::SetName(const char *) { return nullptr; }
void cAnimTargetConstProxy::SetKind(uint32_t) {}
void cAnimTargetConstProxy::AddChannel(cISharedChannel *) {}
void cAnimTargetConstProxy::RemoveChannel(uint32_t) {}
void cAnimTargetConstProxy::AddIKChain(cIIKChain *) {}
void cAnimTargetConstProxy::RemoveIKChain(uint32_t) {}

// 0xa32c80: a new cRZString "cAnimTargetConstProxy" (AddRef'd), the type id and version 3.
cPersistTypeInfo cAnimTargetConstProxy::GetTypeInfo()
{
    cRZString *const name = new cRZString("cAnimTargetConstProxy");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

// 0xa32a90: the owner's answer (through its virtual base; a tail call).
void *cAnimTargetConstProxy::GetOwnerInfo() { return mOwner->GetOwnerInfo(); }

// 0xa32ab0: channel record `index` (not checked), 0x3c bytes each, or 0x18 when the stride flag is set. Each record is
// an in-place channel proxy whose cISharedChannel face is at its start.
cISharedChannel *cAnimTargetConstProxy::ChannelsAt(uint32_t index)
{
    return reinterpret_cast<cISharedChannel *>(
        mChannels + index * (mSmallChannels == 0 ? kChannelRecordSize : kSmallChannelRecordSize));
}
cISharedChannel *cAnimTargetConstProxy::ChannelsAtConst(uint32_t index) { return cAnimTargetConstProxy::ChannelsAt(index); }

// 0xa32c10: the first channel (ChannelsAt, fetched again for each test and the answer) whose target word is `type`
// and whose name equals `name` ignoring case; null when none. 0xa32ba0 is the same through ChannelsAtConst.
cISharedChannel *cAnimTargetConstProxy::FindChannelByName(const char *name, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAt(i)->ChannelTypeId() == type && _stricmp(ChannelsAt(i)->GetName(), name) == 0)
            return ChannelsAt(i);
    return nullptr;
}
cISharedChannel *cAnimTargetConstProxy::FindChannelByNameConst(const char *name, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAtConst(i)->ChannelTypeId() == type && _stricmp(ChannelsAtConst(i)->GetName(), name) == 0)
            return ChannelsAtConst(i);
    return nullptr;
}

// 0xa32b40: the same by name CRC first, then target word. 0xa32ae0 through ChannelsAtConst.
cISharedChannel *cAnimTargetConstProxy::FindChannel(uint32_t nameCrc, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAt(i)->GetNameCrc() == nameCrc && ChannelsAt(i)->ChannelTypeId() == type) return ChannelsAt(i);
    return nullptr;
}
cISharedChannel *cAnimTargetConstProxy::FindChannelConst(uint32_t nameCrc, uint32_t type)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAtConst(i)->GetNameCrc() == nameCrc && ChannelsAtConst(i)->ChannelTypeId() == type)
            return ChannelsAtConst(i);
    return nullptr;
}

// 0xa32750: chain record `index` (not checked), 0x46 bytes each: an in-place chain proxy whose cIIKChain face is at
// its start.
cIIKChain *cAnimTargetConstProxy::ChainsAt(uint32_t index)
{
    return reinterpret_cast<cIIKChain *>(mChains + index * kChainRecordSize);
}
cIIKChain *cAnimTargetConstProxy::ChainsAtConst(uint32_t index) { return cAnimTargetConstProxy::ChainsAt(index); }

// 0xa32880: the first chain (ChainsAt; fetched again for the answer, the count signed) whose name equals `name`
// ignoring case. 0xa32820 through ChainsAtConst.
cIIKChain *cAnimTargetConstProxy::FindChainByName(const char *name)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (_stricmp(ChainsAt(i)->GetName(), name) == 0) return ChainsAt(i);
    return nullptr;
}
cIIKChain *cAnimTargetConstProxy::FindChainByNameConst(const char *name)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (_stricmp(ChainsAtConst(i)->GetName(), name) == 0) return ChainsAtConst(i);
    return nullptr;
}

// 0xa327c0: the same by name CRC. 0xa32760 through ChainsAtConst.
cIIKChain *cAnimTargetConstProxy::FindChainByNameCrc(uint32_t nameCrc)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->GetNameCrc() == nameCrc) return ChainsAt(i);
    return nullptr;
}
cIIKChain *cAnimTargetConstProxy::FindChainByNameCrcConst(uint32_t nameCrc)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChainsAtConst(i)->GetNameCrc() == nameCrc) return ChainsAtConst(i);
    return nullptr;
}

// The owner's cIAnimResource face (null without an owner).
cIAnimResource *cAnimTargetConstProxy::Owner() { return mOwner; }

const char *cAnimTargetConstProxy::NameText() { return mName; }

// 0xa326f0.
uint32_t cAnimTargetConstProxy::Kind() { return mKind; }

// 0xa32a00: the kind is one of 1 to 6.
bool cAnimTargetConstProxy::IsValidKind() { return mKind >= 1 && mKind <= 6; }

// 0xa32930: the first index (ChannelsAt; the count signed) holding `channel`, or -1.
int32_t cAnimTargetConstProxy::ChannelIndex(const cISharedChannel *channel)
{
    const int32_t count = int32_t(ChannelsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChannelsAt(i) == channel) return i;
    return -1;
}

uint32_t cAnimTargetConstProxy::ChannelsCount() { return mChannelCount; }

// 0xa32970: channel `index` (fetched for each read): its name (unused), name CRC and target word; false when any chain
// is tagged with those two, else true.
bool cAnimTargetConstProxy::ChannelFreeOfChains(uint32_t index)
{
    ChannelsAt(index)->GetName(); // 0xa32970 makes this call (answer unused); the difftest fakes count it
    const uint32_t nameCrc = ChannelsAt(index)->GetNameCrc();
    const uint32_t type = ChannelsAt(index)->ChannelTypeId();
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->FindTagged(nameCrc, type)) return false;
    return true;
}

// 0xa32d60: channel `index` (fetched for each read): its name (unused) and name CRC; true when any chain's targets
// accept that CRC.
bool cAnimTargetConstProxy::ChannelInAnyChain(uint32_t index)
{
    ChannelsAt(index)->GetName(); // 0xa32d60 makes this call (answer unused); the difftest fakes count it
    const uint32_t nameCrc = ChannelsAt(index)->GetNameCrc();
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->AnyTargetAccepts(nameCrc)) return true;
    return false;
}

// 0xa32700: true when any chain has `flag`.
bool cAnimTargetConstProxy::AnyChainMatches(uint32_t flag)
{
    const uint32_t count = ChainsCount();
    for (uint32_t i = 0; i < count; ++i)
        if (ChainsAt(i)->HasFlag(flag)) return true;
    return false;
}

// 0xa328e0: the first index (ChainsAt; the count signed) holding `chain`, or -1.
int32_t cAnimTargetConstProxy::ChainIndex(const cIIKChain *chain)
{
    const int32_t count = int32_t(ChainsCount());
    for (int32_t i = 0; i < count; ++i)
        if (ChainsAt(i) == chain) return i;
    return -1;
}

uint32_t cAnimTargetConstProxy::ChainsCount() { return mChainCount; }

} // namespace nGZSceneDBAnim
