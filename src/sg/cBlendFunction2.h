#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/cBlendInterval.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cBlendFunction2 (lane 261119b, row AN-3e; real C++ inheritance since lane 261123c): a blend curve
// made of cBlendInterval pieces laid end to end from a start time: a fade in, a hold, a fade out, with the curve's
// value, integral and inverse integral over them. RVAs are 1.18.0.187. Bodies: sg/cBlendFunction2.cpp (life, list,
// persistence), sg/cBlendFunction2Query.cpp (the float queries), sg/cBlendFunction2Build.cpp (slot 2, the curve from its
// parameters).
//
// A piece is a cIBlendInterval (sg/cBlendInterval.h): its slots 4 mode, 5 A (start value), 6 B (end value), 7 D
// (duration), 0..3 their setters, 10 Evaluate, 11 Integral, 12 Solve; counted through its cIGZUnknown. Modes: 0 fade
// in, 1 hold, 2 fade out, 3 a shared overlap (half its duration counted on each side), 4 / 5 a fade out / in of an
// explicit length.
namespace nGZSceneDBAnim {

// cIBlendFunction2 (iid 0x8b969d59): the function's interface, on the virtual cIGZUnknown (its vbptr after its vtable).
// The image's own tables: 0xe66c90 (this one) and 0xe66d10 (its cIGZUnknown). Float results come back on the x87 stack;
// a double result is st0 as the original leaves it (not rounded to a float).
class cIBlendFunction2 : public virtual cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8b969d59;

    virtual bool Read(void *stream) = 0;  // 0 (a cIGZIStream)
    virtual bool Write(void *stream) = 0; // 1 (a cIGZOStream)
    // 2: the curve from its parameters (sg/cBlendFunction2Build.cpp). `holdWord` is a flag in an argument word: only
    // its low byte counts (the choreography utilities hand on a whole word).
    virtual bool Build(uint32_t word, int32_t kind, float a, float b, float c, float in, float out, float total,
                       uint32_t holdWord, float inLength, float outLength, float inValue, float outValue) = 0;
    virtual void SetWord(uint32_t word) = 0;                         // 3
    virtual void SetStart(float start) = 0;                          // 4
    virtual void PushBack(cIBlendInterval *piece) = 0;               // 5
    virtual void Insert(cIBlendInterval *piece, uint32_t index) = 0; // 6
    virtual void Erase(uint32_t index) = 0;                          // 7
    virtual void Clear() = 0;                                        // 8
    virtual uint32_t GetWord() = 0;                                  // 9
    virtual float GetStart() = 0;                                    // 10
    virtual double End() = 0;                                        // 11: st0 as left
    virtual double FadeInEnd() = 0;                                  // 12: st0 as left
    virtual float FadeOutStart() = 0;                                // 13
    virtual float Length() = 0;                                      // 14
    virtual float FadeIn() = 0;                                      // 15
    virtual float FadeOut() = 0;                                     // 16
    virtual double Mode4Duration() = 0;                              // 17: st0 as left
    virtual double Mode5Duration() = 0;                              // 18: st0 as left
    virtual float Evaluate(float t) = 0;                             // 19
    virtual float FirstStart() = 0;                                  // 20
    virtual float Peak() = 0;                                        // 21
    virtual float LastEnd() = 0;                                     // 22
    virtual double Mode5Start() = 0;                                 // 23: st0 as left
    virtual float Integral(float from, float to) = 0;                // 24
    virtual bool Solve(float t, float amount, float *at) = 0;        // 25
    virtual cIBlendInterval *FindMode(uint32_t mode) = 0;            // 26
    virtual cIBlendInterval *GetPiece(uint32_t index) = 0;           // 27
    virtual int32_t IndexAt(float t, int32_t start) = 0;             // 28
    virtual int32_t IndexOf(cIBlendInterval *piece) = 0;             // 29
    virtual uint32_t Count() = 0;                                    // 30
};

// cBlendFunction2 (0x34 bytes, from the compiler, checked below; operator new 0x824632 / sized delete 0x824624 in the
// image): the RTTI's base virtual cIBlendFunction2.
//   +0x00 primary vtable (the image's 0xe66d20: 0 the deleting destructor 0xa1e370)
//   +0x04 vbptr (the image's 0xe66db4 {-4, 0x20, 0x28}: the cIGZUnknown and the face)
//   +0x08 reference count (the image's shared AddRef 0x9f57f0 / Release 0x9f61b0)
//   +0x0c std::vector of the counted pieces (the image's MSVC STL: push 0x245830, insert 0x9d16d0, Tidy 0x246de0)
//   +0x18 a word (face slot 3 ours, slot 9 the image's shared 0x242060)
//   +0x1c the start time (face slot 4 shared 0xa1f5e0, slot 10 shared 0xa0be70)
//   +0x20 vtordisp, +0x24 cIGZUnknown (the image's 0xe66d28; QueryInterface 0xa1f250)
//   +0x28 vtordisp, +0x2c the cIBlendFunction2 face (the image's 0xe66d38, 31 slots), its vbptr +0x30 (0xe66dc0)
// The image's face bodies take `this` = object + 0x2c (every face slot a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`,
// the image's, not hooked; twelve bodies sit in one db function with their thunk, db/missed-functions.jsonl), the
// cIGZUnknown's QueryInterface object + 0x24; the hooks reach our overrides through cBlendFunction2Adapters. The image's
// bodies call the face's own slots through the vbtable (re-read each call): ours are virtual calls, the same path.
class cBlendFunction2 : public virtual cIBlendFunction2 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr int32_t kUnknownOffset = 0x24; // the cIGZUnknown's static place
    static constexpr int32_t kFaceOffset = 0x2c;    // the cIBlendFunction2 face's

    using IntervalRef = fx::CountedRef<cIBlendInterval>;
    using IntervalVector = std::vector<IntervalRef>;

    // 0xa1e270 (ret 4, the most-derived flag): no pieces, word and start 0, reference count 0.
    cBlendFunction2();
    // 0xa1e320: the pieces erased (Clear, called directly; its own slots through the class's tables), the vector freed.
    // A throw from a slot leaves it (the image's destructors are not noexcept).
    virtual ~cBlendFunction2() noexcept(false); // primary slot 0: the deleting destructor 0xa1e370 (sized delete 0x34)
    cBlendFunction2(const cBlendFunction2 &) = delete;
    cBlendFunction2 &operator=(const cBlendFunction2 &) = delete;

    // 0xa1e850 (__cdecl): a new function; its cIGZUnknown. The original's null checks are dead (its operator new
    // throws).
    static cIGZUnknown *__cdecl Create();

    // ---- cIGZUnknown (this = object + 0x24) ----
    // 0xa1f250: false with no ppv; iid 1 gives the cIGZUnknown, 0x8b969d59 the face, each AddRef'd; any other false.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;  // 1 (0x9f57f0, shared): the count, incremented
    uint32_t Release() override; // 2 (0x9f61b0, shared): the count decremented; at 0 the object deleted, 0 returned

    // ---- cIBlendFunction2 (this = object + 0x2c) ----
    // sg/cBlendFunction2.cpp
    bool Read(void *stream) override;                         // 0, 0xa1f060
    bool Write(void *stream) override;                        // 1, 0xa1f4a0
    void SetWord(uint32_t word) override;                     // 3, 0xa1f5c0
    void SetStart(float start) override;                      // 4 (0xa1f5e0, shared)
    void PushBack(cIBlendInterval *piece) override;           // 5, 0xa1e3a0
    void Insert(cIBlendInterval *piece, uint32_t index) override; // 6, 0xa1ee50
    void Erase(uint32_t index) override;                      // 7, 0xa1f3c0
    void Clear() override;                                    // 8, 0xa1f370
    uint32_t GetWord() override;                              // 9 (0x242060, shared)
    float GetStart() override;                                // 10 (0xa0be70, shared)
    cIBlendInterval *GetPiece(uint32_t index) override;       // 27 (shared)
    uint32_t Count() override;                                // 30 (shared)
    // sg/cBlendFunction2Query.cpp
    double End() override;                                    // 11, 0xa1e7a0
    double FadeInEnd() override;                              // 12, 0xa1e4f0
    float FadeOutStart() override;                            // 13, 0xa1e630
    float Length() override;                                  // 14, 0xa1e710
    float FadeIn() override;                                  // 15, 0xa1e450
    float FadeOut() override;                                 // 16, 0xa1e580
    double Mode4Duration() override;                          // 17, 0xa1f1f0
    double Mode5Duration() override;                          // 18, 0xa1f2b0
    float Evaluate(float t) override;                         // 19, 0xa1f8f0
    float FirstStart() override;                              // 20, 0xa1f600
    float Peak() override;                                    // 21, 0xa1f650
    float LastEnd() override;                                 // 22, 0xa1e800
    double Mode5Start() override;                             // 23, 0xa1f310
    float Integral(float from, float to) override;            // 24, 0xa1eee0
    bool Solve(float t, float amount, float *at) override;    // 25, 0xa1f710
    cIBlendInterval *FindMode(uint32_t mode) override;        // 26, 0xa1e520
    int32_t IndexAt(float t, int32_t start) override;         // 28, 0xa1e8b0
    int32_t IndexOf(cIBlendInterval *piece) override;         // 29, 0xa1e920
    // sg/cBlendFunction2Build.cpp
    bool Build(uint32_t word, int32_t kind, float a, float b, float c, float in, float out, float total,
               uint32_t holdWord, float inLength, float outLength, float inValue, float outValue) override; // 2, 0xa1e960

    // The first piece (through the slots) with `mode`, or null.
    cIBlendInterval *FirstWithMode(uint32_t mode);

    uint32_t mRefCount;     // +0x08
    IntervalVector mPieces; // +0x0c
    uint32_t mWord;         // +0x18
    float mStart;           // +0x1c
};
static_assert(sizeof(cBlendFunction2::IntervalVector) == 0xc && sizeof(cBlendFunction2::IntervalRef) == 4 &&
                  offsetof(cBlendFunction2, mRefCount) == 8 && offsetof(cBlendFunction2, mPieces) == 0xc &&
                  offsetof(cBlendFunction2, mWord) == 0x18 && offsetof(cBlendFunction2, mStart) == 0x1c &&
                  sizeof(cBlendFunction2) == cBlendFunction2::kSize,
              "cBlendFunction2 layout");

// The RVA hooks' entry points (src/hook/tables/AnimBlend.cpp): each the class's member, called qualified, `this` from
// the static place the image's body takes (the cIGZUnknown's, the face's); the destructors take the object.
struct cBlendFunction2Adapters {
    static void __fastcall Destruct(cBlendFunction2 *self, void *);                                     // 0xa1e320
    static cBlendFunction2 *__fastcall DeletingDestructor(cBlendFunction2 *self, void *, uint32_t flags); // 0xa1e370
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);           // 0xa1f250
    static bool __fastcall Read(void *face, void *, void *stream);                                     // 0xa1f060
    static bool __fastcall Write(void *face, void *, void *stream);                                    // 0xa1f4a0
    static bool __fastcall Build(void *face, void *, uint32_t word, int32_t kind, float a, float b, float c, float in,
                                 float out, float total, uint32_t holdWord, float inLength, float outLength,
                                 float inValue, float outValue);                                                      // 0xa1e960
    static void __fastcall SetWord(void *face, void *, uint32_t word);                                 // 0xa1f5c0
    static void __fastcall PushBack(void *face, void *, cIBlendInterval *piece);                       // 0xa1e3a0
    static void __fastcall Insert(void *face, void *, cIBlendInterval *piece, uint32_t index);         // 0xa1ee50
    static void __fastcall Erase(void *face, void *, uint32_t index);                                  // 0xa1f3c0
    static void __fastcall Clear(void *face, void *);                                                  // 0xa1f370
    static double __fastcall End(void *face, void *);                                                  // 0xa1e7a0
    static double __fastcall FadeInEnd(void *face, void *);                                            // 0xa1e4f0
    static float __fastcall FadeOutStart(void *face, void *);                                          // 0xa1e630
    static float __fastcall Length(void *face, void *);                                                // 0xa1e710
    static float __fastcall FadeIn(void *face, void *);                                                // 0xa1e450
    static float __fastcall FadeOut(void *face, void *);                                               // 0xa1e580
    static double __fastcall Mode4Duration(void *face, void *);                                        // 0xa1f1f0
    static double __fastcall Mode5Duration(void *face, void *);                                        // 0xa1f2b0
    static float __fastcall Evaluate(void *face, void *, float t);                                     // 0xa1f8f0
    static float __fastcall FirstStart(void *face, void *);                                            // 0xa1f600
    static float __fastcall Peak(void *face, void *);                                                  // 0xa1f650
    static float __fastcall LastEnd(void *face, void *);                                               // 0xa1e800
    static double __fastcall Mode5Start(void *face, void *);                                           // 0xa1f310
    static float __fastcall Integral(void *face, void *, float from, float to);                        // 0xa1eee0
    static bool __fastcall Solve(void *face, void *, float t, float amount, float *at);                // 0xa1f710
    static cIBlendInterval *__fastcall FindMode(void *face, void *, uint32_t mode);                    // 0xa1e520
    static int32_t __fastcall IndexAt(void *face, void *, float t, int32_t start);                     // 0xa1e8b0
    static int32_t __fastcall IndexOf(void *face, void *, cIBlendInterval *piece);                     // 0xa1e920
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C name
// the linker resolves (/alternatename in cBlendFunction2.cpp). A code address.
extern "C" const uint8_t AN_cBlendFunction2_Constructor;

} // namespace nGZSceneDBAnim
