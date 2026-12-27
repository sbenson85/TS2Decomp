#include "sg/cActiveAnimCamera.h"

#include <cstdint>

// The constructor's code for the hook on 0x9f6a30 (cActiveAnimCamera.h).
#pragma comment(linker, "/alternatename:_AN_cActiveAnimCamera_Constructor=??0cActiveAnimCamera@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {

// The slots' bodies are the Attribute's (src/sg/cActiveAnimAttribute.cpp), instantiated for this class there.
using CameraBodies = cActiveAnimOutletBodies<cActiveAnimCamera>;

// 0x9f6f70.
void *cActiveAnimCamera::Create()
{
    cActiveAnimCamera *const object = new cActiveAnimCamera;
    return static_cast<cIGZUnknown *>(static_cast<cIActiveAnimCamera *>(object));
}

// 0x9f6a30.
cActiveAnimCamera::cActiveAnimCamera() { cActiveAnimDataFaces::Make(mData); }

// 0x9f6d70.
cActiveAnimCamera::~cActiveAnimCamera() noexcept(false)
{
    mTraversals.clear();
    cActiveAnimDataFaces::Release(mData);
}

void cActiveAnimCamera::FindOutlet(void *owner, void *nodes, const char *category, const char *name, uint32_t key,
                                   void *base, void **out)
{
    CameraBodies::FindOutlet(owner, nodes, category, name, key, base, out);
}

void cActiveAnimCamera::MakeChannel(void *owner, void *node, void *target, void *outlet)
{
    CameraBodies::MakeChannel(this, owner, node, target, outlet, 0);
}

bool cActiveAnimCamera::QueryInterface(uint32_t riid, void **ppv) { return CameraBodies::QueryInterface(this, riid, ppv); }

// The image's 0x9f6f40, shared with the Attribute (only our vtables reach this copy).
uint32_t cActiveAnimCamera::Advance(int32_t now) { return UpdateOwnerRequest(Owner(), now); }

void cActiveAnimCamera::Update() { CameraBodies::Update(this); }

// ---- the adapters ----

namespace {
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
cActiveAnimCamera *FromFace(void *face) { return reinterpret_cast<cActiveAnimCamera *>(Bytes(face) - cActiveAnimCamera::kFace); }
cActiveAnimCamera *FromUnknown(void *unknown)
{
    return reinterpret_cast<cActiveAnimCamera *>(Bytes(unknown) - cActiveAnimCamera::kUnknown);
}
} // namespace

void __fastcall cActiveAnimCameraAdapters::Destruct(cActiveAnimCamera *self, void *)
{
    [[msvc::forceinline_calls]] self->cActiveAnimCamera::~cActiveAnimCamera();
}
// 0x9f6ee0. Destruct, then the flag 1 frees the object (sized delete, 0x68).
cActiveAnimCamera *__fastcall cActiveAnimCameraAdapters::DeletingDestructor(cActiveAnimCamera *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cActiveAnimCamera::~cActiveAnimCamera();
    if (flags & 1) ::operator delete(self, cActiveAnimCamera::kSize);
    return self;
}
void __fastcall cActiveAnimCameraAdapters::FindOutlet(cActiveAnimCamera *self, void *, void *owner, void *nodes,
                                                      const char *category, const char *name, uint32_t key, void *base,
                                                      void **out)
{
    [[msvc::forceinline_calls]] self->cActiveAnimCamera::FindOutlet(owner, nodes, category, name, key, base, out);
}
void __fastcall cActiveAnimCameraAdapters::MakeChannel(cActiveAnimCamera *self, void *, void *owner, void *node, void *target,
                                                       void *outlet)
{
    [[msvc::forceinline_calls]] self->cActiveAnimCamera::MakeChannel(owner, node, target, outlet);
}
void __fastcall cActiveAnimCameraAdapters::Update(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cActiveAnimCamera::Update();
}
bool __fastcall cActiveAnimCameraAdapters::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromUnknown(unknown)->cActiveAnimCamera::QueryInterface(riid, ppv);
}

} // namespace nGZSceneDBAnim
