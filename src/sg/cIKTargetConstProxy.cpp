#include "sg/cIKTargetConstProxy.h"

#include "rz/cRZString.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cAnimTargetConstProxy.h"
#include "sg/cIKChainConstProxy.h"

#pragma comment(linker, \
                "/alternatename:_AN_cIKTargetConstProxy_Constructor=??0cIKTargetConstProxy@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kIidUnknown = 1, kIidSerializable = 0x5b0aaa74, kIidConstTarget = 0xbb11a53e, kIidTarget = 0xeb2a8dfb;

// Matches' tags, as cIKTarget's.
constexpr uint32_t kTagName3Or4 = 0x9b5b3506, kTagName5 = 0xfb5b3383, kTagName6 = 0xe9c7f1a6;

} // namespace

cIKTargetConstProxy::cIKTargetConstProxy() = default;

// 0xa32e50: cIGZUnknown (iids 1 and 0x5b0aaa74), cIIKTarget's and the constant target's iids answer this, AddRef'd.
// No out pointer, or any other iid: false.
bool cIKTargetConstProxy::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidConstTarget && riid != kIidUnknown && riid != kIidSerializable && riid != kIidTarget) return false;
    *ppv = this;
    AddRef();
    return true;
}

// The record lives in its owner's image block: it is not counted, and the setters and persistence do nothing (the
// image's shared bodies: `mov eax, 1; ret` and `ret 4`). Those leave eax untouched where a value is declared; ours
// return null or 0 because no caller reads it.
uint32_t cIKTargetConstProxy::AddRef() { return 1; }
uint32_t cIKTargetConstProxy::Release() { return 1; }
void cIKTargetConstProxy::Read(ifaces::cIGZPersistReader *) {}
void cIKTargetConstProxy::Write(ifaces::cIGZPersistWriter *) {}
cIGZPersistSerializableReferent *cIKTargetConstProxy::SetOwner(cIGZPersistSerializableReferent *) { return nullptr; }
uint32_t cIKTargetConstProxy::SetFlag(uint32_t) { return 0; }
uint32_t cIKTargetConstProxy::SetName(const char *) { return 0; }
uint32_t cIKTargetConstProxy::SetName3(const char *) { return 0; }
uint32_t cIKTargetConstProxy::SetName4(const char *) { return 0; }
uint32_t cIKTargetConstProxy::SetName5(const char *) { return 0; }
uint32_t cIKTargetConstProxy::SetName6(const char *) { return 0; }

// 0xa32ed0: a new cRZString "cIKTargetConstProxy" (AddRef'd), cIKTarget's type id and version 2.
cPersistTypeInfo cIKTargetConstProxy::GetTypeInfo()
{
    cRZString *const name = new cRZString("cIKTargetConstProxy");
    name->AddRef();
    return {name, kTypeId, kVersion};
}

// The animation's root face (null without an owner).
void *cIKTargetConstProxy::GetOwnerInfo() { return static_cast<nGZSceneGraph::cISGResource *>(mOwner); }

// 0xa32e10: the chain record that holds this one: chain mChainIndex of the animation's target record mTargetIndex.
cIGZPersistSerializableReferent *cIKTargetConstProxy::GetOwner()
{
    const image::ChannelRecord &target = mOwner->mRecords[mTargetIndex];
    return reinterpret_cast<cIKChainConstProxy *>(target.chains) + mChainIndex;
}

uint32_t cIKTargetConstProxy::GetFlag() { return mFlag; }

const char *cIKTargetConstProxy::GetName() { return mName.Text(); }
const char *cIKTargetConstProxy::GetSwappedName() { return mSwappedName.Text(); }
const char *cIKTargetConstProxy::GetName3() { return mName3.Text(); }
const char *cIKTargetConstProxy::GetName4() { return mName4.Text(); }
const char *cIKTargetConstProxy::GetName5() { return mName5.Text(); }
const char *cIKTargetConstProxy::GetName6() { return mName6.Text(); }

uint32_t cIKTargetConstProxy::GetCrc1() { return mName.mCrc; }
uint32_t cIKTargetConstProxy::GetCrc2() { return mSwappedName.mCrc; }
uint32_t cIKTargetConstProxy::GetCrc3() { return mName3.mCrc; }
uint32_t cIKTargetConstProxy::GetCrc4() { return mName4.mCrc; }
uint32_t cIKTargetConstProxy::GetCrc5() { return mName5.mCrc; }
uint32_t cIKTargetConstProxy::GetCrc6() { return mName6.mCrc; }

// 0xa32fb0: the tag chooses the names `crc` is compared with; any other tag matches nothing.
bool cIKTargetConstProxy::Matches(uint32_t crc, uint32_t tag)
{
    if (tag == kTagName3Or4) return crc == mName3.mCrc || crc == mName4.mCrc;
    if (tag == kTagName5) return crc == mName5.mCrc;
    if (tag == kTagName6) return crc == mName6.mCrc;
    return false;
}

// 0xa33000: with the flag clear, whether `crc` is the fifth name's.
bool cIKTargetConstProxy::Accepts(uint32_t crc) { return mFlag == 0 && crc == mName5.mCrc; }

} // namespace nGZSceneDBAnim
