#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cChannelFunction (lane 261118a, row AN-2d; real C++ inheritance since lane 261123c): the base of the
// procedural channels (cChannelFunctionHair, nTSSG's function channels). RVAs are 1.18.0.187. It ties a channel owner
// (`mOwner`, an interface the function registers itself with) to an object handed in at Init, and keeps a time that
// Advance moves on.
//
// The RTTI's bases: cChannelFunction on virtual cIChannelFunction (itself on virtual cIGZUnknown). The layout is the
// compiler's (checked below and by the tests against the image's words):
// cChannelFunction (0x30 bytes):
//   +0x00 primary vtable 0xe6237c (1 slot: the deleting destructor 0x9d8de0)
//   +0x04 vbptr 0xe623bc {-4, 0x1c, 0x24}: word 1 the cIGZUnknown face (+0x20), word 2 the cIChannelFunction face (+0x28)
//   +0x08 reference count       +0x0c time (0x80000100 = not started; Advance adds to it only once set)
//   +0x10 the owner Init registers with (slot 21) and Detach unregisters from (slots 62 and 22)
//   +0x14 Init's second argument          +0x18 a link Detach clears through 0xa26750 (cChannelUber's)
//   +0x1c vtordisp of the unknown face, +0x20 the cIGZUnknown face, vtable 0xe62384 (QI 0x9d8e80)
//   +0x24 vtordisp of the function face, +0x28 the cIChannelFunction face, vtable 0xe62394 (10 slots)
//   +0x2c the cIChannelFunction part's vbptr 0xe623c8
// The image's face slots are vtordisp thunks (`sub ecx, [ecx - 4]; jmp body`), so a hooked body's `this` is the face at
// its static place: the hook rows take the adapters below. A derived class reaches the base's bodies from its own faces
// through thunks that subtract the difference (cChannelFunctionHair's: 0x78 more).
namespace nGZSceneDBAnim {

// The function channel's interface (cIChannelFunction::vftable 0xdb4fec; slot order = declaration order).
class cIChannelFunction : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c1e66e9;

    // Slot 0: keeps the owner and the argument and registers with the owner. Returns whether the function is ready.
    virtual bool Init(void *owner, void *argument) = 0;
    virtual void Detach() = 0;               // slot 1: Init undone (the owner, argument and link let go)
    virtual void Update(int32_t time) = 0;   // slot 2: one step at `time` (ms)
    virtual void Advance(int32_t delta) = 0; // slot 3: the time moved on
    virtual void *Owner() = 0;               // slot 4
    virtual void *Owner2() = 0;              // slot 5: the owner too (the image's body is slot 4's)
    virtual void SetLink(void *link) = 0;    // slot 6
    virtual int32_t Time() = 0;              // slot 7
    virtual void *Argument() = 0;            // slot 8
    virtual void *Link() = 0;                // slot 9
};

class cChannelFunction : public virtual cIChannelFunction {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr int32_t kNoTime = int32_t(0x80000100u);
    static constexpr ptrdiff_t kUnknownFaceOffset = 0x20, kFunctionFaceOffset = 0x28;

    // The object holding a face at `offset` (the hooks' adapters are handed a face; a static_cast cannot go from the
    // virtual base cIChannelFunction to its derived class).
    static cChannelFunction *FromFace(void *face, ptrdiff_t offset = kFunctionFaceOffset)
    {
        return reinterpret_cast<cChannelFunction *>(static_cast<uint8_t *>(face) - offset);
    }

    // 0x9d8cf0 (ret 4, the most-derived flag): count 0, time unset, owner, argument and link null.
    cChannelFunction();
    // 0x9d8d90: Detach. Primary slot 0 is the deleting destructor (0x9d8de0, sized delete 0x30). A throw out of Detach
    // leaves it, as from the original's (a tail jump, no frame).
    virtual ~cChannelFunction() noexcept(false);
    cChannelFunction(const cChannelFunction &) = delete;
    cChannelFunction &operator=(const cChannelFunction &) = delete;

    // ---- cIGZUnknown (this = object + 0x20) ----
    // 0x9d8e80: false with no ppv; iid 1 the cIGZUnknown, 0x4c1e66e9 the function face, each AddRef'd; others false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9d8e10, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9d8ee0, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIChannelFunction (this = object + 0x28) ----
    bool Init(void *owner, void *argument) override; // 0, 0x9d8e30
    void Detach() override;                          // 1, 0x9d8f30
    void Update(int32_t time) override;              // 2 (0x2b6b80, shared): the time stored
    void Advance(int32_t delta) override;            // 3, 0x9d8fa0
    void *Owner() override;                          // 4 (0x9d8e20, shared)
    void *Owner2() override;                         // 5 (0x9d8e20 too)
    void SetLink(void *link) override;               // 6 (0x9d8f10, shared)
    int32_t Time() override;                         // 7 (0x2b6340, shared)
    void *Argument() override;                       // 8 (0x242060, shared)
    void *Link() override;                           // 9 (0x7d8120, shared)

    uint32_t mRefCount = 0;  // +0x08
    int32_t mTime = kNoTime; // +0x0c
    void *mOwner = nullptr;  // +0x10
    void *mArgument = nullptr; // +0x14
    void *mLink = nullptr;   // +0x18
};
static_assert(offsetof(cChannelFunction, mRefCount) == 8 && offsetof(cChannelFunction, mTime) == 0xc &&
                  offsetof(cChannelFunction, mOwner) == 0x10 && offsetof(cChannelFunction, mArgument) == 0x14 &&
                  offsetof(cChannelFunction, mLink) == 0x18 && sizeof(cChannelFunction) == cChannelFunction::kSize,
              "cChannelFunction layout");

// The hook rows' entry points: `this` as the image passes it (the object for the destructors, the face at its static
// place for the face slots), in ecx (__fastcall, edx unused). nTSSG's function channels reach the destructor directly.
struct cChannelFunctionAdapters {
    static void __fastcall Destruct(cChannelFunction *self, void *);                                    // 0x9d8d90
    static cChannelFunction *__fastcall DeletingDestructor(cChannelFunction *self, void *, uint32_t flags); // 0x9d8de0
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);           // 0x9d8e80
    static bool __fastcall Init(void *face, void *, void *owner, void *argument);                     // 0x9d8e30
    static void __fastcall Detach(void *face, void *);                                                // 0x9d8f30
    static void __fastcall Advance(void *face, void *, int32_t delta);                                // 0x9d8fa0
};

// Our compiler's constructor (thiscall, the most-derived flag on the stack), named for the hook row.
extern "C" const uint8_t AN_cChannelFunction_Constructor;

} // namespace nGZSceneDBAnim
