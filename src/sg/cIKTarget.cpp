#include "sg/cIKTarget.h"

#include "rz/RZAutoRef.h"
#include "sg/IKFields.h"
#include "sg/SGUtilities.h"

#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag last on the stack).
#pragma comment(linker, "/alternatename:_AN_cIKTarget_Constructor=??0cIKTarget@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kIidUnknown = 1, kIidUnknown2 = 0x5b0aaa74, kIidTargetA = 0xbb11a53e, kIidTarget = 0xeb2a8dfb;
// Matches' tags: which of the CRCs a tag compares.
constexpr uint32_t kTagC3C4 = 0x9b5b3506u, kTagC5 = 0xfb5b3383u, kTagC6 = 0xe9c7f1a6u;

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// Names 3..6: the text assigned, the NameCrc of the string's text stored and returned.
uint32_t AssignNamed(::cRZString &string, uint32_t &crc, const char *text)
{
    string.mString.assign(text);
    crc = nGZSceneGraph::NameCrc(string.ToChar());
    return crc;
}

} // namespace

// 0x9e9180: a new target as its face. The original's operator new throws on failure, so its null branch is dead.
cIIKTarget *cIKTarget::Create() { return new cIKTarget; }

// 0x9e91c0.
uint32_t cIKTarget::TypeId() { return kTypeId; }

// 0x9e8d30.
cIKTarget::cIKTarget() : mRefCount(0), mOwner(nullptr), mFlag(0)
{
    mName.Construct();
    mSwappedName.Construct();
    mName3.Construct();
    mName4.Construct();
    mName5.Construct();
    mName6.Construct();
    for (uint32_t &crc : mCrc) crc = 0;
}

// 0x9e8ed0.
cIKTarget::~cIKTarget()
{
    mOwner = nullptr;
    mName6.Destruct();
    mName5.Destruct();
    mName4.Destruct();
    mName3.Destruct();
    mSwappedName.Destruct();
    mName.Destruct();
}

// 0x9e91e0. Answers cIGZUnknown (iids 1 and 0x5b0aaa74) and the target's iids 0xbb11a53e and 0xeb2a8dfb alike, with
// the object's cIGZUnknown (the face), AddRef'd. Any other iid, or no out pointer: false. The image also answers null
// for an object at 0 (the face at 0xf0); a C++ `this` is never null, so ours has no such branch (no caller can reach
// it).
bool cIKTarget::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidTargetA && riid != kIidUnknown && riid != kIidUnknown2 && riid != kIidTarget) return false;
    cIGZUnknown *const unknown = static_cast<cIGZUnknown *>(this);
    *ppv = unknown;
    unknown->AddRef();
    return true;
}

// The image's, shared with other classes' tables.
uint32_t cIKTarget::AddRef() { return ++mRefCount; }

// Likewise: at 0 the object's deleting destructor with 1.
uint32_t cIKTarget::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cIKTarget::Read(ifaces::cIGZPersistReader *reader) { ReadTarget(reader); }

// 0x9e9250. Reads, in order: the type record (its string held to the end), the flag (a signed word), the name (the
// swapped name appended from it), names 3..6 and the six CRCs as they were written. The record's string is released
// at the end, and on unwind of any read after the record's. Returns the release's result, or without a record string
// the last CRC read.
uint32_t cIKTarget::ReadTarget(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result = 0;
    try {
        mFlag = static_cast<uint32_t>(reader->GetSint32());
        reader->GetGZStr(&mName);
        nGZSceneGraph::AppendSideSwappedName(mName.ToChar(), reinterpret_cast<cIGZUnknown *>(&mSwappedName));
        reader->GetGZStr(&mName3);
        reader->GetGZStr(&mName4);
        reader->GetGZStr(&mName5);
        reader->GetGZStr(&mName6);
        for (uint32_t &crc : mCrc) {
            result = reader->GetUint32();
            crc = result;
        }
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) result = info.mName->Release();
    return result;
}

// 0x9e9540 (`this` not read): the type record: a new cRZString "cIKTarget" (9 characters, small buffer), AddRef'd, the
// type id and version 2.
cPersistTypeInfo cIKTarget::GetTypeInfo()
{
    static constexpr char kName[] = "cIKTarget";
    cIGZUnknown *const name = ik::NewTypeNameString(kName, sizeof(kName) - 1);
    name->AddRef(); // receiver: cRZString
    return {name, kTypeId, kVersion};
}

void cIKTarget::Write(ifaces::cIGZPersistWriter *writer) { WriteTarget(writer); }

// 0x9e9670. The type record (released after, and on unwind by its holder), the flag (a signed word), the name and
// names 3..6 (the swapped name is not written; Read rebuilds it), and the six CRCs as the face's slots 22..27 answer
// them (virtual calls, so an override would run). Returns the last write's result.
uint32_t cIKTarget::WriteTarget(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cIKTarget::GetTypeInfo();
    try {
        writer->WriteTypeInfo(&info);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) info.mName->Release();
    writer->SetSint32(static_cast<int32_t>(mFlag));
    writer->WriteGZStr(&mName);
    writer->WriteGZStr(&mName3);
    writer->WriteGZStr(&mName4);
    writer->WriteGZStr(&mName5);
    writer->WriteGZStr(&mName6);
    cIIKTarget *const face = this;
    writer->SetUint32(face->GetCrc1());
    writer->SetUint32(face->GetCrc2());
    writer->SetUint32(face->GetCrc3());
    writer->SetUint32(face->GetCrc4());
    writer->SetUint32(face->GetCrc5());
    return writer->SetUint32(face->GetCrc6());
}

// 0x9e9350: without an owner 0; else the owner's slot 6 (a tail call).
void *cIKTarget::GetOwnerInfo()
{
    if (!mOwner) return 0;
    return mOwner->GetOwnerInfo();
}

// 0x9e9430: stored as is (weak); returned.
cIGZPersistSerializableReferent *cIKTarget::SetOwner(cIGZPersistSerializableReferent *owner)
{
    mOwner = owner;
    return owner;
}

// 0x9e94c0.
uint32_t cIKTarget::SetFlag(uint32_t flag)
{
    mFlag = flag;
    return flag;
}

// 0x9e9390. The name's text assigned and its CRC computed (from the string, not the argument); the swapped name
// appended from it and its CRC, which is returned.
uint32_t cIKTarget::SetName(const char *name)
{
    mName.mString.assign(name);
    mCrc[0] = nGZSceneGraph::NameCrc(mName.ToChar());
    nGZSceneGraph::AppendSideSwappedName(mName.ToChar(), reinterpret_cast<cIGZUnknown *>(&mSwappedName));
    mCrc[1] = nGZSceneGraph::NameCrc(mSwappedName.ToChar());
    return mCrc[1];
}

uint32_t cIKTarget::SetName3(const char *name) { return AssignNamed(mName3, mCrc[2], name); } // 0x9e9480
uint32_t cIKTarget::SetName4(const char *name) { return AssignNamed(mName4, mCrc[3], name); } // 0x9e9450
uint32_t cIKTarget::SetName5(const char *name) { return AssignNamed(mName5, mCrc[4], name); } // 0x9e94e0
uint32_t cIKTarget::SetName6(const char *name) { return AssignNamed(mName6, mCrc[5], name); } // 0x9e9400

cIGZPersistSerializableReferent *cIKTarget::GetOwner() { return mOwner; } // 0x9e91d0
uint32_t cIKTarget::GetFlag() { return mFlag; }                           // 0x9e9510

// 0x9e9130, 0x9e9150, 0x9e9370 and the shared getters of names 4..6: the string's ToChar (a tail call).
const char *cIKTarget::GetName() { return mName.ToChar(); }
const char *cIKTarget::GetSwappedName() { return mSwappedName.ToChar(); }
const char *cIKTarget::GetName3() { return mName3.ToChar(); }
const char *cIKTarget::GetName4() { return mName4.ToChar(); }
const char *cIKTarget::GetName5() { return mName5.ToChar(); }
const char *cIKTarget::GetName6() { return mName6.ToChar(); }

// The shared CRC getters.
uint32_t cIKTarget::GetCrc1() { return mCrc[0]; }
uint32_t cIKTarget::GetCrc2() { return mCrc[1]; }
uint32_t cIKTarget::GetCrc3() { return mCrc[2]; }
uint32_t cIKTarget::GetCrc4() { return mCrc[3]; }
uint32_t cIKTarget::GetCrc5() { return mCrc[4]; }
uint32_t cIKTarget::GetCrc6() { return mCrc[5]; }

// 0x9e95f0: tag 0x9b5b3506 matches C3 or C4, 0xfb5b3383 C5, 0xe9c7f1a6 C6; any other tag nothing.
bool cIKTarget::Matches(uint32_t crc, uint32_t tag)
{
    if (tag == kTagC3C4) return crc == mCrc[2] || crc == mCrc[3];
    if (tag == kTagC5) return crc == mCrc[4];
    if (tag == kTagC6) return crc == mCrc[5];
    return false;
}

// 0x9e9640: with the flag clear, whether the CRC is C5.
bool cIKTarget::Accepts(uint32_t crc)
{
    if (mFlag != 0) return false;
    return crc == mCrc[4];
}

// ---- the hooks' adapters ----

namespace {
cIKTarget *FromFace(void *face) { return reinterpret_cast<cIKTarget *>(Bytes(face) - cIKTarget::kFaceOffset); }
} // namespace

void __fastcall cIKTargetAdapters::Destruct(cIKTarget *self, void *)
{
    [[msvc::forceinline_calls]] self->cIKTarget::~cIKTarget();
}
cIKTarget *__fastcall cIKTargetAdapters::DeletingDestructor(cIKTarget *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cIKTarget::~cIKTarget();
    if (flags & 1) ::operator delete(self, cIKTarget::kSize);
    return self;
}
bool __fastcall cIKTargetAdapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::QueryInterface(riid, ppv);
}
uint32_t __fastcall cIKTargetAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::ReadTarget(reader);
}
SharedChannelTypeName *__fastcall cIKTargetAdapters::GetTypeInfo(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cIKTarget::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall cIKTargetAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::WriteTarget(writer);
}
void *__fastcall cIKTargetAdapters::GetOwnerInfo(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetOwnerInfo();
}
cIGZPersistSerializableReferent *__fastcall cIKTargetAdapters::SetOwner(void *face, void *,
                                                                       cIGZPersistSerializableReferent *owner)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetOwner(owner);
}
uint32_t __fastcall cIKTargetAdapters::SetFlag(void *face, void *, uint32_t flag)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetFlag(flag);
}
uint32_t __fastcall cIKTargetAdapters::SetName(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetName(name);
}
uint32_t __fastcall cIKTargetAdapters::SetName3(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetName3(name);
}
uint32_t __fastcall cIKTargetAdapters::SetName4(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetName4(name);
}
uint32_t __fastcall cIKTargetAdapters::SetName5(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetName5(name);
}
uint32_t __fastcall cIKTargetAdapters::SetName6(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::SetName6(name);
}
cIGZPersistSerializableReferent *__fastcall cIKTargetAdapters::GetOwner(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetOwner();
}
uint32_t __fastcall cIKTargetAdapters::GetFlag(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetFlag();
}
const char *__fastcall cIKTargetAdapters::GetName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetName();
}
const char *__fastcall cIKTargetAdapters::GetSwappedName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetSwappedName();
}
const char *__fastcall cIKTargetAdapters::GetName3(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::GetName3();
}
bool __fastcall cIKTargetAdapters::Matches(void *face, void *, uint32_t crc, uint32_t tag)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::Matches(crc, tag);
}
bool __fastcall cIKTargetAdapters::Accepts(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKTarget::Accepts(crc);
}

} // namespace nGZSceneDBAnim
