#pragma once
#include "sg/cAnimScene.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct cPersistTypeInfo;
namespace ifaces {
class cIGZPersistReader;
class cIGZPersistWriter;
} // namespace ifaces

// nGZSceneDBAnim::cCinematicScene (lane 261120d, row AN-5d; real C++ inheritance since lane 261122k): a
// cSGResource-derived list of the actors of a cinematic (each a name, a scene-graph object name, render groups, three
// flags, an auto model and an auto animation list), streamed as the "cCinematicScene" type (id 0x4d51f042, versions
// 1-4). The RTTI's bases: cSGResource, then virtual cICinematicScene (itself on virtual cISGResource), as cAnimScene's.
// RVAs are 1.18.0.187.
//
// Layout (0x74 bytes; the compiler's, checked below; cAnimScene's with two words more):
//   +0x00 primary vtable (the image's 0xe66ac8); +0x04..+0x1b cGZPersistResource's fields; +0x1c vbptr (the image's
//         vbtable 0xe66bb0: {-0x1c, 0x48, 0x50}: word 1 the cISGResource virtual base at +0x64, word 2 the face at
//         +0x6c)
//   +0x20..+0x2b cSGResource's fields
//   +0x2c u32 (1 when built; stream version 2 up; face slots 0 and 6)
//   +0x30 cRZString: the scene's name (face slots 1 and 7)
//   +0x50 std::vector<CinematicActor> (begin, end, capacity)
//   +0x5c u32 (0 when built; face slots 5 and 17)
//   +0x60 vtordisp of the virtual base; +0x64 the virtual base cISGResource (the image's vtable 0xe66b00, 25 slots: 3
//         Read, 4 GetTypeInfo, 5 Write, 18 / 19 the records; the rest cSGResource's)
//   +0x68 vtordisp of the face; +0x6c the cICinematicScene face (the image's vtable 0xe66b68, 18 slots); +0x70 the
//         face's own vbptr (the image's vbtable 0xe66bbc)
//
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x64, + 0x6c) behind the
// compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cCinematicSceneAdapters.
namespace nGZSceneDBAnim {

// One actor (0x88 bytes; the stream's field names from Write's keys). Its special members are the image's 0xa1ce60
// (built from four texts, the last two skipped when null, a word and three flags), 0xa1ccb0 (copy: the strings' whole
// std::string copies), the inlined assignment (texts by SString::AssignText's work) and 0xa1d120 (destructor, reverse
// order). The vector's helpers (0xa1c9e0 _Emplace_reallocate, 0xa1d090 _Tidy, 0xa1c9b0, 0xa1cc40, 0xa1d060) are the
// library's. No move: the vector copies and assigns, as the image's does. Byte +0x47 is never written by any of them.
struct CinematicActor {
    SceneString sgObjectName;  // +0x00 "ActorSGObjectName"
    SceneString actorName;     // +0x20 "ActorName"
    uint32_t renderGroups;     // +0x40 "ActorCinematicRenderGroups"
    uint8_t required;          // +0x44 "IsActorRequired"
    uint8_t autoCreate;        // +0x45 "IsActorAutoCreate"
    uint8_t autoOrigin;        // +0x46 "IsActorAutoOrigin"
    uint8_t unset;             // +0x47: left as the block had it
    SceneString autoModel;     // +0x48 "ActorAutoModel"
    SceneString autoAnimList;  // +0x68 "ActorAutoAnimList"

    CinematicActor(const char *sgObject, const char *actor, uint32_t groups, uint8_t isRequired, uint8_t isAutoCreate,
                   uint8_t isAutoOrigin, const char *model, const char *animList)
        : renderGroups(groups), required(isRequired), autoCreate(isAutoCreate), autoOrigin(isAutoOrigin)
    {
        sgObjectName.Assign(sgObject);
        actorName.Assign(actor);
        if (model) autoModel.Assign(model);
        if (animList) autoAnimList.Assign(animList);
    }
    CinematicActor(const CinematicActor &other)
        : sgObjectName(other.sgObjectName), actorName(other.actorName), renderGroups(other.renderGroups),
          required(other.required), autoCreate(other.autoCreate), autoOrigin(other.autoOrigin),
          autoModel(other.autoModel), autoAnimList(other.autoAnimList)
    {
    }
    CinematicActor &operator=(const CinematicActor &other)
    {
        sgObjectName = other.sgObjectName;
        actorName = other.actorName;
        renderGroups = other.renderGroups;
        required = other.required;
        autoCreate = other.autoCreate;
        autoOrigin = other.autoOrigin;
        autoModel = other.autoModel;
        autoAnimList = other.autoAnimList;
        return *this;
    }
    ~CinematicActor() = default;
};
static_assert(sizeof(CinematicActor) == 0x88 && offsetof(CinematicActor, renderGroups) == 0x40 &&
              offsetof(CinematicActor, autoModel) == 0x48 && offsetof(CinematicActor, autoAnimList) == 0x68,
              "CinematicActor layout");


// cICinematicScene (iid 0x2d51f03a): the face the scene's users call. Its own vtable (+0x6c in the class) of 18 slots,
// its own vbptr to cISGResource.
class cICinematicScene : public virtual nGZSceneGraph::cISGResource {
public:
    // +0x2c: how many camera animations the scene has; SetUpCinematic (0x2530c0) finds them by the scene's name, numbered
    // from 1 when there are several.
    virtual void SetUnidentified2c(uint32_t value) = 0;                                    // 0
    virtual void *SetName(const char *name) = 0;                                   // 1
    virtual void AddActor(const char *sgObject, const char *actor, uint32_t groups, uint8_t required,
                          uint8_t autoCreate, uint8_t autoOrigin, const char *model, const char *animList) = 0; // 2
    virtual void Erase(uint32_t index) = 0;                                        // 3
    virtual void *SetAutoAnimList(uint32_t index, const char *text) = 0;           // 4
    // +0x5c: the index of the actor the camera is placed on (SetUpCinematic's selected actor).
    virtual void SetCameraActor(uint32_t value) = 0;                                    // 5
    virtual uint32_t GetUnidentified2c() = 0;                                              // 6
    virtual const char *GetSceneName() = 0; // 7 (not GetName: that would override cISGResource's slot 17)
    virtual const char *GetSGObjectName(uint32_t index) = 0;                       // 8
    virtual const char *GetActorName(uint32_t index) = 0;                          // 9
    virtual uint32_t GetRenderGroups(uint32_t index) = 0;                          // 10
    virtual uint8_t IsRequired(uint32_t index) = 0;                                // 11
    virtual uint8_t IsAutoCreate(uint32_t index) = 0;                              // 12
    virtual uint8_t IsAutoOrigin(uint32_t index) = 0;                              // 13
    virtual const char *GetAutoModel(uint32_t index) = 0;                          // 14
    virtual const char *GetAutoAnimList(uint32_t index) = 0;                       // 15
    virtual int32_t Count() = 0;                                                   // 16
    virtual uint32_t GetCameraActor() = 0;                                              // 17
};

// C4250: cSGResource's overrides of the virtual base's slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cCinematicScene : public nGZSceneGraph::cSGResource, public virtual cICinematicScene {
public:
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kTypeId = 0x4d51f042;
    static constexpr uint32_t kIid = 0x2d51f03a;             // cICinematicScene: the face
    static constexpr uint32_t kSerializableIid = 0x5b0aaa74; // cIGZPersistSerializable2: the virtual base
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kSecondaryOffset = 0x64, kFaceOffset = 0x6c;

    // 0xa1d4a0 (cdecl): a new object (most derived; its block freed if the constructor throws), handed out as the
    // virtual base reached through the face's own vbptr.
    static void *__cdecl Create();

    // 0xa1cf90 (ret 4: the most-derived flag): cSGResource's part, the class's vtables and vtordisps, then the word at
    // +0x2c 1, an empty name, an empty list and +0x5c 0.
    cCinematicScene();
    // 0xa1d260: the actors destroyed (the list emptied) and the list's block freed, then the name destroyed; then
    // cSGResource's destructor. Primary slot 12 is the deleting destructor 0xa1d330.
    ~cCinematicScene() override;
    cCinematicScene(const cCinematicScene &) = delete;
    cCinematicScene &operator=(const cCinematicScene &) = delete;

    // ---- the primary vtable (and the virtual base's slot 0) ----
    // 0xa1d5e0 (ret 8): false without `out`; the face for cICinematicScene, the virtual base for
    // cIGZPersistSerializable2 (AddRef'd through the virtual base); other iids go to cSGResource's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- the virtual base cISGResource (this = object + 0x64) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // slot 3, 0xa1d650 (ret 4, EH)
    cPersistTypeInfo GetTypeInfo() override;                 // slot 4, 0xa1de00 (ret 4)
    void Write(ifaces::cIGZPersistWriter *writer) override; // slot 5, 0xa1dec0 (ret 4, EH): WriteScene's work
    const void *GetRecord18() override;                      // slot 18, 0xa1d596: "_cine" (the image's 0xe66a04)
    const void *GetRecord19() override;                      // slot 19, 0xa1d582: "5cs" (the image's 0xe66a0c)
    // Write's body; returns the last write's answer (the slot returns nothing, as the referent interface declares it;
    // the image's eax, which the hook's adapter passes on).
    uint32_t WriteScene(ifaces::cIGZPersistWriter *writer);

    // ---- the cICinematicScene face (this = object + 0x6c). Slots 0, 5, 6, 7 and 17 are the image's bodies folded with
    // other classes' (shared_vf_*: 0x2b76fa, 0x9d8ef9, 0x2b7400, 0x9e915f, 0x9d5513), slot 1 an adjustor into
    // cRZString's assignment from text (0xa1ddf0): never hooked; ours are reached through our vtables alone. ----
    void SetUnidentified2c(uint32_t value) override;                                    // 0
    void *SetName(const char *name) override;                                   // 1
    void AddActor(const char *sgObject, const char *actor, uint32_t groups, uint8_t required, uint8_t autoCreate,
                  uint8_t autoOrigin, const char *model, const char *animList) override; // 2, 0xa1d400 (ret 0x20, EH)
    void Erase(uint32_t index) override;                                        // 3, 0xa1dd10
    void *SetAutoAnimList(uint32_t index, const char *text) override;           // 4, 0xa1ddc0 (ret 8): the string
    void SetCameraActor(uint32_t value) override;                                    // 5
    uint32_t GetUnidentified2c() override;                                              // 6
    const char *GetSceneName() override;                                        // 7: the name's slot 5
    const char *GetSGObjectName(uint32_t index) override;                       // 8, 0xa1d3e0
    const char *GetActorName(uint32_t index) override;                          // 9, 0xa1d3c0
    uint32_t GetRenderGroups(uint32_t index) override;                          // 10, 0xa1d3a0
    uint8_t IsRequired(uint32_t index) override;                                // 11, 0xa1d570 (al only)
    uint8_t IsAutoCreate(uint32_t index) override;                              // 12, 0xa1d530 (al only)
    uint8_t IsAutoOrigin(uint32_t index) override;                              // 13, 0xa1d550 (al only)
    const char *GetAutoModel(uint32_t index) override;                          // 14, 0xa1d380
    const char *GetAutoAnimList(uint32_t index) override;                       // 15, 0xa1d360
    int32_t Count() override;                                                   // 16, 0xa1d5b0
    uint32_t GetCameraActor() override;                                              // 17

    uint32_t mPartCount = 1;                    // +0x2c
    cRZString mName;                                 // +0x30
    std::vector<CinematicActor> mActors;             // +0x50
    uint32_t mCameraActor = 0;                    // +0x5c
};
#pragma warning(pop)
static_assert(sizeof(std::vector<CinematicActor>) == 0xc, "vector: three pointers");
static_assert(sizeof(cCinematicScene) == cCinematicScene::kSize && offsetof(cCinematicScene, mPartCount) == 0x2c &&
                  offsetof(cCinematicScene, mName) == 0x30 && offsetof(cCinematicScene, mActors) == 0x50 &&
                  offsetof(cCinematicScene, mCameraActor) == 0x5c,
              "cCinematicScene layout");

// The RVA hooks' entry points (src/hook/tables/AnimResources.cpp): each the class's member, called qualified, `this`
// from the static distance of the face the image's body takes.
struct cCinematicSceneAdapters {
    static void __fastcall Destruct(cCinematicScene *self, void *);                                    // 0xa1d260
    static cCinematicScene *__fastcall DeletingDestructor(cCinematicScene *self, void *, uint32_t flags); // 0xa1d330
    static bool __fastcall QueryInterface(cCinematicScene *self, void *, uint32_t iid, void **out);    // 0xa1d5e0
    static void __fastcall Read(void *secondary, void *, ifaces::cIGZPersistReader *reader);           // 0xa1d650
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out);   // 0xa1de00
    static uint32_t __fastcall Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer);      // 0xa1dec0
    static void __fastcall AddActor(void *face, void *, const char *sgObject, const char *actor, uint32_t groups,
                                    uint8_t required, uint8_t autoCreate, uint8_t autoOrigin, const char *model,
                                    const char *animList);                                             // 0xa1d400
    static void __fastcall Erase(void *face, void *, uint32_t index);                                  // 0xa1dd10
    static void *__fastcall SetAutoAnimList(void *face, void *, uint32_t index, const char *text);     // 0xa1ddc0
    static const char *__fastcall GetSGObjectName(void *face, void *, uint32_t index);                 // 0xa1d3e0
    static const char *__fastcall GetActorName(void *face, void *, uint32_t index);                    // 0xa1d3c0
    static uint32_t __fastcall GetRenderGroups(void *face, void *, uint32_t index);                    // 0xa1d3a0
    static uint8_t __fastcall IsRequired(void *face, void *, uint32_t index);                          // 0xa1d570
    static uint8_t __fastcall IsAutoCreate(void *face, void *, uint32_t index);                        // 0xa1d530
    static uint8_t __fastcall IsAutoOrigin(void *face, void *, uint32_t index);                        // 0xa1d550
    static const char *__fastcall GetAutoModel(void *face, void *, uint32_t index);                    // 0xa1d380
    static const char *__fastcall GetAutoAnimList(void *face, void *, uint32_t index);                 // 0xa1d360
    static int32_t __fastcall Count(void *face, void *);                                               // 0xa1d5b0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cCinematicScene.cpp). A code
// address.
extern "C" const uint8_t AN_cCinematicScene_Constructor;

} // namespace nGZSceneDBAnim
