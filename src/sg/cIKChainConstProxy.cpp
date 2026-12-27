#include "sg/cIKChainConstProxy.h"

#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cAnimTargetConstProxy.h"

#pragma comment(linker, \
                "/alternatename:_AN_cIKChainConstProxy_Constructor=??0cIKChainConstProxy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidUnknown = 1, kIidSerializable = 0x5b0aaa74, kIidChain = 0x1d55b138;

// FindTagged's tags for the chain's own names.
constexpr uint32_t kTagName7 = 0xfb5b3383, kTagName9 = 0xe9c7f1ad;

} // namespace

cIKChainConstProxy::cIKChainConstProxy() = default;

// 0xa331a0: cIGZUnknown (iids 1 and 0x5b0aaa74) and cIIKChain's iid answer this, AddRef'd. No out pointer, or any other
// iid: false.
bool cIKChainConstProxy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown && riid != kIidChain && riid != kIidSerializable) return false;
    *ppv = this;
    AddRef();
    return true;
}

// The record lives in its owner's image block: it is not counted, and the setters and persistence do nothing (the
// image's shared bodies: `mov eax, 1; ret` and `ret 4`). Those leave eax untouched where a value is declared; ours
// return null or 0 because no caller reads it.
uint32_t cIKChainConstProxy::AddRef() { return 1; }
uint32_t cIKChainConstProxy::Release() { return 1; }
void cIKChainConstProxy::Read(ifaces::cIGZPersistReader *) {}
void cIKChainConstProxy::Write(ifaces::cIGZPersistWriter *) {}
cIGZPersistSerializableReferent *cIKChainConstProxy::SetOwner(cIGZPersistSerializableReferent *) { return nullptr; }
uint32_t cIKChainConstProxy::SetName(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetName3(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetName5(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetName7(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetName8(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetName9(const char *) { return 0; }
uint32_t cIKChainConstProxy::SetNameCrc(uint32_t) { return 0; }
uint32_t cIKChainConstProxy::SetSwappedNameCrc(uint32_t) { return 0; }
uint32_t cIKChainConstProxy::SetName3Crc(uint32_t) { return 0; }
uint32_t cIKChainConstProxy::SetName5Crc(uint32_t) { return 0; }
uint32_t cIKChainConstProxy::SetSwappedName3Crc(uint32_t) { return 0; }
uint32_t cIKChainConstProxy::SetSwappedName5Crc(uint32_t) { return 0; }
void cIKChainConstProxy::SetRef(void *) {}
cIGZPersistSerializableReferent *cIKChainConstProxy::AddTarget(cIIKTarget *) { return nullptr; }
uint32_t cIKChainConstProxy::RemoveTargetAt(uint32_t) { return 0; }

// 0xa33210: a new cRZString "cIKChainConstProxy" (AddRef'd), the type id and version 8.
cPersistTypeInfo cIKChainConstProxy::GetTypeInfo()
{
    cRZString *const name = new cRZString("cIKChainConstProxy");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

// The animation's root face (null without an owner).
void *cIKChainConstProxy::GetOwnerInfo() { return static_cast<nGZSceneGraph::cISGResource *>(mOwner); }

// 0xa33110: IK target record `index` (not checked).
cIIKTarget *cIKChainConstProxy::GetTargetAt(uint32_t index) { return &mTargets[index]; }
cIIKTarget *cIKChainConstProxy::GetTargetAtConst(uint32_t index) { return &mTargets[index]; }

// 0xa33030: the animation target record that holds this chain.
cIGZPersistSerializableReferent *cIKChainConstProxy::GetOwner()
{
    return reinterpret_cast<cAnimTargetConstProxy *>(mOwner->mRecords) + mTargetIndex;
}

const char *cIKChainConstProxy::GetName() { return mName.Text(); }
const char *cIKChainConstProxy::GetSwappedName() { return mSwappedName.Text(); }
const char *cIKChainConstProxy::GetName3() { return mName3.Text(); }
const char *cIKChainConstProxy::GetSwappedName3() { return mSwappedName3.Text(); }
const char *cIKChainConstProxy::GetName5() { return mName5.Text(); }
const char *cIKChainConstProxy::GetSwappedName5() { return mSwappedName5.Text(); }
const char *cIKChainConstProxy::GetName7() { return mName7.Text(); }
const char *cIKChainConstProxy::GetName8() { return mName8.Text(); }
const char *cIKChainConstProxy::GetName9() { return mName9.Text(); }

uint32_t cIKChainConstProxy::GetNameCrc() { return mName.mCrc; }
uint32_t cIKChainConstProxy::GetSwappedNameCrc() { return mSwappedName.mCrc; }
uint32_t cIKChainConstProxy::GetName3Crc() { return mName3.mCrc; }
uint32_t cIKChainConstProxy::GetName5Crc() { return mName5.mCrc; }
uint32_t cIKChainConstProxy::GetSwappedName3Crc() { return mSwappedName3.mCrc; }
uint32_t cIKChainConstProxy::GetSwappedName5Crc() { return mSwappedName5.mCrc; }
uint32_t cIKChainConstProxy::GetName7Crc() { return mName7.mCrc; }
uint32_t cIKChainConstProxy::GetName8Crc() { return mName8.mCrc; }
uint32_t cIKChainConstProxy::GetSwappedName8Crc() { return mSwappedName8.mCrc; }
uint32_t cIKChainConstProxy::GetName9Crc() { return mName9.mCrc; }

void *cIKChainConstProxy::GetRef() { return mRef; }

// 0xa33140: the index of `target`, or -1.
int32_t cIKChainConstProxy::IndexOfTarget(cIIKTarget *target)
{
    const uint32_t count = GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (GetTargetAt(i) == target) return int32_t(i);
    return -1;
}

// 0xa332e0: whether `crc` is the chain's name that `tag` chooses, or any target matches it under that tag.
bool cIKChainConstProxy::FindTagged(uint32_t crc, uint32_t tag)
{
    if (tag == kTagName7 && crc == mName7.mCrc) return true;
    if (tag == kTagName9 && crc == mName9.mCrc) return true;
    const uint32_t count = GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (GetTargetAt(i)->Matches(crc, tag)) return true;
    return false;
}

// 0xa33350: whether `crc` is the seventh name's (of a chain without an eighth), or any target accepts it.
bool cIKChainConstProxy::AnyTargetAccepts(uint32_t crc)
{
    if (mName8.mCrc == 0 && crc == mName7.mCrc) return true;
    const uint32_t count = GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (GetTargetAt(i)->Accepts(crc)) return true;
    return false;
}

// 0xa33090: flag 1 of a chain with an eighth name, or any target's flag.
bool cIKChainConstProxy::HasFlag(uint32_t flag)
{
    if (flag == 1 && mName8.mCrc != 0) return true;
    const uint32_t count = GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (GetTargetAt(i)->GetFlag() == flag) return true;
    return false;
}

uint32_t cIKChainConstProxy::GetTargetCount() { return mTargetCount; }

} // namespace nGZSceneDBAnim
