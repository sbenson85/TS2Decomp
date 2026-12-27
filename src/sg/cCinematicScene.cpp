// nGZSceneDBAnim::cCinematicScene (lane 261120d, row AN-5d; real C++ inheritance since lane 261122k): life cycle,
// QueryInterface, the persist slots of the virtual base (Read, GetTypeInfo, Write) and the cICinematicScene face's
// bodies. Layout and RVAs: src/sg/cCinematicScene.h.
#include "sg/cCinematicScene.h"

#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/SGNodeInterfaces.h"

#include <new>

// The constructor's hook target (AN_cCinematicScene_Constructor, cCinematicScene.h).
#pragma comment(linker, "/alternatename:_AN_cCinematicScene_Constructor=??0cCinematicScene@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kTypeVersion = 4;
constexpr uint32_t kTypeNameSize = 0x20;          // a cRZString
constexpr char kTypeName[] = "cCinematicScene";   // the class's name (0xe66bc4)

// Write's keys (one per actor field; built and dropped: the writer is not handed them).
constexpr char kKeyActorName[] = "ActorName(%d)";
constexpr char kKeyRequired[] = "IsActorRequired(%d)";
constexpr char kKeyObjectName[] = "ActorSGObjectName(%d)";
constexpr char kKeyRenderGroups[] = "ActorCinematicRenderGroups(%d)";
constexpr char kKeyAutoCreate[] = "IsActorAutoCreate(%d)";
constexpr char kKeyAutoOrigin[] = "IsActorAutoOrigin(%d)";
constexpr char kKeyAutoModel[] = "ActorAutoModel(%d)";
constexpr char kKeyAutoAnimList[] = "ActorAutoAnimList(%d)";

struct TypeNameGuard {
    cPersistTypeInfo *type;
    ~TypeNameGuard()
    {
        if (type->mName) type->mName->Release();
    }
};

const char *TextOf(cRZString &text) { return static_cast<cIGZString &>(text).ToChar(); }

} // namespace

// 0xa1cf90: cSGResource's part (the vbptrs, vtables and vtordisps the compiler's), then the word at +0x2c 1, an empty
// name, an empty list and +0x5c 0.
cCinematicScene::cCinematicScene() = default;

// 0xa1d260: the actors destroyed (the list emptied) and the list's block freed, then the name destroyed; then
// cSGResource's destructor (the compiler's).
cCinematicScene::~cCinematicScene() = default;

// 0xa1d4a0 (cdecl): a new object, its block freed if the constructor throws; the virtual base found through the face's
// own vbptr, or null when there is no block.
void *cCinematicScene::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cCinematicScene *object;
    try {
        object = ::new (block) cCinematicScene;
    } catch (...) {
        ::operator delete(block);
        throw;
    }
    cICinematicScene *const face = object;
    return static_cast<nGZSceneGraph::cISGResource *>(face);
}

// 0xa1d5e0 (primary slot 0, ret 8): false without `out`; the face for cICinematicScene, the virtual base for
// cIGZPersistSerializable2 (AddRef'd through the virtual base); other iids go to cSGResource's.
bool cCinematicScene::QueryInterface(uint32_t iid, void **out)
{
    if (out == nullptr) return false;
    if (iid == kIid) {
        *out = static_cast<cICinematicScene *>(this);
    } else if (iid == kSerializableIid) {
        *out = static_cast<nGZSceneGraph::cISGResource *>(this);
    } else {
        return cSGResource::QueryInterface(iid, out);
    }
    static_cast<nGZSceneGraph::cISGResource *>(this)->AddRef();
    return true;
}

// 0xa1de00: a new cRZString holding the class's name (none when the allocation gives none), AddRef'd into the record;
// version 4 and the type id.
cPersistTypeInfo cCinematicScene::GetTypeInfo()
{
    cPersistTypeInfo info;
    void *const block = ::operator new(kTypeNameSize);
    ::cRZString *name = block ? static_cast<::cRZString *>(block)->Construct(kTypeName) : nullptr;
    info.mName = name;
    if (name) info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = kTypeVersion;
    return info;
}

// 0xa1d650: the type record, cSGResource's part and the name; at version 3 exactly one more text read twice into a
// local and dropped; a count and per actor its name and the required flag, then from version 3 its scene-graph object
// name, render groups, the two other flags, the auto model and the auto animation list (the others empty or zero);
// each actor appended through a local record. Then the word at +0x5c and, from version 2, the word at +0x2c.
void cCinematicScene::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo type;
    reader->ReadTypeInfo(&type);
    TypeNameGuard guard{&type};
    cSGResource::Read(reader);
    reader->GetGZStr(&mName);
    if (type.mVersion == 3) {
        SceneString dropped;
        reader->GetGZStr(&dropped.s);
        reader->GetGZStr(&dropped.s);
    }
    const uint32_t count = reader->GetUint32();
    for (uint32_t i = 0; i < count; ++i) {
        SceneString sgObject;
        SceneString actor;
        reader->GetGZStr(&actor.s);
        const uint8_t required = reader->GetBool();
        uint32_t groups = 0;
        uint8_t autoCreate = 0, autoOrigin = 0;
        SceneString model, animList;
        if (type.mVersion >= 3) {
            reader->GetGZStr(&sgObject.s);
            groups = reader->GetUint32();
            autoCreate = reader->GetBool();
            autoOrigin = reader->GetBool();
            reader->GetGZStr(&model.s);
            reader->GetGZStr(&animList.s);
        }
        const CinematicActor record(sgObject.s.ToChar(), actor.s.ToChar(), groups, required, autoCreate, autoOrigin,
                                    model.s.ToChar(), animList.s.ToChar());
        mActors.push_back(record);
    }
    mCameraActor = reader->GetUint32();
    if (type.mVersion >= 2) mPartCount = reader->GetUint32();
}

// 0xa1dec0.
void cCinematicScene::Write(ifaces::cIGZPersistWriter *writer) { WriteScene(writer); }

// Write's body: the type record (its name released), cSGResource's part, the name, the count, per actor its eight
// fields through the face's getters (the count re-read each round), then the words at +0x5c and +0x2c (through face
// slots 17 and 6); the last write's result back. The flags go through the writer's slot 4.
uint32_t cCinematicScene::WriteScene(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo type = cCinematicScene::GetTypeInfo();
        TypeNameGuard guard{&type};
        writer->WriteTypeInfo(&type);
    }
    cSGResource::WriteResource(writer);
    writer->WriteRZCharStr(TextOf(mName));
    writer->SetUint32(static_cast<uint32_t>(Count()));
    for (uint32_t i = 0; i < static_cast<uint32_t>(Count()); ++i) {
        SceneString key;
        key.s.Sprintf(kKeyActorName, i);
        writer->WriteRZCharStr(GetActorName(i));
        key.s.Sprintf(kKeyRequired, i);
        writer->SetUint8(IsRequired(i));
        key.s.Sprintf(kKeyObjectName, i);
        writer->WriteRZCharStr(GetSGObjectName(i));
        key.s.Sprintf(kKeyRenderGroups, i);
        writer->SetUint32(GetRenderGroups(i));
        key.s.Sprintf(kKeyAutoCreate, i);
        writer->SetUint8(IsAutoCreate(i));
        key.s.Sprintf(kKeyAutoOrigin, i);
        writer->SetUint8(IsAutoOrigin(i));
        key.s.Sprintf(kKeyAutoModel, i);
        writer->WriteRZCharStr(GetAutoModel(i));
        key.s.Sprintf(kKeyAutoAnimList, i);
        writer->WriteRZCharStr(GetAutoAnimList(i));
    }
    writer->SetUint32(GetCameraActor());
    return writer->SetUint32(GetUnidentified2c());
}

// 0xa1d596 / 0xa1d582 (thunks into 0xa1d5a0 / 0xa1d590): the records (the image's texts 0xe66a04 "_cine" and 0xe66a0c
// "5cs").
const void *cCinematicScene::GetRecord18() { return "_cine"; }
const void *cCinematicScene::GetRecord19() { return "5cs"; }

// ---- The face ----

// Slots 0, 5, 6 and 17: the two words (the image's folded bodies 0x2b7710, 0x9d8f10, 0x2b7410, 0x7d8120).
void cCinematicScene::SetUnidentified2c(uint32_t value) { mPartCount = value; }
void cCinematicScene::SetCameraActor(uint32_t value) { mCameraActor = value; }
uint32_t cCinematicScene::GetUnidentified2c() { return mPartCount; }
uint32_t cCinematicScene::GetCameraActor() { return mCameraActor; }

// Slot 1 (the image's adjustor 0xa1ddf0 into 0x1ad827, cRZString = const char *, on the name): the text up to its first
// zero byte; the name back.
void *cCinematicScene::SetName(const char *name)
{
    mName.mString.assign(name);
    return &mName;
}

// Slot 2, 0xa1d400: a record built from the arguments (the auto model and list skipped when null), appended.
void cCinematicScene::AddActor(const char *sgObject, const char *actor, uint32_t groups, uint8_t required,
                               uint8_t autoCreate, uint8_t autoOrigin, const char *model, const char *animList)
{
    const CinematicActor record(sgObject, actor, groups, required, autoCreate, autoOrigin, model, animList);
    mActors.push_back(record);
}

// Slot 3, 0xa1dd10: the actor at `index` erased (unchecked).
void cCinematicScene::Erase(uint32_t index) { mActors.erase(mActors.begin() + index); }

// Slot 4, 0xa1ddc0: an actor's auto animation list set from text (to its first zero byte); the string back.
void *cCinematicScene::SetAutoAnimList(uint32_t index, const char *text)
{
    SceneString &list = mActors.data()[index].autoAnimList;
    list.Assign(text);
    return &list.s;
}

// Slot 7 (the image's folded 0x9e9170): the name, through its own slot 5.
const char *cCinematicScene::GetSceneName() { return TextOf(mName); }

// Slots 8, 9, 14 and 15: an actor's text, through that string's own slot 5.
const char *cCinematicScene::GetSGObjectName(uint32_t index) { return TextOf(mActors.data()[index].sgObjectName.s); }
const char *cCinematicScene::GetActorName(uint32_t index) { return TextOf(mActors.data()[index].actorName.s); }
const char *cCinematicScene::GetAutoModel(uint32_t index) { return TextOf(mActors.data()[index].autoModel.s); }
const char *cCinematicScene::GetAutoAnimList(uint32_t index) { return TextOf(mActors.data()[index].autoAnimList.s); }

// Slots 10-13.
uint32_t cCinematicScene::GetRenderGroups(uint32_t index) { return mActors.data()[index].renderGroups; }
uint8_t cCinematicScene::IsRequired(uint32_t index) { return mActors.data()[index].required; }
uint8_t cCinematicScene::IsAutoCreate(uint32_t index) { return mActors.data()[index].autoCreate; }
uint8_t cCinematicScene::IsAutoOrigin(uint32_t index) { return mActors.data()[index].autoOrigin; }

// Slot 16, 0xa1d5b0: the list's size (a signed byte difference over 0x88).
int32_t cCinematicScene::Count() { return static_cast<int32_t>(mActors.size()); }

// ---- The hooks' adapters ----

namespace {
cCinematicScene *FromSecondary(void *at)
{
    return reinterpret_cast<cCinematicScene *>(static_cast<uint8_t *>(at) - cCinematicScene::kSecondaryOffset);
}
cCinematicScene *FromFace(void *at)
{
    return reinterpret_cast<cCinematicScene *>(static_cast<uint8_t *>(at) - cCinematicScene::kFaceOffset);
}
} // namespace

using A = cCinematicSceneAdapters;

void __fastcall A::Destruct(cCinematicScene *self, void *)
{
    [[msvc::forceinline_calls]] self->cCinematicScene::~cCinematicScene();
}
cCinematicScene *__fastcall A::DeletingDestructor(cCinematicScene *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cCinematicScene::~cCinematicScene();
    if (flags & 1) ::operator delete(self, cCinematicScene::kSize);
    return self;
}
bool __fastcall A::QueryInterface(cCinematicScene *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cCinematicScene::QueryInterface(iid, out);
}
void __fastcall A::Read(void *secondary, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] FromSecondary(secondary)->cCinematicScene::Read(reader);
}
cPersistTypeInfo *__fastcall A::GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out)
{
    [[msvc::forceinline_calls]] *out = FromSecondary(secondary)->cCinematicScene::GetTypeInfo();
    return out;
}
uint32_t __fastcall A::Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromSecondary(secondary)->cCinematicScene::WriteScene(writer);
}
void __fastcall A::AddActor(void *face, void *, const char *sgObject, const char *actor, uint32_t groups,
                            uint8_t required, uint8_t autoCreate, uint8_t autoOrigin, const char *model,
                            const char *animList)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCinematicScene::AddActor(sgObject, actor, groups, required, autoCreate,
                                                                         autoOrigin, model, animList);
}
void __fastcall A::Erase(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromFace(face)->cCinematicScene::Erase(index);
}
void *__fastcall A::SetAutoAnimList(void *face, void *, uint32_t index, const char *text)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::SetAutoAnimList(index, text);
}
const char *__fastcall A::GetSGObjectName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::GetSGObjectName(index);
}
const char *__fastcall A::GetActorName(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::GetActorName(index);
}
uint32_t __fastcall A::GetRenderGroups(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::GetRenderGroups(index);
}
uint8_t __fastcall A::IsRequired(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::IsRequired(index);
}
uint8_t __fastcall A::IsAutoCreate(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::IsAutoCreate(index);
}
uint8_t __fastcall A::IsAutoOrigin(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::IsAutoOrigin(index);
}
const char *__fastcall A::GetAutoModel(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::GetAutoModel(index);
}
const char *__fastcall A::GetAutoAnimList(void *face, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::GetAutoAnimList(index);
}
int32_t __fastcall A::Count(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cCinematicScene::Count();
}

} // namespace nGZSceneDBAnim
