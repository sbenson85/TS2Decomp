// nGZSceneDBAnim::cSharedChannel (lane 261116l; real C++ inheritance since lane 261122l): life cycle, the primary
// slots and the cISharedChannel face's bodies. Layout and RVAs: src/sg/cSharedChannel.h.
#include "sg/cSharedChannel.h"

#include "game/game.h"
#include "game/vtable.h"
#include "sg/SGUtilities.h"
#include "sg/cIKChain.h"
#include "gz/cIGZString.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIAnimTarget.h"

#include <cstring>
#include <memory>
#include <new>
#include <string.h>
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistSerializable2.h"
#include "ifaces/cIGZPersistWriter.h"

// The constructor's hook target (AN_cSharedChannel_Constructor, cSharedChannel.h).
#pragma comment(linker, "/alternatename:_AN_cSharedChannel_Constructor=??0cSharedChannel@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kTypeId = 0xdb01a847;
constexpr uint32_t kTypeVersion = 8;
constexpr uint32_t kTargetIid = 0x5b016a10;
constexpr uint32_t kOwnerListIid = 0x7b007916;

// A holder whose interface sits in a virtual base, with its vbptr at +4 (the target, the owner's list): the interface
// is
// at holder + 4 + vbtable word 1.
cIGZUnknown *FaceOf(void *holder)
{
    uint8_t *p = static_cast<uint8_t *>(holder);
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(p + 4);
    return As<cIGZUnknown>(p + 4 + vbtable[1]);
}

void AddRefVirtual(void *holder) { FaceOf(holder)->AddRef(); }

uint32_t ReleaseVirtual(void *holder) { return FaceOf(holder)->Release(); }

// The swapped name as AppendSideSwappedName's builder (it appends through the string's slots 4 and 20).
cIGZUnknown *AsBuilder(::cRZString *string) { return string; }

} // namespace

// ---- the special members and the primary vtable -----------------------------------------------------------------

// 0x9d8fc0. Every field in order (the vtables and the vtordisp the compiler's).
cSharedChannel::cSharedChannel()
{
    mRefCount = 0;
    mName.Construct();
    mSwappedName.Construct();
    mNameCrc = 0;
    mSwappedNameCrc = 0;
    mTarget = nullptr;
    mOwner = nullptr;
    mTargetWord = 0;
    mText.Construct();
    mFlag = false;
}

// 0x9d90c0. The target is cleared and released, the owner cleared, and the members destroyed in reverse order: the
// text, the target's holder (released again only if something set it in between), the swapped name, the name.
// The image's frame destroys the two names if the holder's Release throws; ours does not (no Release here throws in
// the game).
cSharedChannel::~cSharedChannel()
{
    if (void *const target = mTarget) {
        mTarget = nullptr;
        ReleaseVirtual(target);
    }
    mOwner = nullptr;
    mText.Destruct();
    if (mTarget) ReleaseVirtual(mTarget);
    mSwappedName.Destruct();
    mName.Destruct();
}

// Primary slot 1 (the image's body is shared with other classes): the owner.
void *cSharedChannel::Owner() { return mOwner; }

// 0x9d9800 (primary slot 2 of the whole family).
void cSharedChannel::SetFlag(bool value) { mFlag = value; }

// ---- the cISharedChannel face -------------------------------------------------------------------------------------

// 0x9d95d0: riid 1, 0x5b0aaa74, 0xbb11a53e or 0xfb01a840 stores the face and AddRefs it through the face.
bool cSharedChannel::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != 1 && riid != 0x5b0aaa74u && riid != 0xbb11a53eu && riid != 0xfb01a840u) return false;
    cISharedChannel *const face = this;
    *ppv = face;
    face->AddRef();
    return true;
}

// 0x9d9270
uint32_t cSharedChannel::AddRef() { return ++mRefCount; }

// 0x9d9760: at zero the object deletes itself through primary slot 0 (flag 1) and 0 is returned.
uint32_t cSharedChannel::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

// 0x9d9640: ReadChannel's work.
void cSharedChannel::Read(ifaces::cIGZPersistReader *reader) { ReadChannel(reader); }

// Reads, in order: the type record (its name held to the end), the name (the swapped name is appended from it), the
// two name CRCs and the target (iid 0x5b016a10) as they were written, the target's word, the text and the flag. The
// target goes in through face slot 7 when there is one. The original returns whatever eax the last Release left (0
// when neither object was there).
uint32_t cSharedChannel::ReadChannel(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo type; // the original does not clear it; ReadTypeInfo always writes the name
    reader->ReadTypeInfo(&type);
    reader->GetGZStr(&mName);
    nGZSceneGraph::AppendSideSwappedName(mName.ToChar(), AsBuilder(&mSwappedName));
    mNameCrc = reader->GetUint32();
    mSwappedNameCrc = reader->GetUint32();
    void *target = nullptr;
    reader->ReadObject(kTargetIid, &target);
    mTargetWord = reader->GetUint32();
    reader->GetGZStr(&mText);
    mFlag = reader->GetUint32() != 0;
    uint32_t result = 0;
    if (target) {
        SetTarget(target, mTargetWord); // face slot 7
        result = ReleaseVirtual(target);
    }
    if (type.mName) result = type.mName->Release();
    return result;
}

// 0x9d9880. A new cRZString holding "cSharedChannel", AddRef'd into the record.
cPersistTypeInfo cSharedChannel::GetTypeInfo()
{
    // The original's operator new throws on failure, so its null branch is dead.
    cPersistTypeInfo info;
    info.mName = new ::cRZString("cSharedChannel");
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = kTypeVersion;
    return info;
}

// 0x9d9940: WriteChannel's work.
void cSharedChannel::Write(ifaces::cIGZPersistWriter *writer) { WriteChannel(writer); }

// Writes the type record (this class's, whatever the object; the string is released after), the name, the words of
// face slots 21 and 22, the target's interface (face slot 15, through its vbtable), face slot 16's word, the text and
// face slot 28's flag, in that order.
uint32_t cSharedChannel::WriteChannel(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo type = cSharedChannel::GetTypeInfo();
    writer->WriteTypeInfo(&type);
    if (type.mName) type.mName->Release();
    writer->WriteGZStr(&mName);
    writer->SetUint32(GetNameCrc());
    writer->SetUint32(GetSwappedNameCrc());
    void *const target = GetTarget();
    writer->WriteSerialized(target ? static_cast<void *>(FaceOf(target)) : nullptr);
    writer->SetUint32(ChannelTypeId());
    writer->WriteGZStr(&mText);
    return writer->SetUint32(uint32_t(GetFlag()));
}

// 0x9d9790. Primary slot 1 (the owner) is asked twice; when set, its slot 6 is the result.
void *cSharedChannel::GetOwnerInfo()
{
    if (Owner() == nullptr) return 0;
    return static_cast<cIGZPersistSerializableReferent *>(Owner())->GetOwnerInfo();
}

// 0x9d9520. A new target is AddRef'd before the old one is released (both through their vbtables); the word is
// stored either way and returned.
uint32_t cSharedChannel::SetTarget(void *target, uint32_t word)
{
    void *const old = mTarget;
    if (target != old) {
        if (target) AddRefVirtual(target);
        mTarget = target;
        if (old) ReleaseVirtual(old);
    }
    mTargetWord = word;
    return word;
}

// Slot 8 (0x9d97d0, shared with other classes).
void cSharedChannel::SetOwner(void *owner) { mOwner = owner; }

// 0x9d9820. The name's text is assigned, the swapped name appended from it, and both CRCs computed (the first from
// the argument, the second from the swapped name).
uint32_t cSharedChannel::SetName(const char *name)
{
    mName.mString.assign(name);
    nGZSceneGraph::AppendSideSwappedName(mName.ToChar(), AsBuilder(&mSwappedName));
    mNameCrc = nGZSceneGraph::NameCrc(name);
    mSwappedNameCrc = nGZSceneGraph::NameCrc(mSwappedName.ToChar());
    return mSwappedNameCrc;
}

// 0x9d97f0
std::string *cSharedChannel::SetText(const char *text) { return &mText.mString.assign(text); }

// Unidentified11 (slot 11, 0x300a0, shared with other classes): nothing (a 3-byte `ret 4`; tools/callers.py lists 933
// references, almost all vtable slots of unrelated classes, and the direct calls found in D3DX and
// cSharedChannelFunction
// pass no meaning to it). No caller through cSharedChannel's interface was found.
void cSharedChannel::Unidentified11(uint32_t) {}

// Slots 15, 16, 21, 22 and 28 (bodies shared with other classes): the fields.
ifaces::cIChannelType *cSharedChannel::GetTarget() { return static_cast<ifaces::cIChannelType *>(mTarget); }
uint32_t cSharedChannel::ChannelTypeId() { return mTargetWord; }
uint32_t cSharedChannel::GetNameCrc() { return mNameCrc; }
uint32_t cSharedChannel::GetSwappedNameCrc() { return mSwappedNameCrc; }
bool cSharedChannel::GetFlag() { return mFlag; }

// 0x9d9590
const char *cSharedChannel::GetName() { return mName.ToChar(); }

// 0x9d95b0: the string's slot 16 (assign) from the swapped name. The result is the assigned string's address (eax of
// the original); no caller in src reads it (checked: cActiveAnimAttribute and cActiveAnimSkeletalStep discard it).
uint32_t cSharedChannel::CopySwappedNameTo(void *string)
{
    cIGZString &assigned = *static_cast<cIGZString *>(string) = mSwappedName;
    return uint32_t(uintptr_t(&assigned));
}

// 0x9d9500
const char *cSharedChannel::GetText() { return mText.ToChar(); }

// The search slots 24 and 25 share: with a text, face slot 6's object is asked for its list (iid 0x7b007916), and
// every item of every group (list slot 51 groups, slot 21 a group; group slot 36 items, slot 20 an item) is compared
// case-insensitively by its slot 26 name with the text. Returns the running index and the item of the first match.
bool cSharedChannel::SearchByText(int32_t &index, cIIKChain *&item)
{
    index = -1;
    item = nullptr;
    if (mText.Strlen() == 0) return false;
    void *const owner = GetOwnerInfo();
    if (owner == nullptr) return false;
    void *list = nullptr;
    static_cast<cIGZUnknown *>(owner)->QueryInterface(kOwnerListIid, &list);
    ifaces::cIAnimResourceConst *const groups = As<ifaces::cIAnimResourceConst>(list);
    const uint32_t groupCount = groups->TargetCount();
    bool found = false;
    for (uint32_t g = 0; g < groupCount && !found; ++g) {
        ifaces::cIAnimTarget *const group = groups->GetTargetConst(g);
        const uint32_t count = group->ChainsCount();
        for (uint32_t i = 0; i < count; ++i) {
            cIIKChain *const candidate = static_cast<cIIKChain *>(group->ChainsAt(i));
            ++index;
            if (_stricmp(mText.ToChar(), candidate->GetName()) == 0) {
                item = candidate;
                found = true;
                break;
            }
        }
    }
    if (list) ReleaseVirtual(list);
    return found;
}

// 0x9d93c0: the index of the first item named like the text, or -1.
int32_t cSharedChannel::FindTextIndex()
{
    int32_t index;
    cIIKChain *item;
    return SearchByText(index, item) ? index : -1;
}

// 0x9d9290: the first item named like the text, or null.
cIIKChain *cSharedChannel::FindTextItem()
{
    int32_t index;
    cIIKChain *item;
    return SearchByText(index, item) ? item : nullptr;
}

// ---- The hooks' adapters ----

namespace {
cSharedChannel *FromFace(void *face)
{
    return reinterpret_cast<cSharedChannel *>(static_cast<uint8_t *>(face) - cSharedChannel::kFaceOffset);
}
} // namespace

void __fastcall cSharedChannelAdapters::Destruct(cSharedChannel *self, void *)
{
    [[msvc::forceinline_calls]] self->cSharedChannel::~cSharedChannel();
}
cSharedChannel *__fastcall cSharedChannelAdapters::DeletingDestructor(cSharedChannel *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cSharedChannel::~cSharedChannel();
    if (flags & 1) ::operator delete(self, cSharedChannel::kSize);
    return self;
}
void __fastcall cSharedChannelAdapters::SetFlag(cSharedChannel *self, void *, bool value)
{
    [[msvc::forceinline_calls]] self->cSharedChannel::SetFlag(value);
}
bool __fastcall cSharedChannelAdapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::QueryInterface(riid, ppv);
}
uint32_t __fastcall cSharedChannelAdapters::AddRef(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::AddRef();
}
uint32_t __fastcall cSharedChannelAdapters::Release(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::Release();
}
uint32_t __fastcall cSharedChannelAdapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::ReadChannel(reader);
}
SharedChannelTypeName *__fastcall cSharedChannelAdapters::GetTypeName(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cSharedChannel::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall cSharedChannelAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::WriteChannel(writer);
}
void *__fastcall cSharedChannelAdapters::GetOwnerInfo(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::GetOwnerInfo();
}
uint32_t __fastcall cSharedChannelAdapters::SetTarget(void *face, void *, void *target, uint32_t word)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::SetTarget(target, word);
}
uint32_t __fastcall cSharedChannelAdapters::SetName(void *face, void *, const char *name)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::SetName(name);
}
std::string *__fastcall cSharedChannelAdapters::SetText(void *face, void *, const char *text)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::SetText(text);
}
const char *__fastcall cSharedChannelAdapters::GetName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::GetName();
}
uint32_t __fastcall cSharedChannelAdapters::CopySwappedNameTo(void *face, void *, void *string)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::CopySwappedNameTo(string);
}
const char *__fastcall cSharedChannelAdapters::GetText(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::GetText();
}
int32_t __fastcall cSharedChannelAdapters::FindTextIndex(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::FindTextIndex();
}
void *__fastcall cSharedChannelAdapters::FindTextItem(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannel::FindTextItem();
}

} // namespace nGZSceneDBAnim
