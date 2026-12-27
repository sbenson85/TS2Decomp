// cTSWinSceneDBShape (lane 261220s, src/ui/cTSWinSceneDBShape.h): standalone-shape class.
// All non-folded own methods are hooked so derived classes still using game vtables (cTSWinPersonHead, cTSWinSimView)
// dispatch cleanly into our implementation. Folded shared_vf_* bodies remain unhooked.
#include "hook/hooks.h"
#include "ui/cTSWinSceneDBShape.h"

namespace {

cTSWinSceneDBShape *__fastcall Construct(cTSWinSceneDBShape *self, void *)
{
    return self->Construct();
}

void __fastcall Destruct(cTSWinSceneDBShape *self, void *)
{
    self->Destruct();
}

cTSWinSceneDBShape *__fastcall DeletingDestructor(cTSWinSceneDBShape *self, void *, uint32_t flags)
{
    return self->DeletingDestructor(flags);
}

// ---- primary face (+0, cITSWinSceneDBShape) ----

bool __fastcall QueryInterface(cTSWinSceneDBShape *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSWinSceneDBShape::QueryInterface(riid, ppv);
}

bool __fastcall SetShapeNodeSimple(cTSWinSceneDBShape *self, void *, nGZSceneGraph::cICompositionTreeNode *node,
                                   uint32_t unused)
{
    return self->cTSWinSceneDBShape::SetShapeNodeSimple(node, unused);
}

bool __fastcall SetShapeNode(cTSWinSceneDBShape *self, void *, nGZSceneGraph::cICompositionTreeNode *node,
                             nGZCompGeom::cIBound *bounds)
{
    return self->cTSWinSceneDBShape::SetShapeNode(node, bounds);
}

bool __fastcall QueryShapeInterface(cTSWinSceneDBShape *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSWinSceneDBShape::QueryShapeInterface(riid, ppv);
}

bool __fastcall SetViewerTranslation(cTSWinSceneDBShape *self, void *, const float *pos)
{
    return self->cTSWinSceneDBShape::SetViewerTranslation(pos);
}

bool __fastcall SetViewerRotation(cTSWinSceneDBShape *self, void *, const float *quat)
{
    return self->cTSWinSceneDBShape::SetViewerRotation(quat);
}

void __fastcall FrameShape(cTSWinSceneDBShape *self, void *)
{
    self->cTSWinSceneDBShape::FrameShape();
}

void __fastcall FrameShapeZoom(cTSWinSceneDBShape *self, void *, float zoom, float tilt)
{
    self->cTSWinSceneDBShape::FrameShapeZoom(zoom, tilt);
}

bool __fastcall AddDirectionalLight(cTSWinSceneDBShape *self, void *, float intensity, const float *color,
                                    const float *direction, uint32_t outIid, void **outPtr)
{
    return self->cTSWinSceneDBShape::AddDirectionalLight(intensity, color, direction, outIid, outPtr);
}

bool __fastcall AddDirectionalLightAngles(cTSWinSceneDBShape *self, void *, float intensity, const float *color,
                                          float azimuth, float elevation, uint32_t outIid, void **outPtr)
{
    return self->cTSWinSceneDBShape::AddDirectionalLightAngles(intensity, color, azimuth, elevation, outIid, outPtr);
}

bool __fastcall AddAmbientLight(cTSWinSceneDBShape *self, void *, float intensity, const float *color,
                                uint32_t outIid, void **outPtr)
{
    return self->cTSWinSceneDBShape::AddAmbientLight(intensity, color, outIid, outPtr);
}

bool __fastcall LoadLighting(cTSWinSceneDBShape *self, void *, const char *name)
{
    return self->cTSWinSceneDBShape::LoadLighting(name);
}

bool __fastcall InitAnimation(cTSWinSceneDBShape *self, void *, nGZSceneDBAnim::cIAnimTimer *timer)
{
    return self->cTSWinSceneDBShape::InitAnimation(timer);
}

bool __fastcall PlayAnimation(cTSWinSceneDBShape *self, void *, const cIGZString *name, uint32_t loops, uint32_t a3,
                              float speed)
{
    return self->cTSWinSceneDBShape::PlayAnimation(name, loops, a3, speed);
}

void __fastcall StopAnimations(cTSWinSceneDBShape *self, void *)
{
    self->cTSWinSceneDBShape::StopAnimations();
}

void __fastcall SetAnimate(cTSWinSceneDBShape *self, void *, bool animate)
{
    self->cTSWinSceneDBShape::SetAnimate(animate);
}

void __fastcall UpdateAnimation(cTSWinSceneDBShape *self, void *)
{
    self->cTSWinSceneDBShape::UpdateAnimation();
}

void __fastcall ScaleLightIntensities(cTSWinSceneDBShape *self, void *, float scale)
{
    self->cTSWinSceneDBShape::ScaleLightIntensities(scale);
}

bool __fastcall RemoveNode(cTSWinSceneDBShape *self, void *, nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cTSWinSceneDBShape::RemoveNode(node);
}

void __fastcall SetMargins(cTSWinSceneDBShape *self, void *, int32_t left, int32_t right, int32_t top, int32_t bottom)
{
    self->cTSWinSceneDBShape::SetMargins(left, right, top, bottom);
}

void __fastcall SetRotationControl(cTSWinSceneDBShape *self, void *, bool allowX, bool allowY, float speedX,
                                   float speedY)
{
    self->cTSWinSceneDBShape::SetRotationControl(allowX, allowY, speedX, speedY);
}

void __fastcall RotateYaw(cTSWinSceneDBShape *self, void *, float delta)
{
    self->cTSWinSceneDBShape::RotateYaw(delta);
}

void __fastcall RotatePitch(cTSWinSceneDBShape *self, void *, float delta)
{
    self->cTSWinSceneDBShape::RotatePitch(delta);
}

void __fastcall ResetRotation(cTSWinSceneDBShape *self, void *)
{
    self->cTSWinSceneDBShape::ResetRotation();
}

void __fastcall UpdateScaledViewport(cTSWinSceneDBShape *self, void *)
{
    self->cTSWinSceneDBShape::UpdateScaledViewport();
}

int32_t __fastcall PlayAnimationBlend(cTSWinSceneDBShape *self, void *, const cIGZString *name, int32_t startOffset,
                                      uint32_t a3, int32_t loops, float blendParam)
{
    return self->cTSWinSceneDBShape::PlayAnimationBlend(name, startOffset, a3, loops, blendParam);
}

void __fastcall SetScene(cTSWinSceneDBShape *self, void *, nGZSceneGraph::cISceneNode *scene)
{
    self->cTSWinSceneDBShape::SetScene(scene);
}

cGZRect *__fastcall GetViewRect(cTSWinSceneDBShape *self, void *)
{
    return self->GetViewRect();
}

// ---- secondary face (+4, cGZWin) ----

bool __fastcall Activate(cGZWin *face, void *)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::Activate();
}

bool __fastcall Teardown(cGZWin *face, void *)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::Teardown();
}

void __fastcall SetArea(cGZWin *face, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::SetArea(left, top, right, bottom);
}

bool __fastcall Draw(cGZWin *face, void *)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::Draw();
}

void __fastcall UpdateScreenArea(cGZWin *face, void *)
{
    static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::UpdateScreenArea();
}

bool __fastcall OnMouseDown(cGZWin *face, void *, int32_t x, int32_t y, uint32_t flags)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnMouseDown(x, y, flags);
}

bool __fastcall OnMouseUp(cGZWin *face, void *, int32_t x, int32_t y, uint32_t flags)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnMouseUp(x, y, flags);
}

bool __fastcall OnMouseMove(cGZWin *face, void *, int32_t x, int32_t y, uint32_t flags)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnMouseMove(x, y, flags);
}

bool __fastcall OnCaptureChanged(cGZWin *face, void *, ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnCaptureChanged(oldCapture, newCapture);
}

bool __fastcall OnMouseEnter(cGZWin *face, void *, uint32_t flags)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnMouseEnter(flags);
}

bool __fastcall OnMouseExit(cGZWin *face, void *, uint32_t flags)
{
    return static_cast<cTSWinSceneDBShape *>(face)->cTSWinSceneDBShape::OnMouseExit(flags);
}

const HookSpec kHooks[] = {
    {"cTSWinSceneDBShape_Construct", 0x5cb195, 32, 0xb3c7c646, reinterpret_cast<void *>(&Construct)},
    {"cTSWinSceneDBShape_Create", 0x5cc6f5, 32, 0x0c1c982a, reinterpret_cast<void *>(&cTSWinSceneDBShape::Create)},
    {"cTSWinSceneDBShape_Destruct", 0x5cb25d, 32, 0x1d0dda3c, reinterpret_cast<void *>(&Destruct)},
    {"cTSWinSceneDBShape_DeletingDestructor", 0x5cb31d, 32, 0xcbeb64be, reinterpret_cast<void *>(&DeletingDestructor)},
    {"cTSWinSceneDBShape_QueryInterface", 0x5ccdcf, 32, 0xd3ba6fc7, reinterpret_cast<void *>(&QueryInterface)},
    {"cTSWinSceneDBShape_SetShapeNodeSimple", 0x5cd383, 14, 0x5986fbcb, reinterpret_cast<void *>(&SetShapeNodeSimple)},
    {"cTSWinSceneDBShape_SetShapeNode", 0x5cd042, 32, 0x924adca6, reinterpret_cast<void *>(&SetShapeNode)},
    {"cTSWinSceneDBShape_QueryShapeInterface", 0x5ccade, 19, 0x89c84332, reinterpret_cast<void *>(&QueryShapeInterface)},
    {"cTSWinSceneDBShape_SetViewerTranslation", 0x5cd391, 31, 0x2e8c1e69, reinterpret_cast<void *>(&SetViewerTranslation)},
    {"cTSWinSceneDBShape_SetViewerRotation", 0x5cd2a6, 32, 0xe11eaae7, reinterpret_cast<void *>(&SetViewerRotation)},
    {"cTSWinSceneDBShape_FrameShape", 0x5cbec9, 32, 0xff76a48c, reinterpret_cast<void *>(&FrameShape)},
    {"cTSWinSceneDBShape_FrameShapeZoom", 0x5cc14e, 32, 0x3dba1ee8, reinterpret_cast<void *>(&FrameShapeZoom)},
    {"cTSWinSceneDBShape_AddDirectionalLight", 0x5cba57, 32, 0x20cc697b, reinterpret_cast<void *>(&AddDirectionalLight)},
    {"cTSWinSceneDBShape_AddDirectionalLightAngles", 0x5cbd79, 32, 0xf58cefa6, reinterpret_cast<void *>(&AddDirectionalLightAngles)},
    {"cTSWinSceneDBShape_AddAmbientLight", 0x5cb33f, 32, 0xab2fc395, reinterpret_cast<void *>(&AddAmbientLight)},
    {"cTSWinSceneDBShape_LoadLighting", 0x5cbbf7, 32, 0x7597abf1, reinterpret_cast<void *>(&LoadLighting)},
    {"cTSWinSceneDBShape_InitAnimation", 0x5cb47f, 32, 0x8f9d7041, reinterpret_cast<void *>(&InitAnimation)},
    {"cTSWinSceneDBShape_PlayAnimation", 0x5cb663, 32, 0x597569f4, reinterpret_cast<void *>(&PlayAnimation)},
    {"cTSWinSceneDBShape_StopAnimations", 0x5cce10, 16, 0x7b30eae6, reinterpret_cast<void *>(&StopAnimations)},
    {"cTSWinSceneDBShape_SetAnimate", 0x5cceb5, 13, 0xee90f567, reinterpret_cast<void *>(&SetAnimate)},
    {"cTSWinSceneDBShape_UpdateAnimation", 0x5cbe90, 32, 0x8e779bbb, reinterpret_cast<void *>(&UpdateAnimation)},
    {"cTSWinSceneDBShape_ScaleLightIntensities", 0x5ccd27, 32, 0x4fa7a51a, reinterpret_cast<void *>(&ScaleLightIntensities)},
    {"cTSWinSceneDBShape_RemoveNode", 0x5cce20, 32, 0x929f397c, reinterpret_cast<void *>(&RemoveNode)},
    {"cTSWinSceneDBShape_SetMargins", 0x5cd27b, 32, 0x87536a10, reinterpret_cast<void *>(&SetMargins)},
    {"cTSWinSceneDBShape_SetRotationControl", 0x5cc55e, 32, 0xe58b422d, reinterpret_cast<void *>(&SetRotationControl)},
    {"cTSWinSceneDBShape_RotateYaw", 0x5ccb71, 32, 0xb2b0346e, reinterpret_cast<void *>(&RotateYaw)},
    {"cTSWinSceneDBShape_RotatePitch", 0x5ccb0e, 32, 0xb2b0346e, reinterpret_cast<void *>(&RotatePitch)},
    {"cTSWinSceneDBShape_ResetRotation", 0x5cce79, 32, 0x0f408884, reinterpret_cast<void *>(&ResetRotation)},
    {"cTSWinSceneDBShape_UpdateScaledViewport", 0x5cc5b5, 32, 0x5e25de77, reinterpret_cast<void *>(&UpdateScaledViewport)},
    {"cTSWinSceneDBShape_PlayAnimationBlend", 0x5cb801, 32, 0x7fb5ba73, reinterpret_cast<void *>(&PlayAnimationBlend)},
    {"cTSWinSceneDBShape_SetScene", 0x5cd30b, 32, 0x5f4e094a, reinterpret_cast<void *>(&SetScene)},
    {"cTSWinSceneDBShape_GetViewRect", 0x5ccb07, 7, 0x731374d6, reinterpret_cast<void *>(&GetViewRect)},
    {"cTSWinSceneDBShape_Activate", 0x5ccbd4, 32, 0xfc89ec67, reinterpret_cast<void *>(&Activate)},
    {"cTSWinSceneDBShape_Teardown", 0x5cd3b0, 32, 0x7e86b7b4, reinterpret_cast<void *>(&Teardown)},
    {"cTSWinSceneDBShape_SetArea", 0x5ccec2, 32, 0x577e9b8d, reinterpret_cast<void *>(&SetArea)},
    {"cTSWinSceneDBShape_Draw", 0x5cca98, 32, 0xd1f76100, reinterpret_cast<void *>(&Draw)},
    {"cTSWinSceneDBShape_UpdateScreenArea", 0x5cc42b, 32, 0xd9f78ba4, reinterpret_cast<void *>(&UpdateScreenArea)},
    {"cTSWinSceneDBShape_OnMouseDown", 0x5cc7ee, 32, 0x781c55ff, reinterpret_cast<void *>(&OnMouseDown)},
    {"cTSWinSceneDBShape_OnMouseUp", 0x5cc9e4, 32, 0x63da0021, reinterpret_cast<void *>(&OnMouseUp)},
    {"cTSWinSceneDBShape_OnMouseMove", 0x5cc94c, 32, 0xb05b437d, reinterpret_cast<void *>(&OnMouseMove)},
    {"cTSWinSceneDBShape_OnCaptureChanged", 0x5cc730, 32, 0x4ee66a7e, reinterpret_cast<void *>(&OnCaptureChanged)},
    {"cTSWinSceneDBShape_OnMouseEnter", 0x5cc866, 32, 0xcd72aa3b, reinterpret_cast<void *>(&OnMouseEnter)},
    {"cTSWinSceneDBShape_OnMouseExit", 0x5cc8d9, 32, 0x1b72d32e, reinterpret_cast<void *>(&OnMouseExit)},
};
REGISTER_HOOKS(kHooks);

} // namespace
