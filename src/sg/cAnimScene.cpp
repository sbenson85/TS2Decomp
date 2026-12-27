// nGZSceneDBAnim::cAnimScene (lane 261120c, row AN-5c; real C++ inheritance since lane 261122k): life cycle,
// QueryInterface, the persist slots of the virtual base (Read, GetTypeInfo, Write) and the cIAnimScene face's bodies.
// Layout and RVAs: src/sg/cAnimScene.h.
#include "sg/cAnimScene.h"

#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/SGNodeInterfaces.h"

#include <new>

// The constructor's hook target (AN_cAnimScene_Constructor, cAnimScene.h).
#pragma comment(linker, "/alternatename:_AN_cAnimScene_Constructor=??0cAnimScene@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kTypeVersion = 4;
constexpr uint32_t kTypeNameSize = 0x20;          // a cRZString
constexpr char kTypeName[] = "cAnimScene";        // 0xe66994

// Write's keys, one per field (built and dropped: the writer is not handed them).
constexpr const char *kKeys[6] = {"Ticks(%d)",      "AnimName(%d)", "ObjectName(%d)",
                                  "ParentName(%d)", "BoneName(%d)", "OtherObjectName(%d)"};

struct TypeNameGuard {
    cPersistTypeInfo *type;
    ~TypeNameGuard()
    {
        if (type->mName) type->mName->Release();
    }
};

const char *TextOf(cRZString &text) { return reinterpret_cast<cIGZString &>(text).ToChar(); }

} // namespace

// 0xa1b460: cSGResource's part, then an empty event list and an empty name (the vbptrs, vtables and vtordisps the
// compiler's).
cAnimScene::cAnimScene()
{
    new (&mEvents) std::vector<SceneEvent>();
    mName.Construct();
}

// 0xa1b790: the events destroyed (the list emptied), the name destroyed, the list's block freed; then cSGResource's
// destructor (the compiler's).
cAnimScene::~cAnimScene()
{
    mEvents.clear();
    mName.Destruct();
    mEvents.~vector();
}

// 0xa1bc10 (cdecl): a new object, its block freed if the constructor throws; the virtual base found through the face's
// own vbptr, or null when there is no block.
void *cAnimScene::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cAnimScene *object;
    try {
        object = ::new (block) cAnimScene;
    } catch (...) {
        ::operator delete(block);
        throw;
    }
    cIAnimScene *const face = object;
    return static_cast<nGZSceneGraph::cISGResource *>(face);
}

// 0xa1bd90 (primary slot 0, ret 8): false without `out`; the face for cIAnimScene, the virtual base for
// cIGZPersistSerializable2 (AddRef'd through the virtual base); other iids go to cSGResource's.
bool cAnimScene::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == kIid) {
        *out = static_cast<cIAnimScene *>(this);
    } else if (iid == kSerializableIid) {
        *out = static_cast<nGZSceneGraph::cISGResource *>(this);
    } else {
        return cSGResource::QueryInterface(iid, out);
    }
    static_cast<nGZSceneGraph::cISGResource *>(this)->AddRef();
    return true;
}

// 0xa1c5e0: a new cRZString "cAnimScene" (none when the allocation gives none), AddRef'd into the record; version 4 and
// the type id.
cPersistTypeInfo cAnimScene::GetTypeInfo()
{
    cPersistTypeInfo info;
    void *const block = ::operator new(kTypeNameSize);
    ::cRZString *name = block ? static_cast<::cRZString *>(block)->Construct(kTypeName) : nullptr;
    info.mName = reinterpret_cast<cIGZUnknown *>(name);
    if (name) info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = kTypeVersion;
    return info;
}

// 0xa1be00: the type record, cSGResource's part, then a count and per event a time and up to five texts (two from
// version 1, four from 2, five from 3; the others empty), appended to the list; from version 4 the name. Each text goes
// through a local string and is copied up to its first zero byte.
void cAnimScene::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo type;
    reader->ReadTypeInfo(&type);
    TypeNameGuard guard{&type};
    cSGResource::Read(reader);
    const uint32_t count = reader->GetUint32();
    for (uint32_t i = 0; i < count; ++i) {
        SceneString key; // built and dropped: the reader is not handed it
        const float time = reader->GetFloat32();
        SceneString anim;
        reader->GetGZStr(&anim.s);
        SceneString objectName;
        reader->GetGZStr(&objectName.s);
        SceneString parent, bone;
        if (type.mVersion >= 2) {
            reader->GetGZStr(&parent.s);
            reader->GetGZStr(&bone.s);
        }
        SceneString other;
        if (type.mVersion >= 3) reader->GetGZStr(&other.s);
        const SceneEvent event(time, anim.s.ToChar(), objectName.s.ToChar(), parent.s.ToChar(), bone.s.ToChar(),
                               other.s.ToChar());
        mEvents.push_back(event);
    }
    if (type.mVersion >= 4) reader->GetGZStr(&mName);
}

// 0xa1c690.
void cAnimScene::Write(ifaces::cIGZPersistWriter *writer) { WriteScene(writer); }

// Write's body: the type record (its name released), cSGResource's part, the count, per event the time and the five
// texts (the count re-read each round; all through the face's slots), then the name; the name write's result back.
uint32_t cAnimScene::WriteScene(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo type = cAnimScene::GetTypeInfo();
        TypeNameGuard guard{&type};
        writer->WriteTypeInfo(&type);
    }
    cSGResource::WriteResource(writer);
    cIAnimScene *const face = this;
    writer->SetUint32(static_cast<uint32_t>(face->Count()));
    for (uint32_t i = 0; i < static_cast<uint32_t>(face->Count()); ++i) {
        SceneString key;
        key.s.Sprintf(kKeys[0], i);
        const float time = face->GetTime(i);
        writer->SetFloat32(time);
        key.s.Sprintf(kKeys[1], i);
        writer->WriteRZCharStr(face->GetAnimName(i));
        key.s.Sprintf(kKeys[2], i);
        writer->WriteRZCharStr(face->GetObjectName(i));
        key.s.Sprintf(kKeys[3], i);
        writer->WriteRZCharStr(face->GetParentName(i));
        key.s.Sprintf(kKeys[4], i);
        writer->WriteRZCharStr(face->GetBoneName(i));
        key.s.Sprintf(kKeys[5], i);
        writer->WriteRZCharStr(face->GetOtherName(i));
    }
    return writer->WriteRZCharStr(face->GetSceneName());
}

// 0xa1bce0 / 0xa1bcd0: the records (the image's texts 0xe66804 "_ansc" and 0xe6680c "5as").
const void *cAnimScene::GetRecord18() { return "_ansc"; }
const void *cAnimScene::GetRecord19() { return "5as"; }

// ---- The face ----

// Slot 0, 0xa1b8f0: the event goes before the trailing events whose time is above `time` (searched from the end
// through slot 4; a NaN time goes first).
void cAnimScene::AddEvent(float time, const char *anim, const char *object, const char *parent, const char *bone,
                          const char *other)
{
    cIAnimScene *const face = this;
    int32_t at = face->Count();
    while (at > 0) {
        const float before = face->GetTime(static_cast<uint32_t>(at - 1));
        if (time >= before) break;
        --at;
    }
    const SceneEvent event(time, anim, object, parent, bone, other);
    mEvents.insert(mEvents.begin() + at, event);
}

// Slot 1, 0xa1c490: the event at `index` erased (unchecked).
void cAnimScene::Erase(uint32_t index) { mEvents.erase(mEvents.begin() + index); }

// Slot 2, 0xa1bab0: every event's time made relative to the first's (count and first time through slots 10 and 4).
void cAnimScene::Rebase()
{
    cIAnimScene *const face = this;
    const uint32_t count = static_cast<uint32_t>(face->Count());
    if (count == 0) return;
    const float first = face->GetTime(0);
    SceneEvent *const events = mEvents.data();
    for (uint32_t i = 0; i < count; ++i) events[i].time -= first;
}

// Slot 3 (the image's adjustor 0xa1c570 into 0x1ad827, cRZString = const char *, on the name): the text up to its
// first zero byte; the name back.
void *cAnimScene::SetName(const char *name)
{
    mName.mString.assign(name);
    return &mName;
}

// Slot 4, 0xa1c5c0.
float cAnimScene::GetTime(uint32_t index) { return mEvents.data()[index].time; }

// Slots 5-9: an event's text, through that string's own slot 5.
const char *cAnimScene::GetAnimName(uint32_t index) { return TextOf(mEvents.data()[index].text[0].s); }
const char *cAnimScene::GetObjectName(uint32_t index) { return TextOf(mEvents.data()[index].text[1].s); }
const char *cAnimScene::GetParentName(uint32_t index) { return TextOf(mEvents.data()[index].text[2].s); }
const char *cAnimScene::GetBoneName(uint32_t index) { return TextOf(mEvents.data()[index].text[3].s); }
const char *cAnimScene::GetOtherName(uint32_t index) { return TextOf(mEvents.data()[index].text[4].s); }

// Slot 10, 0xa1bcf0: the list's size (a signed byte difference over 0xa4).
int32_t cAnimScene::Count()
{
    // The list's end and begin as bytes: the original divides their difference (any difference) with a signed
    // division, where std::vector::size() would assume a whole number of events.
    const uint8_t *const words = reinterpret_cast<const uint8_t *>(&mEvents);
    const int32_t begin = *reinterpret_cast<const int32_t *>(words);
    const int32_t end = *reinterpret_cast<const int32_t *>(words + 4);
    return static_cast<int32_t>(static_cast<uint32_t>(end) - static_cast<uint32_t>(begin)) /
           static_cast<int32_t>(sizeof(SceneEvent));
}

// Slot 11, 0xa1bc00: the name, through its own slot 5.
const char *cAnimScene::GetSceneName() { return TextOf(mName); }

// ---- The hooks' adapters ----

namespace {
cAnimScene *FromSecondary(void *at)
{
    return reinterpret_cast<cAnimScene *>(static_cast<uint8_t *>(at) - cAnimScene::kSecondaryOffset);
}
cAnimScene *FromFace(void *at)
{
    return reinterpret_cast<cAnimScene *>(static_cast<uint8_t *>(at) - cAnimScene::kFaceOffset);
}
} // namespace

SceneEvent *__fastcall cAnimSceneAdapters::CopyEvent(SceneEvent *self, void *, const SceneEvent *other)
{
    [[msvc::forceinline_calls]] ::new (self) SceneEvent(*other);
    return self;
}
void __fastcall cAnimSceneAdapters::DestroyEvent(SceneEvent *self, void *)
{
    [[msvc::forceinline_calls]] self->~SceneEvent();
}
SceneEvent *__fastcall cAnimSceneAdapters::AssignEvent(SceneEvent *self, void *, const SceneEvent *other)
{
    [[msvc::forceinline_calls]] *self = *other;
    return self;
}
void __fastcall cAnimSceneAdapters::Destruct(cAnimScene *self, void *)
{
    [[msvc::forceinline_calls]] self->cAnimScene::~cAnimScene();
}
cAnimScene *__fastcall cAnimSceneAdapters::DeletingDestructor(cAnimScene *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cAnimScene::~cAnimScene();
    if (flags & 1) ::operator delete(self, cAnimScene::kSize);
    return self;
}
bool __fastcall cAnimSceneAdapters::QueryInterface(cAnimScene *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cAnimScene::QueryInterface(iid, out);
}
void __fastcall cAnimSceneAdapters::Read(void *secondary, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] FromSecondary(secondary)->cAnimScene::Read(reader);
}
cPersistTypeInfo *__fastcall cAnimSceneAdapters::GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromSecondary(secondary)->cAnimScene::GetTypeInfo();
    return out;
}
uint32_t __fastcall cAnimSceneAdapters::Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromSecondary(secondary)->cAnimScene::WriteScene(writer);
}
void __fastcall cAnimSceneAdapters::AddEvent(void *face, void *, float time, const char *anim, const char *object,
                                             const char *parent, const char *bone, const char *other)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimScene::AddEvent(time, anim, object, parent, bone, other);
}
void __fastcall cAnimSceneAdapters::Erase(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimScene::Erase(index);
}
void __fastcall cAnimSceneAdapters::Rebase(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cAnimScene::Rebase();
}
float __fastcall cAnimSceneAdapters::GetTime(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetTime(index);
}
const char *__fastcall cAnimSceneAdapters::GetAnimName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetAnimName(index);
}
const char *__fastcall cAnimSceneAdapters::GetObjectName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetObjectName(index);
}
const char *__fastcall cAnimSceneAdapters::GetParentName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetParentName(index);
}
const char *__fastcall cAnimSceneAdapters::GetBoneName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetBoneName(index);
}
const char *__fastcall cAnimSceneAdapters::GetOtherName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetOtherName(index);
}
int32_t __fastcall cAnimSceneAdapters::Count(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::Count();
}
const char *__fastcall cAnimSceneAdapters::GetName(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cAnimScene::GetSceneName();
}

} // namespace nGZSceneDBAnim
