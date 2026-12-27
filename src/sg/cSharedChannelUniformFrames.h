#pragma once
#include "sg/cSharedChannel.h"
#include "sg/cTSSGSystem.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneDBAnim {

// cISharedChannelUniformFrames (iid 0x5b1aa57c): the frame list interface, on the virtual cISharedChannel (its vbptr
// sits after its vtable). A frame is an object of class 0x3b071a5b with slot 0 = set target, 1 = data pointer, 4 = set
// flag, 7 = values, 8 = flag byte, held through its own virtual base (vbptr at +4, word 1).
class cISharedChannelUniformFrames : public virtual cISharedChannel {
public:
    virtual void *GetFrame(int32_t index) = 0;                 // 0 (the image's body is folded)
    virtual void *FrameAt(int32_t index) = 0;                  // 1 (the same folded body)
    virtual void PushBack(void *frame) = 0;                    // 2
    virtual void EraseAt(uint32_t index) = 0;                  // 3
    virtual int32_t IndexOf(void *frame, uint32_t start) = 0;  // 4
    virtual int32_t Count() = 0;                               // 5 (folded)
    virtual float FrameSeconds() = 0;                          // 6
    virtual float FrameMilliseconds() = 0;                     // 7
};

// nGZSceneDBAnim::cSharedChannelUniformFrames (lane 261116o, row AN-1g; own slots lane 261117e, row AN-1g2; real C++
// inheritance since lane 261122l): a shared channel holding a list of frames, 30 to the second. The RTTI's bases:
// cSharedChannel (on the virtual cISharedChannel), then virtual cISharedChannelUniformFrames (on the same virtual
// cISharedChannel).
//
// Layout (0xa4 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe6339c, 3 slots: 0 the deleting destructor, 1 Owner (folded), 2 SetFlag)
//   +0x04 vbptr (the image's 0xe63444 {-4, 0x90, 0x98}: word 1 = the cISharedChannel face, word 2 = the list face)
//   +0x08..+0x83 cSharedChannel's fields      +0x84 the frames {first, last, end}
//   +0x90 vtordisp, +0x94 the cISharedChannel face (the image's 0xe633ac, 29 slots)
//   +0x98 vtordisp, +0x9c the cISharedChannelUniformFrames face (the image's 0xe63424, 8 slots)
//   +0xa0 the list interface's vbptr (the image's 0xe63450 {-4, -0xc})
//
// The image's face bodies take `this` = the face's static place (object + 0x94, the list's object + 0x9c) behind
// vtordisp thunks that are not ours; the hooks reach our overrides through cSharedChannelUniformFramesAdapters. The
// bodies call their own slots through the vbtable (so a derived class's override would run), as the compiler's
// virtual calls do here.
class cSharedChannelUniformFrames : public cSharedChannel, public virtual cISharedChannelUniformFrames {
public:
    static constexpr uint32_t kVTable = 0xe6339c;      // the image's primary vtable
    static constexpr uint32_t kFaceVTable = 0xe633ac;  // the image's cISharedChannel face, 29 slots
    static constexpr uint32_t kFrameVTable = 0xe63424; // the image's cISharedChannelUniformFrames face, 8 slots
    static constexpr uint32_t kVbTable = 0xe63444;
    static constexpr uint32_t kSize = 0xa4;
    static constexpr int32_t kFaceOffset = 0x94;       // the cISharedChannel face's static place
    static constexpr int32_t kFrameFaceOffset = 0x9c;  // the list face's static place

    // 0x9e5a60 (ret 4): cSharedChannel's constructor, then the frame list empty.
    cSharedChannelUniformFrames();
    // 0x9e5b20: the frame list released (each frame's slot 2 through its virtual base, first to last) and freed, then
    // cSharedChannel's destructor.
    ~cSharedChannelUniformFrames() override;           // primary slot 0: the deleting destructor 0x9e5b80
    cSharedChannelUniformFrames(const cSharedChannelUniformFrames &) = delete;
    cSharedChannelUniformFrames &operator=(const cSharedChannelUniformFrames &) = delete;

    // 0x9e62c0 (cdecl, EH): a new object; returns its cISharedChannel face, or null when the allocation fails.
    static cISharedChannel *Create();

    // ---- cISharedChannel (this = object + 0x94); the slots not named here are cSharedChannel's ----
    // 0, 0x9e64d0: false with no ppv; the list iid 0x5b1aa57c gives the list face, AddRef'd through slot 1; any other
    // iid goes to cSharedChannel's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    void Read(ifaces::cIGZPersistReader *reader) override;        // 3, 0x9e6540: ReadFrames's work
    cPersistTypeInfo GetTypeInfo() override;                      // 4, 0x9e67f0: "cSharedChannelUniformFrames", count 5
    void Write(ifaces::cIGZPersistWriter *writer) override;       // 5, 0x9e68e0: WriteFrames's work
    // 12, 0x9e6120: true (and primary slot 2 told so) when every frame's values equal the first's.
    bool IsConstant() override;
    // 13, 0x9e6450: slot 12, then with the flag (slot 28) set every frame but the first erased (list slot 3, from the
    // last).
    void Collapse() override;
    // 14, 0x9e5f90 (ret 0x10; the image returns nothing): each frame whose time lies strictly between `from` and `to`
    // (one exactly at `from` only when it is the first frame, one exactly at `to` only when it is the last) handed to
    // the target evaluator's slot 4, in order. Nothing when from > to, or when `visitor`'s low byte is set and
    // from == to. `step` is not read.
    uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) override;
    // 17 (the image's body is shared: `xor al, al`): 0.
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override;
    // 18, 0x9e5c70 (ret 0xc): the frames around `time` applied to `out` (see the .cpp); 0 or 1.
    uint32_t Apply(float time, int32_t *ids, void *out) override;
    // 26, 0x9e6220: the duration in milliseconds, (count - 1) * 1000 / 30; 0 with fewer than two frames.
    float Duration() override;
    // 27, 0x9e63b0: the first frame's slot 8 (its eax), or 0 with no frames.
    uint32_t ReplacesBase() override;  // 27

    // ---- cISharedChannelUniformFrames (this = object + 0x9c) ----
    void *GetFrame(int32_t index) override;                       // 0 (folded): frame `index`, unchecked
    void *FrameAt(int32_t index) override;                        // 1 (folded): the same
    void PushBack(void *frame) override;                          // 2, 0x9e5bb0: appended, held through its base
    // 3, 0x9e66d0: frame `index` erased (the later ones assigned down, the last released).
    void EraseAt(uint32_t index) override;
    // 4, 0x9e6360: the first index from `start` holding `frame`, or -1.
    int32_t IndexOf(void *frame, uint32_t start) override;
    int32_t Count() override;                                     // 5 (folded)
    float FrameSeconds() override;                                // 6, 0x9e62b0: 0.03
    float FrameMilliseconds() override;                           // 7, 0x9e67e0: 33.333332

    // Read's and Write's bodies with the image's eax (the slots return nothing; the hooks' adapters pass it on).
    uint32_t ReadFrames(ifaces::cIGZPersistReader *reader);
    uint32_t WriteFrames(ifaces::cIGZPersistWriter *writer);

    std::vector<nTSSG::SGVirtualRef> mFrames; // +0x84 {first, last, end}
};
static_assert(sizeof(std::vector<nTSSG::SGVirtualRef>) == 12, "the Release build's vector has no proxy");
static_assert(sizeof(cSharedChannelUniformFrames) == cSharedChannelUniformFrames::kSize &&
                  offsetof(cSharedChannelUniformFrames, mFrames) == 0x84,
              "cSharedChannelUniformFrames layout");

// The type id 0x5b1aa574 (0x9e6330, cdecl, no arguments; the COM director's constructor registers it).
uint32_t UniformFramesTypeId();

// The RVA hooks' entry points (src/hook/tables/AnimKeys.cpp): each the class's member, called qualified, `this` from
// the static place of the face the image's body takes (object + 0x94 for the cISharedChannel face, object + 0x9c for
// the list face); the object-level ones take the object.
struct cSharedChannelUniformFramesAdapters {
    using Object = cSharedChannelUniformFrames;
    static void __fastcall Destruct(Object *self, void *);                                              // 0x9e5b20
    static Object *__fastcall DeletingDestructor(Object *self, void *, uint32_t flags);                 // 0x9e5b80
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);              // 0x9e64d0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x9e6540
    static SharedChannelTypeName *__fastcall GetTypeName(void *face, void *, SharedChannelTypeName *out); // 0x9e67f0
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x9e68e0
    static bool __fastcall IsConstant(void *face, void *);                                              // 0x9e6120
    static void __fastcall Collapse(void *face, void *);                                                // 0x9e6450
    static void __fastcall ForEachFrameBetween(void *face, void *, float from, float to, float step,
                                               uint32_t visitor);                                       // 0x9e5f90
    static bool __fastcall Apply(void *face, void *, float time, int32_t *ids, void *out);             // 0x9e5c70
    static float __fastcall Duration(void *face, void *);                                               // 0x9e6220
    static uint32_t __fastcall FirstFrameFlag(void *face, void *);                                      // 0x9e63b0
    static void __fastcall PushBack(void *list, void *, void *frame);                                   // 0x9e5bb0
    static void __fastcall EraseAt(void *list, void *, uint32_t index);                                 // 0x9e66d0
    static int32_t __fastcall IndexOf(void *list, void *, void *frame, uint32_t start);                 // 0x9e6360
    static float __fastcall FrameSeconds(void *list, void *);                                           // 0x9e62b0
    static float __fastcall FrameMilliseconds(void *list, void *);                                      // 0x9e67e0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C
// name the linker resolves (/alternatename in cSharedChannelUniformFrames.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelUniformFrames_Constructor;

} // namespace nGZSceneDBAnim
