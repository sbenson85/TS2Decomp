#include "hook/hooks.h"
#include "ui/cTSWinSimView.h"

#include <cstdint>
#include <new>

namespace {

cTSWinSimView *__fastcall Construct(cTSWinSimView *self, void *)
{
    return ::new (self) cTSWinSimView();
}

void __fastcall Destruct(cTSWinSimView *self, void *)
{
    self->cTSWinSimView::~cTSWinSimView();
}

bool __fastcall QueryInterface(cTSWinSimView *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSWinSimView::QueryInterface(riid, ppv);
}

void __fastcall RotateYaw(cTSWinSimView *self, void *, float delta)
{
    self->cTSWinSimView::RotateYaw(delta);
}

bool __fastcall Activate(cGZWin *self, void *)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::Activate();
}

bool __fastcall Teardown(cGZWin *self, void *)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::Teardown();
}

void __fastcall SetAreaRect(cGZWin *self, void *, const int32_t *rect)
{
    static_cast<cTSWinSimView *>(self)->cTSWinSimView::SetAreaRect(rect);
}

bool __fastcall Draw(cGZWin *self, void *)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::Draw();
}

int32_t __fastcall LoadProperties(cITSWinSimView *self, void *)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::LoadProperties();
}

void __fastcall SetSim(cITSWinSimView *self, void *, cIGZUnknown *sim, uint32_t category, uint32_t outfitFlags)
{
    static_cast<cTSWinSimView *>(self)->cTSWinSimView::SetSim(sim, category, outfitFlags);
}

void __fastcall SetOutfit(cITSWinSimView *self, void *, cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags,
                          bool rotateHalfPi)
{
    static_cast<cTSWinSimView *>(self)->cTSWinSimView::SetOutfit(outfit, category, outfitFlags, rotateHalfPi);
}

void __fastcall ApplyBodyMorphs(cITSWinSimView *self, void *)
{
    static_cast<cTSWinSimView *>(self)->cTSWinSimView::ApplyBodyMorphs();
}

void __fastcall ApplySpeciesSettings(cITSWinSimView *self, void *)
{
    static_cast<cTSWinSimView *>(self)->cTSWinSimView::ApplySpeciesSettings();
}

bool __fastcall SetZoomFactor(cITSWinSimView *self, void *, float factor)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::SetZoomFactor(factor);
}

bool __fastcall SetCameraTilt(cITSWinSimView *self, void *, float zoom, float tilt, bool updateNow)
{
    return static_cast<cTSWinSimView *>(self)->cTSWinSimView::SetCameraTilt(zoom, tilt, updateNow);
}

const HookSpec kHooks[] = {
    {"cTSWinSimView_Ctor", 0x627835, 32, 0x3a621054, reinterpret_cast<void *>(&Construct)},
    {"cTSWinSimView_Dtor", 0x6278bd, 32, 0x9bee1310, reinterpret_cast<void *>(&Destruct)},
    {"cTSWinSimView_DeletingDtor", 0x62792b, 32, 0x0d8d2482,
     reinterpret_cast<void *>(&cTSWinSimView::DeletingDestructor)},
    {"cTSWinSimView_Create", 0x62797c, 32, 0x557fa66a, reinterpret_cast<void *>(&cTSWinSimView::Create)},
    {"cTSWinSimView_QueryInterface", 0x627d2b, 32, 0x12705081, reinterpret_cast<void *>(&QueryInterface)},
    {"cTSWinSimView_RotateYaw", 0x627a07, 20, 0xd3697ffb, reinterpret_cast<void *>(&RotateYaw)},
    {"cTSWinSimView_Activate", 0x627a26, 32, 0x44d84615, reinterpret_cast<void *>(&Activate)},
    {"cTSWinSimView_Teardown", 0x62877e, 32, 0x168e5f40, reinterpret_cast<void *>(&Teardown)},
    {"cTSWinSimView_SetAreaRect", 0x627d8c, 32, 0xcaab8dd1, reinterpret_cast<void *>(&SetAreaRect)},
    {"cTSWinSimView_Draw", 0x6279c5, 32, 0x8f61b12f, reinterpret_cast<void *>(&Draw)},
    {"cTSWinSimView_LoadProperties", 0x627a83, 32, 0x40590b28, reinterpret_cast<void *>(&LoadProperties)},
    {"cTSWinSimView_SetSim", 0x62866b, 32, 0x4cda31b0, reinterpret_cast<void *>(&SetSim)},
    {"cTSWinSimView_SetOutfit", 0x627e26, 32, 0x61e087ca, reinterpret_cast<void *>(&SetOutfit)},
    {"cTSWinSimView_ApplyBodyMorphs", 0x627958, 32, 0x5be4b95d, reinterpret_cast<void *>(&ApplyBodyMorphs)},
    {"cTSWinSimView_ApplyOutfitMorphs", 0x3ad940, 32, 0xf8957cac, reinterpret_cast<void *>(&ApplyOutfitMorphs)},
    {"cTSWinSimView_ApplySpeciesSettings", 0x6287a3, 32, 0x225bc725, reinterpret_cast<void *>(&ApplySpeciesSettings)},
    {"cTSWinSimView_SetZoomFactor", 0x627dcc, 16, 0x4745426a, reinterpret_cast<void *>(&SetZoomFactor)},
    {"cTSWinSimView_SetCameraTilt", 0x627ddc, 32, 0xb4c35cd8, reinterpret_cast<void *>(&SetCameraTilt)},
};
REGISTER_HOOKS(kHooks);

} // namespace
