#pragma once
#include "sg/cChoreoRequestAnim.h"
#include "sg/cIChoreoRequestAnimFromCamera.h"

#include <cstddef>
#include <cstdint>

// nTSSG::cChoreoRequestAnimFromCamera (lane 261124s): a clip request whose time follows its progress rather than the
// rate: each Update sets the progress (the source's, when there is one) and puts the clip time at progress times length;
// with no clip length the progress is 1 and the time 0. Then the base cChoreoRequest's Update (not cChoreoRequestAnim's:
// no loops, no weight from the blend here). RVAs are 1.18.0.187.
//
// The RTTI's bases: cChoreoRequestAnim, and virtual cIChoreoRequestAnimFromCamera. MSVC 14.40 lays it out as the game's
// compiler did: cChoreoRequestAnim's 0x10c bytes (its vbptr at +4 gains word 4, the marker face), then the marker's
// vbptr at +0x10c (no vtable: it adds no slots).
namespace nTSSG {

#pragma warning(push)
#pragma warning(disable : 4250) // the bases' overrides inherited via dominance (the intent)
class cChoreoRequestAnimFromCamera : public nGZSceneDBAnim::cChoreoRequestAnim,
                                     public virtual cIChoreoRequestAnimFromCamera {
public:
    static constexpr uint32_t kSize = 0x110;
    static constexpr int32_t kMarker = 0x10c;

    // 0x2bc2e0 (__cdecl): the COM director's factory: a new request (count 0), as its cIGZUnknown.
    static cIGZUnknown *__cdecl Create();

    // 0x2bbed0 (ret 4: the most-derived flag): cChoreoRequestAnim's.
    cChoreoRequestAnimFromCamera();
    // 0x2bc010: cChoreoRequestAnim's (primary slot 0: the deleting destructor 0x2bc080).
    ~cChoreoRequestAnimFromCamera() override;

    // cIGZUnknown (this = object + 0xf0). 0x2bc440 (behind the vtordisp thunk 0x2bc436): 0xa9d81ba1, else
    // cChoreoRequestAnim's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    // cIChoreoRequest slot 2 (this = object + 0xf8). 0x2bc100 (behind the vtordisp thunk 0x2bc0ed).
    void Update(int32_t now) override;
};
#pragma warning(pop)
static_assert(sizeof(cChoreoRequestAnimFromCamera) == cChoreoRequestAnimFromCamera::kSize,
              "cChoreoRequestAnimFromCamera layout");

// The hook entries' targets (as cChoreoRequestAnimAdapters).
struct cChoreoRequestAnimFromCameraAdapters {
    static void __fastcall Destruct(cChoreoRequestAnimFromCamera *self, void *);
    static cChoreoRequestAnimFromCamera *__fastcall DeletingDestructor(cChoreoRequestAnimFromCamera *self, void *,
                                                                       uint32_t flags);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static void __fastcall Update(void *face, void *, int32_t now);
};

// The compiler's constructor (`??0cChoreoRequestAnimFromCamera@nTSSG@@QAE@XZ`): the hook on 0x2bbed0.
extern "C" const uint8_t AN_cChoreoRequestAnimFromCamera_Constructor;

} // namespace nTSSG
