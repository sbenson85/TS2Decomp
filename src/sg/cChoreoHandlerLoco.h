#pragma once
#include "sg/cChoreoHandler.h"
#include "sg/cLocoSet.h" // cILocoSet

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cChoreoHandlerLoco (lane 261124n, row CH-2): the handler of locomotion requests (cChoreoRequestLoco,
// kind 2). A started request with a path gets a locomotion animation (cActiveAnimLoco). The handler also keeps the
// node's locomotion set (cILocoSet) and a counted list of entries the locomotion animation reads through its own
// interface (cIChoreoHandlerLoco). RVAs are 1.18.0.187.
//
// The RTTI's bases: virtual cIChoreoHandlerLoco (on virtual cIChoreoHandler), then cChoreoHandler. 0x5c bytes:
//   +0x00 the primary vtable (0xe6774c: the deleting destructor 0xa23a90, SetTick), +0x04 the vbptr
//   +0x08 .. +0x2c the base's members, +0x2c the locomotion set, +0x30 the entries
//   +0x3c vtordisp, +0x40 the unknown (0xe67758: QI 0xa23e69), +0x44 vtordisp, +0x48 the cIChoreoHandler face (0xe67768:
//   slot 9 Handle, slot 15 Kind), +0x50 vtordisp, +0x54 the cIChoreoHandlerLoco face (0xe677ac, 8 slots)
// The cIChoreoHandler face bodies are the base's (this = face's base place +0x38); the own face's bodies take
// this = +0x54.
// The bodies cChoreoHandler gives the virtual bases' slots are their final overriders (C4250, via dominance).
#pragma warning(push)
#pragma warning(disable : 4250)
namespace nGZSceneDBAnim {

// cIChoreoHandlerLoco (iid 0xdc152dbf): 8 slots after its vbptr's virtual bases.
class cIChoreoHandlerLoco : public virtual cIChoreoHandler {
public:
    static constexpr uint32_t kIid = 0xdc152dbf;
    virtual void SetLocoSet(cILocoSet *set) = 0;          // 0: counted
    virtual void PushEntry(ChoreoFace *entry) = 0;        // 1: appended, counted
    virtual void RemoveEntryAt(uint32_t index) = 0;       // 2: the rest moved down
    virtual cILocoSet *LocoSet() = 0;                     // 3: uncounted
    virtual ChoreoFace *EntryAt(int32_t index) = 0;       // 4: unchecked
    virtual ChoreoFace *FindEntry(uint32_t id) = 0;       // 5: the first entry whose slot 4 answers `id`
    virtual int32_t IndexOfEntry(ChoreoFace *entry) = 0;  // 6: -1 when absent
    virtual int32_t EntryCount() = 0;                     // 7
};

class cChoreoHandlerLoco : public virtual cIChoreoHandlerLoco, public cChoreoHandler {
public:
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kKind = 1;
    static constexpr int32_t kLocoFace = 0x54; // the own face's place, the `this` of its bodies
    // The shared virtual bases' places in this layout (the own entries before them move them 0x10 on from the base's):
    // the `this` of this class's QueryInterface and Handle bodies.
    static constexpr int32_t kUnknown = 0x40, kFace = 0x48;
    // The locomotion request's interface (cIChoreoRequestLoco), asked of a request of kind 2.
    static constexpr uint32_t kIidRequestLoco = 0xdc1d0085;
    static constexpr uint32_t kClassLoco = 0xbc15313f, kIidLoco = 0x3c15313a; // the locomotion animation made

    using EntryVector = std::vector<ChoreoFaceRef>;

    static constexpr uint32_t kClassId = 0x7c152dc7;
    static void *Create(); // 0xa23bb0: a new handler's cIGZUnknown
    static uint32_t ClassId(); // 0xa23c20 (the framework's registration 0x9d0c60 asks it)
    cChoreoHandlerLoco();  // 0xa23880
    // 0xa23990: the set released, then the entries removed from the front (RemoveEntryAt(0) while EntryCount), qualified.
    ~cChoreoHandlerLoco() override;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa23e80 (thunk 0xa23e69): 0xdc152dbf, then the base's
    // 0xa23c30: an ended request goes to the base; a started request of kind 2 whose path is set gets a locomotion animation.
    bool Handle(void *request, bool add) override;
    uint32_t Kind() override; // 15, shared 0x15e510: 1

    void SetLocoSet(cILocoSet *set) override;     // 0, 0xa23fe0 (thunk 0xa23fd7)
    void PushEntry(ChoreoFace *entry) override;   // 1, 0xa23ae0
    void RemoveEntryAt(uint32_t index) override;  // 2, 0xa23f00
    cILocoSet *LocoSet() override;                // 3, shared 0x2b6360
    ChoreoFace *EntryAt(int32_t index) override;  // 4, shared 0xa23de0
    ChoreoFace *FindEntry(uint32_t id) override;  // 5, 0xa23e00
    int32_t IndexOfEntry(ChoreoFace *entry) override; // 6, 0xa23da0
    int32_t EntryCount() override;                // 7, shared 0x2bbcb0

    fx::CountedRef<cILocoSet> mLocoSet; // +0x2c
    EntryVector mEntries;               // +0x30
};
static_assert(sizeof(cChoreoHandlerLoco) == cChoreoHandlerLoco::kSize &&
                  offsetof(cChoreoHandlerLoco, mLocoSet) == 0x2c && offsetof(cChoreoHandlerLoco, mEntries) == 0x30,
              "cChoreoHandlerLoco layout");

struct cChoreoHandlerLocoAdapters {
    static void __fastcall Destruct(cChoreoHandlerLoco *self, void *);
    static cChoreoHandlerLoco *__fastcall DeletingDestructor(cChoreoHandlerLoco *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static bool __fastcall Handle(void *face, void *, void *request, bool add);
    // The cIChoreoHandlerLoco bodies (this = the own face).
    static void __fastcall SetLocoSet(void *face, void *, cILocoSet *set);
    static void __fastcall PushEntry(void *face, void *, ChoreoFace *entry);
    static void __fastcall RemoveEntryAt(void *face, void *, uint32_t index);
    static ChoreoFace *__fastcall FindEntry(void *face, void *, uint32_t id);
    static int32_t __fastcall IndexOfEntry(void *face, void *, ChoreoFace *entry);
};

extern "C" const uint8_t AN_cChoreoHandlerLoco_Constructor;

} // namespace nGZSceneDBAnim

#pragma warning(pop)
