#pragma once
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/cActiveAnim.h" // cIActiveAnim
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cChoreoHandler (lane 261124n, row CH-2): a scene node's choreography handler. The node's choreography
// queue (cChoreoQueue, row CH-1) hands each request it starts or ends to its handlers (cIChoreoHandler::Handle); a
// handler makes the request's active animations (cIActiveAnim) and keeps them in an ordered list, which it advances each
// frame (Update). The base class keeps the list; its subclasses decide which requests they take and what they make:
//   cChoreoHandlerAnim (sg/cChoreoHandlerAnim.h): animation requests -> skeletal, camera and attribute animations;
//   cChoreoHandlerLoco (sg/cChoreoHandlerLoco.h): locomotion requests -> a locomotion animation;
//   cChoreoHandlerIK   (sg/cChoreoHandlerIK.h):   animation requests' IK targets and look-at requests -> IK animations.
// RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoHandler on virtual cIChoreoHandler, on virtual cIGZUnknown. MSVC 14.40 lays it out as the
// game's compiler did:
//   +0x00 the primary vtable (0xe6868c: the deleting destructor 0xa334c0, SetTick)
//   +0x04 vbptr: word 1 the cIGZUnknown (+0x30), word 2 the cIChoreoHandler (+0x38), relative to +4
//   +0x08 .. +0x2c the members (below)
//   +0x2c vtordisp, +0x30 the cIGZUnknown face (0xe68698: QI 0xa33980, AddRef 0xa33640, Release 0xa339e0)
//   +0x34 vtordisp, +0x38 the cIChoreoHandler face (0xe686a8, 16 slots), +0x3c its vbptr
// A subclass's members follow +0x2c, then the same virtual bases, then its own interface. The image's face slots are
// vtordisp thunks `sub ecx, [ecx - 4]; jmp body`, so a body's `this` is the face's place in the base layout (+0x38, the
// unknown's +0x30): the hook rows take the adapters below.
namespace nGZSceneDBAnim {

// cIChoreoHandler (iid 0xdaff38c3): its own vtable after the virtual cIGZUnknown, then its vbptr.
class cIChoreoHandler : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdaff38c3;

    virtual void Update(int32_t now) = 0;                   // 0: every animation advanced to `now`
    virtual void ShiftTimes(int32_t delta) = 0;             // 1: every animation's times (and the tick) moved
    virtual void SetOwner(void *owner) = 0;                 // 2: the scene node the handler serves
    virtual cIActiveAnim *FindByOwner(void *request) = 0;   // 3: the first animation made for `request`
    virtual cIActiveAnim *At(int32_t index) = 0;            // 4: unchecked
    virtual cIActiveAnim *AtConst(int32_t index) = 0;       // 5: the same
    virtual void Insert(cIActiveAnim *anim, void *request) = 0; // 6: kept in order of the animations' slot 17
    virtual void RemoveAt(int32_t index) = 0;               // 7: the animation detached and dropped
    virtual void RemoveAll() = 0;                           // 8
    // 9: a request started (add) or ended. The base drops an ended request's animations; a subclass makes animations for
    // a started request it takes. True when the handler did something with it.
    virtual bool Handle(void *request, bool add) = 0;
    virtual void *Owner() = 0;                              // 10
    virtual int32_t Tick() = 0;                             // 11: the last Update's time (kNoTick before)
    // 12: from `start`, the first animation that answers `iid`, counted into *out.
    virtual bool FindInterface(uint32_t iid, void **out, int32_t start) = 0;
    virtual int32_t IndexOf(cIActiveAnim *anim) = 0;        // 13: -1 when absent
    virtual int32_t Count() = 0;                            // 14
    virtual uint32_t Kind() = 0;                            // 15: the subclass's kind (Loco 1, Anim 2, IK 3)
};

class cChoreoHandler : public virtual cIChoreoHandler {
public:
    static constexpr uint32_t kSize = 0x40;
    static constexpr int32_t kUnknown = 0x30, kFace = 0x38; // the virtual bases' places in the base layout
    static constexpr int32_t kNoTick = static_cast<int32_t>(0x80000100);

    using AnimRef = fx::CountedRef<cIActiveAnim>; // counted through the face's virtual cIGZUnknown
    using AnimVector = std::vector<AnimRef>;

    // 0xa333b0 (ret 4: the most-derived flag): the members zero, the tick kNoTick. Abstract (Kind is pure), so only ever a
    // base part.
    cChoreoHandler();
    // 0xa33440: the snapshot emptied, RemoveAll (called directly), then the members.
    virtual ~cChoreoHandler(); // primary slot 0 (the deleting destructor 0xa334c0)
    virtual void SetTick(int32_t tick); // primary slot 1, shared 0x1eeb80: +0x10

    // cIGZUnknown (this = object + 0x30).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0xa33980: 1 and 0xdaff38c3, counted
    uint32_t AddRef() override;                              // 0xa33640
    uint32_t Release() override;                             // 0xa339e0: the deleting destructor at 0

    // cIChoreoHandler (this = object + 0x38); Kind stays pure.
    void Update(int32_t now) override;                       // 0, 0xa33650
    void ShiftTimes(int32_t delta) override;                 // 1, 0xa33b90
    void SetOwner(void *owner) override;                     // 2, shared 0xa232a0
    cIActiveAnim *FindByOwner(void *request) override;       // 3, 0xa334e0
    cIActiveAnim *At(int32_t index) override;                // 4, shared 0xa23de0
    cIActiveAnim *AtConst(int32_t index) override;           // 5, the same body
    void Insert(cIActiveAnim *anim, void *request) override; // 6, 0xa33540
    void RemoveAt(int32_t index) override;                   // 7, 0xa33a00
    void RemoveAll() override;                               // 8, 0xa33b50
    bool Handle(void *request, bool add) override;           // 9, 0xa33870
    void *Owner() override;                                  // 10, shared 0x2629a0
    int32_t Tick() override;                                 // 11, shared 0x2b6360
    bool FindInterface(uint32_t iid, void **out, int32_t start) override; // 12, 0xa33910
    int32_t IndexOf(cIActiveAnim *anim) override;            // 13, 0xa338e0
    int32_t Count() override;                                // 14, shared 0x2bbcb0

    uint32_t mRefCount = 0;   // +0x08
    void *mOwner = nullptr;   // +0x0c the scene node (face slots 2 set, 10 get)
    int32_t mTick = kNoTick;  // +0x10 (face slot 11; primary slot 1 sets it)
    AnimVector mAnims;        // +0x14 the animations, in order of their slot 17
    // +0x20 Update's counted copy of the list: it advances the copy, so an animation removed while the others advance
    // still finishes its step. A nested Update (from an animation's Advance) appends what is new to it instead.
    AnimVector mSnapshot;

protected:
    // A new animation for a subclass's Handle: the framework (fetched first), `out` emptied, then the framework's class
    // object `clsid` asked for `iid` into it (the answer not checked).
    template <class I> static void NewAnim(fx::CountedRef<I> &out, uint32_t clsid, uint32_t iid)
    {
        cIGZCOM *const framework = GZCOM();
        out.Reset();
        framework->GetClassObject(clsid, iid, out.Address());
    }
};
static_assert(sizeof(cChoreoHandler) == cChoreoHandler::kSize && offsetof(cChoreoHandler, mRefCount) == 0x08 &&
                  offsetof(cChoreoHandler, mTick) == 0x10 && offsetof(cChoreoHandler, mAnims) == 0x14 &&
                  offsetof(cChoreoHandler, mSnapshot) == 0x20,
              "cChoreoHandler layout");

// The hook entries' targets: the image's entry points (direct calls from game code and from the image's subclasses, and
// the bodies behind the image's vtordisp thunks), each the class's member called qualified (no dispatch).
struct cChoreoHandlerAdapters {
    static void __fastcall Destruct(cChoreoHandler *self, void *);
    static cChoreoHandler *__fastcall DeletingDestructor(cChoreoHandler *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static uint32_t __fastcall AddRef(void *unknown, void *);
    static uint32_t __fastcall Release(void *unknown, void *);
    static void __fastcall Update(void *face, void *, int32_t now);
    static void __fastcall ShiftTimes(void *face, void *, int32_t delta);
    static cIActiveAnim *__fastcall FindByOwner(void *face, void *, void *request);
    static void __fastcall Insert(void *face, void *, cIActiveAnim *anim, void *request);
    static void __fastcall RemoveAt(void *face, void *, int32_t index);
    static void __fastcall RemoveAll(void *face, void *);
    static bool __fastcall Handle(void *face, void *, void *request, bool add);
    static bool __fastcall FindInterface(void *face, void *, uint32_t iid, void **out, int32_t start);
    static int32_t __fastcall IndexOf(void *face, void *, cIActiveAnim *anim);
};

// The compiler's constructor (`??0cChoreoHandler@nGZSceneDBAnim@@QAE@XZ`): the hook on 0xa333b0.
extern "C" const uint8_t AN_cChoreoHandler_Constructor;

// A face the handlers hold without its class: a request's (cIChoreoRequest, cIChoreoRequestAnim, ...Loco, ...LookAt), a
// locomotion entry's. Each has its vtable at +0 and its vbptr at +4, whose word 1 is its cIGZUnknown (counted through
// it) and word 2 the next virtual base (a request's cIChoreoRequest face).
struct ChoreoFace {
    cIGZUnknown *Unknown();
    void *Base(int word); // the virtual base at vbptr word `word`
    void AddRef();
    void Release();
};
using ChoreoFaceRef = fx::CountedRef<ChoreoFace>;
inline ChoreoFace *AsChoreoFace(void *face) { return static_cast<ChoreoFace *>(face); }

// The event handler cIChoreoQueue::FindHandler finds: a face with only virtual bases, its vbptr at +0 (ChoreoFace has it at
// +4). Word 1 leads to its cIGZUnknown (counted through it) and word 2 to its cIChoreoHandler.
struct EventHandlerFace {
    static constexpr int kUnknownVbIndex = 1;
    static constexpr int kHandlerVbIndex = 2;
    const int32_t *vbptr;
    cIGZUnknown *Unknown() { return VirtualBase<cIGZUnknown>(kUnknownVbIndex); }
    cIChoreoHandler *Handler() { return VirtualBase<cIChoreoHandler>(kHandlerVbIndex); }

private:
    template <class Base> Base *VirtualBase(int word)
    {
        return reinterpret_cast<Base *>(reinterpret_cast<uint8_t *>(this) + vbptr[word]);
    }
};

} // namespace nGZSceneDBAnim
