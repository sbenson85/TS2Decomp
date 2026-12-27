#pragma once
#include "rz/cRZString.h"
#include "sg/cSGResource.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct cPersistTypeInfo;
namespace ifaces {
class cIGZPersistReader;
class cIGZPersistWriter;
} // namespace ifaces

// nGZSceneDBAnim::cAnimScene (lane 261120c, row AN-5c; real C++ inheritance since lane 261122k): a cSGResource-derived
// list of timed animation events (a scene script), streamed as the "cAnimScene" type (id 0x499743e5, versions 1-4).
// The RTTI's bases: cSGResource, then virtual cIAnimScene (itself on virtual cISGResource). RVAs are 1.18.0.187.
//
// Layout (0x6c bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe668b0, 13 slots: cGZPersistResource's, slot 0 QueryInterface 0xa1bd90, slot
//         12 the deleting destructor 0xa1b8c0); +0x04..+0x1b cGZPersistResource's fields; +0x1c vbptr (the image's
//         vbtable 0xe66980: {-0x1c, 0x40, 0x48}: word 1 the cISGResource virtual base at +0x5c, word 2 the face at +0x64)
//   +0x20..+0x2b cSGResource's fields
//   +0x2c std::vector<SceneEvent> (begin, end, capacity)
//   +0x38 cRZString: the scene's name (face slots 3 and 11, stream version 4)
//   +0x58 vtordisp of the virtual base; +0x5c the virtual base cISGResource (the image's vtable 0xe668e8, 25 slots: 3
//         Read, 4 GetTypeInfo, 5 Write, 18 / 19 the records; the rest cSGResource's)
//   +0x60 vtordisp of the face; +0x64 the cIAnimScene face (the image's vtable 0xe66950, 12 slots); +0x68 the face's own
//         vbptr (the image's vbtable 0xe6698c)
//
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0x5c, + 0x64) behind the
// compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cAnimSceneAdapters.
namespace nGZSceneDBAnim {

// A cRZString member or local built and destroyed by hand, as the original's inlined code does: the copy is the
// std::string's copy (0x141eb3 with the whole string), the assignment the text alone (SString::AssignText's work).
struct SceneString {
    union {
        cRZString s;
    };
    SceneString() { s.Construct(); }
    SceneString(const SceneString &other) { s.Construct(other.s, 0, ~0u); }
    SceneString &operator=(const SceneString &other)
    {
        if (&s.mString != &other.s.mString) s.mString.assign(other.s.mString.c_str(), other.s.mString.size());
        return *this;
    }
    ~SceneString() { s.Destruct(); }
    // 0x1ad827 (cRZString = const char *): the text up to its first zero byte.
    void Assign(const char *text) { s.mString.assign(text); }
};
static_assert(sizeof(SceneString) == 0x20, "cRZString");

// One event (0xa4 bytes; the stream's field names from Write's keys). Its special members are the image's 0xa1b310
// (built from a time and five texts), 0xa1b100 (copy), 0xa1b860 (assignment) and 0xa1b5f0 (destructor); the vector's
// helpers (0xa1ae30 _Emplace_reallocate, 0xa1b090 _Uninitialized_copy, 0xa1b530 _Destroy_range, 0xa1b560 _Tidy) are
// the library's. No move: the vector copies and assigns, as the image's does.
struct SceneEvent {
    float time;            // +0x00 "Ticks"
    SceneString text[5];   // +0x04 "AnimName", +0x24 "ObjectName", +0x44 "ParentName", +0x64 "BoneName",
                           // +0x84 "OtherObjectName"
    SceneEvent(float t, const char *anim, const char *object, const char *parent, const char *bone,
               const char *other)
        : time(t)
    {
        text[0].Assign(anim);
        text[1].Assign(object);
        text[2].Assign(parent);
        text[3].Assign(bone);
        text[4].Assign(other);
    }
    SceneEvent(const SceneEvent &) = default;
    SceneEvent &operator=(const SceneEvent &) = default;
    ~SceneEvent() = default;
};
static_assert(sizeof(SceneEvent) == 0xa4 && offsetof(SceneEvent, text) == 4, "SceneEvent layout");

// cIAnimScene (iid 0x499743df): the face the scene's users call. Its own vtable (+0x64 in the class) of 12 slots, its
// own vbptr to cISGResource.
class cIAnimScene : public virtual nGZSceneGraph::cISGResource {
public:
    virtual void AddEvent(float time, const char *anim, const char *object, const char *parent, const char *bone,
                          const char *other) = 0;            // 0
    virtual void Erase(uint32_t index) = 0;                  // 1
    virtual void Rebase() = 0;                               // 2
    virtual void *SetName(const char *name) = 0;             // 3
    virtual float GetTime(uint32_t index) = 0;               // 4
    virtual const char *GetAnimName(uint32_t index) = 0;     // 5
    virtual const char *GetObjectName(uint32_t index) = 0;   // 6
    virtual const char *GetParentName(uint32_t index) = 0;   // 7
    virtual const char *GetBoneName(uint32_t index) = 0;     // 8
    virtual const char *GetOtherName(uint32_t index) = 0;    // 9
    virtual int32_t Count() = 0;                             // 10
    virtual const char *GetSceneName() = 0;                  // 11 (not GetName: that would override cISGResource's slot 17)
};

// C4250: cSGResource's overrides of the virtual base's slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cAnimScene : public nGZSceneGraph::cSGResource, public virtual cIAnimScene {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kTypeId = 0x499743e5;
    static constexpr uint32_t kIid = 0x499743df;           // cIAnimScene: the face
    static constexpr uint32_t kSerializableIid = 0x5b0aaa74; // cIGZPersistSerializable2: the virtual base
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kSecondaryOffset = 0x5c, kFaceOffset = 0x64;

    // 0xa1bc10 (cdecl): a new object (most derived; its block freed if the constructor throws), handed out as the
    // virtual base reached through the face's own vbptr.
    static void *__cdecl Create();

    // 0xa1b460 (ret 4: the most-derived flag): the vbptrs and the bases' vtables when most derived, cSGResource's part,
    // the class's vtables and vtordisps, then an empty event list and an empty name.
    cAnimScene();
    // 0xa1b790: the class's vtables back, the events destroyed (the list emptied), the name destroyed, the list's block
    // freed; then cSGResource's destructor. Primary slot 12 is the deleting destructor 0xa1b8c0.
    ~cAnimScene() override;
    cAnimScene(const cAnimScene &) = delete;
    cAnimScene &operator=(const cAnimScene &) = delete;

    // ---- the primary vtable (and the virtual base's slot 0) ----
    // 0xa1bd90 (ret 8): false without `out`; the face for cIAnimScene, the virtual base for cIGZPersistSerializable2
    // (AddRef'd through the virtual base); other iids go to cSGResource's.
    bool QueryInterface(uint32_t iid, void **out) override;

    // ---- the virtual base cISGResource (this = object + 0x5c) ----
    void Read(ifaces::cIGZPersistReader *reader) override;  // slot 3, 0xa1be00 (ret 4, EH)
    cPersistTypeInfo GetTypeInfo() override;                 // slot 4, 0xa1c5e0 (ret 4)
    void Write(ifaces::cIGZPersistWriter *writer) override; // slot 5, 0xa1c690 (ret 4, EH): WriteScene's work
    const void *GetRecord18() override;                      // slot 18, 0xa1bce0: "_ansc" (the image's 0xe66804)
    const void *GetRecord19() override;                      // slot 19, 0xa1bcd0: the image's 0xe6680c
    // Write's body; returns the name write's answer (the slot returns nothing, as the referent interface declares it;
    // the image's eax, which the hook's adapter passes on).
    uint32_t WriteScene(ifaces::cIGZPersistWriter *writer);

    // ---- the cIAnimScene face (this = object + 0x64) ----
    void AddEvent(float time, const char *anim, const char *object, const char *parent, const char *bone,
                  const char *other) override;           // 0, 0xa1b8f0 (ret 0x18, EH)
    void Erase(uint32_t index) override;                 // 1, 0xa1c490
    void Rebase() override;                              // 2, 0xa1bab0
    void *SetName(const char *name) override;            // 3: the image's adjustor 0xa1c570 into 0x1ad827 on the name
    float GetTime(uint32_t index) override;              // 4, 0xa1c5c0 (x87 st0)
    const char *GetAnimName(uint32_t index) override;    // 5, 0xa1bbb0
    const char *GetObjectName(uint32_t index) override;  // 6, 0xa1bd10
    const char *GetParentName(uint32_t index) override;  // 7, 0xa1bd60
    const char *GetBoneName(uint32_t index) override;    // 8, 0xa1bbe0
    const char *GetOtherName(uint32_t index) override;   // 9, 0xa1bd30
    int32_t Count() override;                            // 10, 0xa1bcf0
    const char *GetSceneName() override;                 // 11, 0xa1bc00

    // Destroyed by hand, in the image's order (the list emptied, the name, then the list's block).
    union {
        std::vector<SceneEvent> mEvents; // +0x2c
    };
    union {
        cRZString mName;                 // +0x38
    };
};
#pragma warning(pop)
static_assert(sizeof(std::vector<SceneEvent>) == 0xc, "vector: three pointers");
static_assert(sizeof(cAnimScene) == cAnimScene::kSize && offsetof(cAnimScene, mEvents) == 0x2c &&
                  offsetof(cAnimScene, mName) == 0x38,
              "cAnimScene layout");

// The RVA hooks' entry points (src/hook/tables/AnimResources.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes.
struct cAnimSceneAdapters {
    static void __fastcall Destruct(cAnimScene *self, void *);                                    // 0xa1b790
    static cAnimScene *__fastcall DeletingDestructor(cAnimScene *self, void *, uint32_t flags);   // 0xa1b8c0
    static bool __fastcall QueryInterface(cAnimScene *self, void *, uint32_t iid, void **out);    // 0xa1bd90
    static void __fastcall Read(void *secondary, void *, ifaces::cIGZPersistReader *reader);      // 0xa1be00
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out); // 0xa1c5e0
    static uint32_t __fastcall Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer); // 0xa1c690
    static void __fastcall AddEvent(void *face, void *, float time, const char *anim, const char *object,
                                    const char *parent, const char *bone, const char *other);    // 0xa1b8f0
    static void __fastcall Erase(void *face, void *, uint32_t index);                             // 0xa1c490
    static void __fastcall Rebase(void *face, void *);                                            // 0xa1bab0
    static float __fastcall GetTime(void *face, void *, uint32_t index);                          // 0xa1c5c0
    static const char *__fastcall GetAnimName(void *face, void *, uint32_t index);                // 0xa1bbb0
    static const char *__fastcall GetObjectName(void *face, void *, uint32_t index);              // 0xa1bd10
    static const char *__fastcall GetParentName(void *face, void *, uint32_t index);              // 0xa1bd60
    static const char *__fastcall GetBoneName(void *face, void *, uint32_t index);                // 0xa1bbe0
    static const char *__fastcall GetOtherName(void *face, void *, uint32_t index);               // 0xa1bd30
    static int32_t __fastcall Count(void *face, void *);                                          // 0xa1bcf0
    static const char *__fastcall GetName(void *face, void *);                                    // 0xa1bc00
    // SceneEvent's special members (the compiler's, here as in the image).
    static SceneEvent *__fastcall CopyEvent(SceneEvent *self, void *, const SceneEvent *other);   // 0xa1b100
    static void __fastcall DestroyEvent(SceneEvent *self, void *);                                // 0xa1b5f0
    static SceneEvent *__fastcall AssignEvent(SceneEvent *self, void *, const SceneEvent *other); // 0xa1b860
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cAnimScene.cpp). A code address.
extern "C" const uint8_t AN_cAnimScene_Constructor;

} // namespace nGZSceneDBAnim
