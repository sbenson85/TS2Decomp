#include "sg/cChoreoRequestAnimFromCamera.h"

#include "sg/cAnimResourceConst.h" // cIAnimResource

#include <cstdint>

// The compiler's constructor is the hook target for 0x2bbed0 (it takes the most-derived flag, as the image's does).
#pragma comment(linker, \
                "/alternatename:_AN_cChoreoRequestAnimFromCamera_Constructor=??0cChoreoRequestAnimFromCamera@nTSSG@@QAE@XZ")

namespace nTSSG {

using nGZSceneDBAnim::cChoreoRequest;
using nGZSceneDBAnim::cChoreoRequestAnim;
using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoRequest;

// 0x2bc2e0.
cIGZUnknown *__cdecl cChoreoRequestAnimFromCamera::Create() { return new cChoreoRequestAnimFromCamera; }

// 0x2bbed0.
cChoreoRequestAnimFromCamera::cChoreoRequestAnimFromCamera() {}

// 0x2bc010.
cChoreoRequestAnimFromCamera::~cChoreoRequestAnimFromCamera() {}

// 0x2bc440.
bool cChoreoRequestAnimFromCamera::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChoreoRequestAnimFromCamera::kIid) return cChoreoRequestAnim::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChoreoRequestAnimFromCamera *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x2bc100. The progress (the source's, after its own Update, when there is one) places the clip time; no clip length
// (none, 0 or negative) puts the progress at its end and the time at 0. A NaN length takes the clip's path (the compare
// is 0 >= length, false unordered).
void cChoreoRequestAnimFromCamera::Update(int32_t now)
{
    float length = 0.0f;
    if (Animation()) length = static_cast<cIAnimResource *>(Animation())->Word0AsFloat();
    if (0.0f >= length) {
        SetProgress(1.0f);
        SetAnimTime(0.0f);
    } else {
        if (Source()) {
            static_cast<cIChoreoRequest *>(Source())->Update(now);
            SetProgress(static_cast<cIChoreoRequest *>(Source())->Progress());
        }
        SetAnimTime(Progress() * length);
    }
    cChoreoRequest::Update(now);
}

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cChoreoRequestAnimFromCamera *FromUnknown(void *unknown)
{
    return reinterpret_cast<cChoreoRequestAnimFromCamera *>(Bytes(unknown) - cChoreoRequestAnim::kUnknown);
}
cChoreoRequestAnimFromCamera *FromFace(void *face)
{
    return reinterpret_cast<cChoreoRequestAnimFromCamera *>(Bytes(face) - cChoreoRequestAnim::kFace);
}
} // namespace

// 0x2bc010.
void __fastcall cChoreoRequestAnimFromCameraAdapters::Destruct(cChoreoRequestAnimFromCamera *self, void *)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestAnimFromCamera::~cChoreoRequestAnimFromCamera();
}
// 0x2bc080.
cChoreoRequestAnimFromCamera *__fastcall cChoreoRequestAnimFromCameraAdapters::DeletingDestructor(
    cChoreoRequestAnimFromCamera *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cChoreoRequestAnimFromCamera::~cChoreoRequestAnimFromCamera();
    if (flags & 1) ::operator delete(self, cChoreoRequestAnimFromCamera::kSize);
    return self;
}
bool __fastcall cChoreoRequestAnimFromCameraAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cChoreoRequestAnimFromCamera::QueryInterface(riid, ppv);
}
void __fastcall cChoreoRequestAnimFromCameraAdapters::Update(void *face, void *, int32_t now)
{
    [[msvc::forceinline_calls]] FromFace(face)->cChoreoRequestAnimFromCamera::Update(now);
}

} // namespace nTSSG
