#include "sg/cIKChain.h"

#include "rz/CountedRefVector.h"
#include "rz/RZAutoRef.h"
#include "sg/IKFields.h"
#include "sg/SGUtilities.h"
#include "simantics/cTSBehaviorTree.h" // RefPtrVector

#include <vector>
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"

// Our compiler's constructor, by the C name the hook table uses (thiscall, the most-derived flag last on the stack).
#pragma comment(linker, "/alternatename:_AN_cIKChain_Constructor=??0cIKChain@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kIidUnknown = 1, kIidUnknown2 = 0x5b0aaa74, kIidChain = 0x1d55b138, kIidTargetA = 0xbb11a53e;
// FindTagged's tags: which of the chain's own CRCs a tag compares.
constexpr uint32_t kTagName7 = 0xfb5b3383u, kTagName9 = 0xe9c7f1adu;
// The reader's tags of R and of a target.
constexpr uint32_t kRefTag = 0xc8ee76bfu, kTargetTag = 0xeb2a8dfbu;

// The targets as the std::vector of counted pointers the image keeps at +0x134.
using TargetVector = std::vector<CountedRefElement>;
static_assert(sizeof(TargetVector) == 12, "the object's three pointers");

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

// cRZString slot 5 (ToChar), through the string's own vtable as the original calls it.
const char *ToChar(::cRZString &string) { return string.ToChar(); }

struct RefHeader {
    const void *vtable;
    const int32_t *vbtable;
};
// R is counted through its face: R + 4 + its vbtable word 1 (its class is not identified).
uint8_t *RefFace(void *ref)
{
    auto *const header = static_cast<const RefHeader *>(ref);
    return Bytes(ref) + sizeof(void *) + header->vbtable[1];
}
uint32_t CountRef(void *ref) { return reinterpret_cast<cIGZUnknown *>(RefFace(ref))->AddRef(); }    // receiver: R's face
uint32_t ReleaseRef(void *ref) { return reinterpret_cast<cIGZUnknown *>(RefFace(ref))->Release(); } // receiver: R's face

// The name, name 3 and name 5: the text assigned, the side-swapped twin appended from it, and both CRCs; the twin's
// returned.
uint32_t AssignPair(::cRZString &name, ::cRZString &swapped, uint32_t &crc, uint32_t &swappedCrc, const char *text)
{
    name.mString.assign(text);
    nGZSceneGraph::AppendSideSwappedName(ToChar(name), reinterpret_cast<cIGZUnknown *>(&swapped));
    crc = nGZSceneGraph::NameCrc(ToChar(name));
    swappedCrc = nGZSceneGraph::NameCrc(ToChar(swapped));
    return swappedCrc;
}

// Names 7..9: the text assigned, the NameCrc of the string's text stored and returned.
uint32_t AssignNamed(::cRZString &string, uint32_t &crc, const char *text)
{
    string.mString.assign(text);
    crc = nGZSceneGraph::NameCrc(ToChar(string));
    return crc;
}

// Slots 14..19: the CRC stored, then the string given its four bytes (its slot 3, FromChar(data, length)). The image
// returns what that call leaves in eax, which FromChar does not define and no caller reads; ours returns 0.
__declspec(noinline) uint32_t SetCrcAndText(::cRZString &string, uint32_t &crc, uint32_t value)
{
    crc = value;
    string.FromChar(reinterpret_cast<const char *>(&crc), 4u);
    return 0;
}

} // namespace

// 0x9e7de0: a new chain as its face. The original's operator new throws on failure, so its null branch is dead.
cIIKChain *cIKChain::Create() { return new cIKChain; }

// 0x9e7550.
cIKChain::cIKChain() : mRefCount(0), mOwner(nullptr), mRef(nullptr)
{
    mName.Construct();
    mSwappedName.Construct();
    mName3.Construct();
    mSwappedName3.Construct();
    mName5.Construct();
    mSwappedName5.Construct();
    mName7.Construct();
    mName8.Construct();
    mName9.Construct();
    mTargetsBegin = mTargetsEnd = mTargetsCapacity = nullptr;
    mNameCrc = mSwappedNameCrc = mName3Crc = mName5Crc = mSwappedName3Crc = mSwappedName5Crc = 0;
    mName7Crc = mName8Crc = mSwappedName8Crc = mName9Crc = 0;
}

// 0x9e77e0. The owner cleared (weak); R cleared, then released; every target removed from the front (the class's own
// bodies, called directly); the vector's storage freed; the names destroyed last to first; and R, should a release
// have set it again, released (the member's destructor). A throw from a callee leaves the rest as it is.
cIKChain::~cIKChain() noexcept(false)
{
    mOwner = nullptr;
    if (void *const ref = mRef) {
        mRef = nullptr;
        ReleaseRef(ref);
    }
    while (cIKChain::GetTargetCount() != 0) cIKChain::RemoveTargetAt(0);
    reinterpret_cast<RefPtrVector *>(&mTargetsBegin)->Destroy();
    mName9.Destruct();
    mName8.Destruct();
    mName7.Destruct();
    mSwappedName5.Destruct();
    mName5.Destruct();
    mSwappedName3.Destruct();
    mName3.Destruct();
    mSwappedName.Destruct();
    mName.Destruct();
    if (mRef) ReleaseRef(mRef);
}

// ---- the face: reference counting and streaming ------------------------------------------------------------------

// 0x9e7f70. Answers cIGZUnknown (iids 1 and 0x5b0aaa74), the chain's iid 0x1d55b138 and 0xbb11a53e alike, with the
// object's cIGZUnknown (the face), AddRef'd. Any other iid, or no out pointer: false. The image also answers null for
// an object at 0 (the face at 0x16c); a C++ `this` is never null, so ours has no such branch (no caller can reach it).
bool cIKChain::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown2 && riid != kIidUnknown && riid != kIidChain && riid != kIidTargetA) return false;
    cIGZUnknown *const unknown = static_cast<cIGZUnknown *>(this);
    *ppv = unknown;
    unknown->AddRef();
    return true;
}

// 0x9e7cc0 (behind the image's vtordisp thunk 0x9e7cb0).
uint32_t cIKChain::AddRef() { return ++mRefCount; }

// 0x9e82c0: at 0 the object's deleting destructor with 1. (The image also skips the delete for an object at 0.)
uint32_t cIKChain::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cIKChain::Read(ifaces::cIGZPersistReader *reader) { ReadChain(reader); }

// 0x9e7fe0. The type record (its string held to the end and released on unwind); R released and read again (a
// counted reference); the name, name 3 and name 5 (their twins appended from them), name 7, name 8 only from version
// 8 (unsigned compare), name 9; the CRCs of the name, its twin and the twins of names 3 and 5 computed, the others
// streamed (those of name 8 and its twin only from version 8); then a count of targets, each read as an object and
// added through this chain's own slot 21 (a virtual call), the read reference released after. Returns the record
// string's release; without a record string the last target's release (or slot 21's result when it read null), or 0
// with no targets.
uint32_t cIKChain::ReadChain(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result = 0;
    try {
        if (void *const ref = mRef) {
            mRef = nullptr;
            ReleaseRef(ref);
        }
        reader->ReadObject(kRefTag, &mRef);
        reader->GetGZStr(&mName);
        nGZSceneGraph::AppendSideSwappedName(ToChar(mName), reinterpret_cast<cIGZUnknown *>(&mSwappedName));
        reader->GetGZStr(&mName3);
        nGZSceneGraph::AppendSideSwappedName(ToChar(mName3), reinterpret_cast<cIGZUnknown *>(&mSwappedName3));
        reader->GetGZStr(&mName5);
        nGZSceneGraph::AppendSideSwappedName(ToChar(mName5), reinterpret_cast<cIGZUnknown *>(&mSwappedName5));
        reader->GetGZStr(&mName7);
        const bool current = info.mVersion >= kVersion;
        if (current) reader->GetGZStr(&mName8);
        reader->GetGZStr(&mName9);
        mNameCrc = nGZSceneGraph::NameCrc(ToChar(mName));
        mSwappedNameCrc = nGZSceneGraph::NameCrc(ToChar(mSwappedName));
        mName3Crc = reader->GetUint32();
        mName5Crc = reader->GetUint32();
        mSwappedName3Crc = nGZSceneGraph::NameCrc(ToChar(mSwappedName3));
        mSwappedName5Crc = nGZSceneGraph::NameCrc(ToChar(mSwappedName5));
        mName7Crc = reader->GetUint32();
        if (current) {
            mName8Crc = reader->GetUint32();
            mSwappedName8Crc = reader->GetUint32();
        }
        mName9Crc = reader->GetUint32();
        const uint32_t count = reader->GetUint32();
        cIIKChain *const face = this;
        for (uint32_t i = 0; i < count; ++i) {
            // A local string the original builds per target and never uses (it also takes its ToChar and discards it).
            cRZString local;
            cIIKTarget *target = nullptr;
            reader->GetObjectRef(kTargetTag, &target);
            try {
                face->AddTarget(target); // its answer is replaced by the release below (a null target faults inside)
            } catch (...) {
                if (target) target->Release();
                throw;
            }
            if (target) result = target->Release();
        }
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) result = info.mName->Release();
    return result;
}

// 0x9e8880 (`this` not read): the type record: a new cRZString "cIKChain" (8 characters, small buffer), AddRef'd, the
// type id and version 8.
cPersistTypeInfo cIKChain::GetTypeInfo()
{
    static constexpr char kName[] = "cIKChain";
    cIGZUnknown *const name = ik::NewTypeNameString(kName, sizeof(kName) - 1);
    name->AddRef(); // receiver: cRZString
    return {name, kTypeId, kVersion};
}

void cIKChain::Write(ifaces::cIGZPersistWriter *writer) { WriteChain(writer); }

// 0x9e8a50. The type record (released after, and on unwind by its holder); R's face (from own slot 45); the name,
// names 3, 5, 7, 8, 9 (the twins are not written; Read rebuilds them); the CRCs of own slots 37, 38, 41..44 and the
// count (slot 47); then each target (own slot 23) as an object, a local "IKTarget(%d)" formatted for each (and
// discarded), the count re-read every pass. Own slots are virtual calls, so an override would run. Returns the last
// count.
uint32_t cIKChain::WriteChain(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cIKChain::GetTypeInfo();
    try {
        writer->WriteTypeInfo(&info);
    } catch (...) {
        RZAutoRef holder{info.mName};
        holder.ReleaseObject();
        throw;
    }
    if (info.mName) info.mName->Release();
    cIIKChain *const face = this;
    void *const ref = face->GetRef();
    writer->WriteSerialized(ref ? RefFace(ref) : nullptr);
    writer->WriteGZStr(&mName);
    writer->WriteGZStr(&mName3);
    writer->WriteGZStr(&mName5);
    writer->WriteGZStr(&mName7);
    writer->WriteGZStr(&mName8);
    writer->WriteGZStr(&mName9);
    writer->SetUint32(face->GetName3Crc());
    writer->SetUint32(face->GetName5Crc());
    writer->SetUint32(face->GetName7Crc());
    writer->SetUint32(face->GetName8Crc());
    writer->SetUint32(face->GetSwappedName8Crc());
    writer->SetUint32(face->GetName9Crc());
    writer->SetUint32(face->GetTargetCount());
    uint32_t count = face->GetTargetCount();
    for (uint32_t i = 0; i < count; count = face->GetTargetCount()) {
        cRZString local;
        local.Sprintf("IKTarget(%d)", i); // (its ToChar is taken after slot 23 and discarded)
        writer->WriteFlaggedObject(face->GetTargetAt(i));
        ++i;
    }
    return count;
}

// ---- the face: owner, names and CRCs -----------------------------------------------------------------------------

// 0x9e83c0: without an owner 0; else the owner's slot 6 (a tail call).
void *cIKChain::GetOwnerInfo()
{
    if (!mOwner) return 0;
    return mOwner->GetOwnerInfo();
}

// 0x9e83e0: stored as is (weak); returned.
cIGZPersistSerializableReferent *cIKChain::SetOwner(cIGZPersistSerializableReferent *owner)
{
    mOwner = owner;
    return owner;
}

uint32_t cIKChain::SetName(const char *name) { return AssignPair(mName, mSwappedName, mNameCrc, mSwappedNameCrc, name); }
uint32_t cIKChain::SetName3(const char *name) { return AssignPair(mName3, mSwappedName3, mName3Crc, mSwappedName3Crc, name); }
uint32_t cIKChain::SetName5(const char *name) { return AssignPair(mName5, mSwappedName5, mName5Crc, mSwappedName5Crc, name); }
uint32_t cIKChain::SetName7(const char *name) { return AssignNamed(mName7, mName7Crc, name); }
uint32_t cIKChain::SetName9(const char *name) { return AssignNamed(mName9, mName9Crc, name); }

// 0x9e86f0. Name 8 assigned and its CRC; its side-swapped form built in a local string (not kept) for the twin's
// CRC, which is returned. With a swapped name of 16 characters or more the original's eax is what freeing the local
// leaves.
uint32_t cIKChain::SetName8(const char *name)
{
    AssignNamed(mName8, mName8Crc, name);
    cRZString local;
    nGZSceneGraph::AppendSideSwappedName(ToChar(mName8), reinterpret_cast<cIGZUnknown *>(&local));
    mSwappedName8Crc = nGZSceneGraph::NameCrc(local.ToChar());
    return mSwappedName8Crc;
}

uint32_t cIKChain::SetNameCrc(uint32_t crc) { return SetCrcAndText(mName, mNameCrc, crc); }
uint32_t cIKChain::SetSwappedNameCrc(uint32_t crc) { return SetCrcAndText(mSwappedName, mSwappedNameCrc, crc); }
uint32_t cIKChain::SetName3Crc(uint32_t crc) { return SetCrcAndText(mName3, mName3Crc, crc); }
uint32_t cIKChain::SetName5Crc(uint32_t crc) { return SetCrcAndText(mName5, mName5Crc, crc); }
uint32_t cIKChain::SetSwappedName3Crc(uint32_t crc) { return SetCrcAndText(mSwappedName3, mSwappedName3Crc, crc); }
uint32_t cIKChain::SetSwappedName5Crc(uint32_t crc) { return SetCrcAndText(mSwappedName5, mSwappedName5Crc, crc); }

// 0x9e85a0: a different R counted (when set) and stored, the old one released (when set).
void cIKChain::SetRef(void *ref)
{
    void *const old = mRef;
    if (ref == old) return;
    if (ref) CountRef(ref);
    mRef = ref;
    if (old) ReleaseRef(old);
}

// ---- the face: targets -------------------------------------------------------------------------------------------

// 0x9e7c00. The target held (counted) for the call; appended counted; released; then told this chain is its owner
// (its slot 7; the target is not null-checked there), whose result is returned. The image passes null for a chain at 0
// (the face at 0x16c); ours has no such object.
cIGZPersistSerializableReferent *cIKChain::AddTarget(cIIKTarget *target)
{
    if (target) target->AddRef();
    try {
        // The holder is the pushed value: the vector counts its own copy.
        reinterpret_cast<TargetVector *>(&mTargetsBegin)
            ->push_back(*reinterpret_cast<const CountedRefElement *>(&target));
    } catch (...) {
        if (target) target->Release();
        throw;
    }
    if (target) target->Release();
    // ORIGINAL-BUG: 0x9e7c00: a null target is dereferenced here (the original does not check it either).
    return target->SetOwner(static_cast<cIGZPersistSerializableReferent *>(this));
}

// 0x9e82f0. The target at index told it has no owner; the ones after it moved down one (counted assignment, skipped
// where equal), the last released and the end moved back. Returns the release's result (0 with a null last element).
// ORIGINAL-BUG: 0x9e82f0: no range or null check: an index at or past the count, or a null target at it, faults; the end is read
// once after slot 7, so a callee that shortens the vector there makes the shift run past it.
uint32_t cIKChain::RemoveTargetAt(uint32_t index)
{
    mTargetsBegin[index]->SetOwner(nullptr);
    cIIKTarget **const base = mTargetsBegin + index;
    cIIKTarget **const end = mTargetsEnd;
    for (cIIKTarget **slot = base + 1; slot != end; ++slot) {
        cIIKTarget *const old = slot[-1];
        cIIKTarget *const next = *slot;
        if (old == next) continue;
        if (next) next->AddRef();
        slot[-1] = next;
        if (old) old->Release();
    }
    cIIKTarget **const last = mTargetsEnd;
    cIIKTarget *const element = last[-1];
    uint32_t result = 0; // the image leaves the end pointer in eax here; no caller reads the result
    if (element) result = element->Release();
    mTargetsEnd = mTargetsEnd - 1;
    return result;
}

// 0x9e7e70 (slots 23 and 24).
cIIKTarget *cIKChain::GetTargetAt(uint32_t index) { return mTargetsBegin[index]; }
cIIKTarget *cIKChain::GetTargetAtConst(uint32_t index) { return mTargetsBegin[index]; }

// Slot 25: the image's thunk 0x9e7cce runs a body it shares with other classes (mov eax, [ecx - 0x160]).
cIGZPersistSerializableReferent *cIKChain::GetOwner() { return mOwner; }

// 0x9e7f10, 0x9e7f30, 0x9e7cf0, 0x9e7d10, 0x9e7db0, 0x9e7dd0, 0x9e8860, 0x9e8830, 0x9e7ea0: the string's ToChar (a
// tail call).
const char *cIKChain::GetName() { return ToChar(mName); }
const char *cIKChain::GetSwappedName() { return ToChar(mSwappedName); }
const char *cIKChain::GetName3() { return ToChar(mName3); }
const char *cIKChain::GetSwappedName3() { return ToChar(mSwappedName3); }
const char *cIKChain::GetName5() { return ToChar(mName5); }
const char *cIKChain::GetSwappedName5() { return ToChar(mSwappedName5); }
const char *cIKChain::GetName7() { return ToChar(mName7); }
const char *cIKChain::GetName8() { return ToChar(mName8); }
const char *cIKChain::GetName9() { return ToChar(mName9); }

// The shared CRC getters.
uint32_t cIKChain::GetNameCrc() { return mNameCrc; }
uint32_t cIKChain::GetSwappedNameCrc() { return mSwappedNameCrc; }
uint32_t cIKChain::GetName3Crc() { return mName3Crc; }
uint32_t cIKChain::GetName5Crc() { return mName5Crc; }
uint32_t cIKChain::GetSwappedName3Crc() { return mSwappedName3Crc; }
uint32_t cIKChain::GetSwappedName5Crc() { return mSwappedName5Crc; }
uint32_t cIKChain::GetName7Crc() { return mName7Crc; }
uint32_t cIKChain::GetName8Crc() { return mName8Crc; }
uint32_t cIKChain::GetSwappedName8Crc() { return mSwappedName8Crc; }
uint32_t cIKChain::GetName9Crc() { return mName9Crc; }

// 0x9e7e60.
void *cIKChain::GetRef() { return mRef; }

// 0x9e7ec0: the first index (below the count of own slot 47) holding target; else -1.
int32_t cIKChain::IndexOfTarget(cIIKTarget *target)
{
    cIIKChain *const face = this;
    const uint32_t count = face->GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (mTargetsBegin[i] == target) return static_cast<int32_t>(i);
    return -1;
}

// 0x9e7f50: the byte difference shifted arithmetically (as the image computes it, also for an unaligned or reversed
// pair).
uint32_t cIKChain::GetTargetCount()
{
    return static_cast<uint32_t>(mTargetsEnd - mTargetsBegin);
}

// 0x9e8930: tag 0xfb5b3383 with name 7's CRC, or 0xe9c7f1ad with name 9's, matches here; else whether a target's
// Matches(crc, tag) does (count and targets through own slots 47 and 23).
bool cIKChain::FindTagged(uint32_t crc, uint32_t tag)
{
    if (tag == kTagName7 && crc == mName7Crc) return true;
    if (tag == kTagName9 && crc == mName9Crc) return true;
    cIIKChain *const face = this;
    const uint32_t count = face->GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (face->GetTargetAt(i)->Matches(crc, tag)) return true;
    return false;
}

// 0x9e89d0: with name 8's CRC clear, name 7's CRC matches here; else whether a target accepts it.
bool cIKChain::AnyTargetAccepts(uint32_t crc)
{
    if (mName8Crc == 0 && crc == mName7Crc) return true;
    cIIKChain *const face = this;
    const uint32_t count = face->GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (face->GetTargetAt(i)->Accepts(crc)) return true;
    return false;
}

// 0x9e7d30: flag 1 with name 8's CRC set matches here; else whether a target's flag equals it.
bool cIKChain::HasFlag(uint32_t flag)
{
    if (flag == 1 && mName8Crc != 0) return true;
    cIIKChain *const face = this;
    const uint32_t count = face->GetTargetCount();
    for (uint32_t i = 0; i < count; ++i)
        if (face->GetTargetAt(i)->GetFlag() == flag) return true;
    return false;
}

// ---- the hooks' adapters ----

namespace {
cIKChain *FromFace(void *face) { return reinterpret_cast<cIKChain *>(Bytes(face) - cIKChain::kFaceOffset); }
} // namespace

using A = cIKChainAdapters;

void __fastcall A::Destruct(cIKChain *self, void *) { [[msvc::forceinline_calls]] self->cIKChain::~cIKChain(); }
cIKChain *__fastcall A::DeletingDestructor(cIKChain *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cIKChain::~cIKChain();
    if (flags & 1) ::operator delete(self, cIKChain::kSize);
    return self;
}
bool __fastcall A::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::QueryInterface(riid, ppv);
}
uint32_t __fastcall A::AddRef(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::AddRef(); }
uint32_t __fastcall A::Release(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::Release(); }
uint32_t __fastcall A::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::ReadChain(reader);
}
SharedChannelTypeName *__fastcall A::GetTypeInfo(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cIKChain::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall A::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::WriteChain(writer);
}
void *__fastcall A::GetOwnerInfo(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetOwnerInfo();
}
A::Referent *__fastcall A::SetOwner(void *face, void *, Referent *owner)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetOwner(owner);
}
uint32_t __fastcall A::SetName(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName(name);
}
uint32_t __fastcall A::SetName3(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName3(name);
}
uint32_t __fastcall A::SetName5(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName5(name);
}
uint32_t __fastcall A::SetName7(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName7(name);
}
uint32_t __fastcall A::SetName8(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName8(name);
}
uint32_t __fastcall A::SetName9(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName9(name);
}
uint32_t __fastcall A::SetNameCrc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetNameCrc(crc);
}
uint32_t __fastcall A::SetSwappedNameCrc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetSwappedNameCrc(crc);
}
uint32_t __fastcall A::SetName3Crc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName3Crc(crc);
}
uint32_t __fastcall A::SetName5Crc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetName5Crc(crc);
}
uint32_t __fastcall A::SetSwappedName3Crc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetSwappedName3Crc(crc);
}
uint32_t __fastcall A::SetSwappedName5Crc(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::SetSwappedName5Crc(crc);
}
void __fastcall A::SetRef(void *face, void *, void *ref) { [[msvc::forceinline_calls]] FromFace(face)->cIKChain::SetRef(ref); }
cIGZPersistSerializableReferent *__fastcall A::AddTarget(void *face, void *, cIIKTarget *target)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::AddTarget(target);
}
uint32_t __fastcall A::RemoveTargetAt(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::RemoveTargetAt(index);
}
cIIKTarget *__fastcall A::GetTargetAt(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetTargetAt(index);
}
const char *__fastcall A::GetName(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName(); }
const char *__fastcall A::GetSwappedName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetSwappedName();
}
const char *__fastcall A::GetName3(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName3(); }
const char *__fastcall A::GetSwappedName3(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetSwappedName3();
}
const char *__fastcall A::GetName5(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName5(); }
const char *__fastcall A::GetSwappedName5(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetSwappedName5();
}
const char *__fastcall A::GetName7(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName7(); }
const char *__fastcall A::GetName8(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName8(); }
const char *__fastcall A::GetName9(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetName9(); }
void *__fastcall A::GetRef(void *face, void *) { [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetRef(); }
int32_t __fastcall A::IndexOfTarget(void *face, void *, cIIKTarget *target)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::IndexOfTarget(target);
}
uint32_t __fastcall A::GetTargetCount(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::GetTargetCount();
}
bool __fastcall A::FindTagged(void *face, void *, uint32_t crc, uint32_t tag)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::FindTagged(crc, tag);
}
bool __fastcall A::AnyTargetAccepts(void *face, void *, uint32_t crc)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::AnyTargetAccepts(crc);
}
bool __fastcall A::HasFlag(void *face, void *, uint32_t flag)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cIKChain::HasFlag(flag);
}

} // namespace nGZSceneDBAnim
