// cTSUIThumbnailFactory, cTSUIThumbnailFactorySceneBased (src/ui/) and the picture records they store
// (src/ui/ThumbnailRecordIO.h). Ten build-catalogue concrete factories are now ours (lane 261223d); the remaining
// concrete factories are still the game's and call these base constructors/destructors and hold these slots in their
// own vtables, so every slot with a body of its own is hooked. The shared bodies (docs/subsystems/ui-game.md) are not.
#include "hook/hooks.h"
#include "ui/ThumbnailRecordIO.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <new>

namespace {

using nGZSceneGraph::cICompositionTreeNode;

// ---- cTSUIThumbnailFactory ----

using Base = cTSUIThumbnailFactory;

void __fastcall Base_Destruct(Base *self, void *) { self->Base::~Base(); }

Base *__fastcall Base_DeletingDestructor(Base *self, void *, uint32_t flags)
{
    self->Base::~Base();
    if (flags & 1) ::operator delete(self, sizeof(Base));
    return self;
}

bool __fastcall Base_QueryInterface(Base *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Base::QueryInterface(riid, out);
}

bool __fastcall Base_CreateInstance(Base *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                    uint32_t loadFlags, uint32_t reserved)
{
    [[msvc::forceinline_calls]] return self->Base::CreateInstance(record, riid, out, loadFlags, reserved);
}

bool __fastcall Base_WriteRecord(Base *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->Base::WriteRecord(resource, record);
}

// ---- cTSUIThumbnailFactorySceneBased ----

using Scene = cTSUIThumbnailFactorySceneBased;

void __fastcall Scene_Destruct(Scene *self, void *) { self->Scene::~Scene(); }

Scene *__fastcall Scene_DeletingDestructor(Scene *self, void *, uint32_t flags)
{
    self->Scene::~Scene();
    if (flags & 1) ::operator delete(self, sizeof(Scene));
    return self;
}

bool __fastcall Scene_SetUpScene(Scene *self, void *)
{
    [[msvc::forceinline_calls]] return self->Scene::SetUpScene();
}

void __fastcall Scene_CleanUpScene(Scene *self, void *)
{
    [[msvc::forceinline_calls]] self->Scene::CleanUpScene();
}

bool __fastcall Scene_RenderFrame(Scene *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->Scene::RenderFrame(iid, out);
}

bool __fastcall Scene_ReadBackPixels(Scene *self, void *, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->Scene::ReadBackPixels(iid, out);
}

bool __fastcall Scene_UpdateViewport(Scene *self, void *)
{
    [[msvc::forceinline_calls]] return self->Scene::UpdateViewport();
}

void __fastcall Scene_SetModel(Scene *self, void *, cICompositionTreeNode *model, nGZCompGeom::cIBound *bound)
{
    [[msvc::forceinline_calls]] self->Scene::SetModel(model, bound);
}

void __fastcall Scene_PlaceModel(Scene *self, void *, cICompositionTreeNode *model, nGZCompGeom::cIBound *bound)
{
    [[msvc::forceinline_calls]] self->Scene::PlaceModel(model, bound);
}

void __fastcall Scene_SetModelRotation(Scene *self, void *, const float *rotation)
{
    [[msvc::forceinline_calls]] self->Scene::SetModelRotation(rotation);
}

void __fastcall Scene_FrameModel(Scene *self, void *)
{
    [[msvc::forceinline_calls]] self->Scene::FrameModel();
}

void __fastcall Scene_FrameModelFrom(Scene *self, void *, float side)
{
    [[msvc::forceinline_calls]] self->Scene::FrameModelFrom(side);
}

bool __fastcall Scene_LoadViewer(Scene *self, void *, cICompositionTreeNode *node, const char *preferred,
                                 const char *fallback)
{
    [[msvc::forceinline_calls]] return self->Scene::LoadViewer(node, preferred, fallback);
}

bool __fastcall Scene_LoadLightRig(Scene *self, void *, const char *name)
{
    [[msvc::forceinline_calls]] return self->Scene::LoadLightRig(name);
}

bool __fastcall Scene_SetUpAnimation(Scene *self, void *)
{
    [[msvc::forceinline_calls]] return self->Scene::SetUpAnimation();
}

bool __fastcall Scene_PlayAnimation(Scene *self, void *, const cIGZString *name)
{
    [[msvc::forceinline_calls]] return self->Scene::PlayAnimation(name);
}

bool __fastcall Scene_UpdateAnimation(Scene *self, void *)
{
    [[msvc::forceinline_calls]] return self->Scene::UpdateAnimation();
}

bool __fastcall Scene_ApplyMaterial(Scene *self, void *, cICompositionTreeNode *node, const cIGZString *subset,
                                    const cIGZString *material)
{
    [[msvc::forceinline_calls]] return self->Scene::ApplyMaterial(node, subset, material);
}

bool __fastcall Scene_ApplyContextMaterials(Scene *self, void *)
{
    [[msvc::forceinline_calls]] return self->Scene::ApplyContextMaterials();
}

void __fastcall Scene_RestoreMaterials(Scene *self, void *)
{
    [[msvc::forceinline_calls]] self->Scene::RestoreMaterials();
}

bool __fastcall Scene_Render(cITSUIThumbnailFactory *face, void *, uint32_t instance, uint32_t resource, uint32_t iid,
                             void **out)
{
    [[msvc::forceinline_calls]] return static_cast<Scene *>(face)->Scene::Render(instance, resource, iid, out);
}

Scene::cAppliedMaterial *__fastcall AppliedMaterial_Construct(void *memory, void *, const cIGZString &subset,
                                                              const cRZString &previous)
{
    return ::new (memory) Scene::cAppliedMaterial(subset, previous);
}

void __fastcall BoundBox_SetCube(nGZCompGeom::BoundBox *box, void *, const nGZCompGeom::Vec3 &center, float halfExtent)
{
    *box = CubeAround(center, halfExtent);
}

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactory_Construct", 0x7caa63, 32, 0x787f02ff,
     const_cast<uint8_t *>(&cTSUIThumbnailFactory_Constructor)},
    {"cTSUIThumbnailFactory_Destruct", 0x7caaa0, 32, 0xa480d5ec, reinterpret_cast<void *>(&Base_Destruct)},
    {"cTSUIThumbnailFactory_DeletingDestructor", 0x7caae3, 31, 0x66725f91,
     reinterpret_cast<void *>(&Base_DeletingDestructor)},
    {"cTSUIThumbnailFactory_QueryInterface", 0x7cac8b, 32, 0x2d433a26, reinterpret_cast<void *>(&Base_QueryInterface)},
    {"cTSUIThumbnailFactory_CreateInstance", 0x7cab15, 32, 0xc13569bd, reinterpret_cast<void *>(&Base_CreateInstance)},
    {"cTSUIThumbnailFactory_WriteRecord", 0x7cacd5, 32, 0x82adaf0c, reinterpret_cast<void *>(&Base_WriteRecord)},
    {"cTSUIThumbnailFactorySceneBased_Construct", 0x7cb058, 32, 0xb10e2bef,
     const_cast<uint8_t *>(&cTSUIThumbnailFactorySceneBased_Constructor)},
    {"cTSUIThumbnailFactorySceneBased_Destruct", 0x7cb0f2, 32, 0x32d8204f, reinterpret_cast<void *>(&Scene_Destruct)},
    {"cTSUIThumbnailFactorySceneBased_DeletingDestructor", 0x7cb19f, 31, 0xeb8b2370,
     reinterpret_cast<void *>(&Scene_DeletingDestructor)},
    {"cTSUIThumbnailFactorySceneBased_SetUpScene", 0x7cc088, 32, 0x100ab574,
     reinterpret_cast<void *>(&Scene_SetUpScene)},
    {"cTSUIThumbnailFactorySceneBased_CleanUpScene", 0x7ccd13, 32, 0xb92416f1,
     reinterpret_cast<void *>(&Scene_CleanUpScene)},
    {"cTSUIThumbnailFactorySceneBased_RenderFrame", 0x7cc8a3, 32, 0xcddadd73,
     reinterpret_cast<void *>(&Scene_RenderFrame)},
    {"cTSUIThumbnailFactorySceneBased_ReadBackPixels", 0x7cbd67, 32, 0x8cef60c0,
     reinterpret_cast<void *>(&Scene_ReadBackPixels)},
    {"cTSUIThumbnailFactorySceneBased_UpdateViewport", 0x7cc98a, 32, 0x3e7c9910,
     reinterpret_cast<void *>(&Scene_UpdateViewport)},
    {"cTSUIThumbnailFactorySceneBased_SetModel", 0x7ccd0e, 5, 0x08a61f45, reinterpret_cast<void *>(&Scene_SetModel)},
    {"cTSUIThumbnailFactorySceneBased_PlaceModel", 0x7ccab9, 32, 0xa34d0000,
     reinterpret_cast<void *>(&Scene_PlaceModel)},
    {"cTSUIThumbnailFactorySceneBased_SetModelRotation", 0x7cccb2, 32, 0xd96b8725,
     reinterpret_cast<void *>(&Scene_SetModelRotation)},
    {"cTSUIThumbnailFactorySceneBased_FrameModel", 0x7cba67, 32, 0x02303bbb,
     reinterpret_cast<void *>(&Scene_FrameModel)},
    {"cTSUIThumbnailFactorySceneBased_FrameModelFrom", 0x7cbbdd, 32, 0x9a736a78,
     reinterpret_cast<void *>(&Scene_FrameModelFrom)},
    {"cTSUIThumbnailFactorySceneBased_LoadViewer", 0x7cc350, 32, 0x94850a53,
     reinterpret_cast<void *>(&Scene_LoadViewer)},
    {"cTSUIThumbnailFactorySceneBased_LoadLightRig", 0x7cb508, 32, 0x78aaeec5,
     reinterpret_cast<void *>(&Scene_LoadLightRig)},
    {"cTSUIThumbnailFactorySceneBased_SetUpAnimation", 0x7cb1be, 32, 0x180be79e,
     reinterpret_cast<void *>(&Scene_SetUpAnimation)},
    {"cTSUIThumbnailFactorySceneBased_PlayAnimation", 0x7cb381, 32, 0xb7cd2731,
     reinterpret_cast<void *>(&Scene_PlayAnimation)},
    {"cTSUIThumbnailFactorySceneBased_UpdateAnimation", 0x7cba31, 32, 0xcb32eff0,
     reinterpret_cast<void *>(&Scene_UpdateAnimation)},
    {"cTSUIThumbnailFactorySceneBased_ApplyMaterial", 0x7cb638, 32, 0xf412a2fc,
     reinterpret_cast<void *>(&Scene_ApplyMaterial)},
    {"cTSUIThumbnailFactorySceneBased_ApplyContextMaterials", 0x7cb6eb, 32, 0x198caec3,
     reinterpret_cast<void *>(&Scene_ApplyContextMaterials)},
    {"cTSUIThumbnailFactorySceneBased_RestoreMaterials", 0x7cc944, 32, 0xb19d5fd3,
     reinterpret_cast<void *>(&Scene_RestoreMaterials)},
    {"cTSUIThumbnailFactorySceneBased_Render", 0x7cbf2e, 32, 0xfd550dc1, reinterpret_cast<void *>(&Scene_Render)},
    {"cTSUIThumbnailFactorySceneBased_FindBoundMaterial", 0x7cbf7f, 32, 0x06b02bc6,
     MemberAddress<&Scene::FindBoundMaterial>()},
    {"cTSUIThumbnailFactorySceneBased_CollectLightNodes", 0x7cb5d6, 32, 0x55b4291b,
     MemberAddress<&Scene::CollectLightNodes>()},
    {"cTSUIThumbnailFactorySceneBased_AppliedMaterial_Construct", 0x7cada4, 32, 0x7f15c633,
     reinterpret_cast<void *>(&AppliedMaterial_Construct)},
    {"BoundBox_SetCube", 0x19d690, 32, 0x1e791fe9, reinterpret_cast<void *>(&BoundBox_SetCube)},
    {"picture_record_FindGimexFactory", 0xb71780, 32, 0x8df3874d,
     reinterpret_cast<void *>(&picture_record::FindGimexFactory)},
    {"picture_record_ReadPicture", 0xb70db0, 32, 0x4a22ae88, reinterpret_cast<void *>(&picture_record::ReadPicture)},
    {"picture_record_WritePicture", 0xb71120, 32, 0x1fa1f1fa, reinterpret_cast<void *>(&picture_record::WritePicture)},
    {"picture_record_cAlphaPacker_Finish", 0xb70a90, 32, 0x1ef0e138,
     MemberAddress<&picture_record::cAlphaPacker::Finish>()},
    {"picture_record_cAlphaPacker_FlushRun", 0xb70af0, 32, 0xa348d3b7,
     MemberAddress<&picture_record::cAlphaPacker::FlushRun>()},
    {"picture_record_cAlphaUnpacker_StartBlock", 0xb70bf0, 32, 0x6e3b29fd,
     MemberAddress<&picture_record::cAlphaUnpacker::StartBlock>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
