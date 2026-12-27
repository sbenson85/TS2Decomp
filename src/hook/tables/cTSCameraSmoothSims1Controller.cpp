#include "compgeom/VecStream.h"
#include "hook/hooks.h"
#include "sg/cTSCameraSmoothSims1Controller.h"

namespace {

using A = cTSCameraSmoothSims1ControllerAdapters;
using Self = cTSCameraSmoothSims1Controller;

// cTSCameraSmoothSims1Controller (lane 261123q): the Sims 1 style camera. The factory (also stored by
// src/rz/COMDirectorData.cpp as the class's factory RVA) and the constructor are ours; the bodies below are reached through
// the class's vtables and the vtordisp thunks (each delivers the static `this` the adapter takes,
// src/sg/cTSCameraSmoothSims1Controller.h). Not hooked: the thunks, own slots 11 / 12 (shared_vf_140fe0). Update 0xb4c1b0 and
// OnQuery 0xb48110 by lane 261124f.
const HookSpec kHooks[] = {
    {"cTSCameraSmoothSims1Controller_Constructor", 0xb45b70, 32, 0x5b0b3e40,
     const_cast<void *>(CameraSmoothSims1ControllerConstructor())},
    {"cTSCameraSmoothSims1Controller_DestroyTemplatePart", 0xb460e0, 32, 0xa1a8f238,
     reinterpret_cast<void *>(&A::DestroyTemplatePart)},
    {"cTSCameraSmoothSims1Controller_DeletingDestructor", 0x35a340, 32, 0xaee082ee, reinterpret_cast<void *>(&A::Delete)},
    {"cTSCameraSmoothSims1Controller_Create", 0xb48000, 32, 0xc7241edc, reinterpret_cast<void *>(&Self::Create)},
    {"cTSCameraSmoothSims1Controller_ClassId", 0xb48080, 6, 0x824b9064, reinterpret_cast<void *>(&Self::ClassId)},
    // The message target face (every face's slots 0-2 through thunks).
    {"cTSCameraSmoothSims1Controller_QueryInterface", 0xb49d00, 32, 0x77a9abe0, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSCameraSmoothSims1Controller_AddRef", 0xb466f0, 17, 0x05881e65, reinterpret_cast<void *>(&A::AddRef)},
    {"cTSCameraSmoothSims1Controller_Release", 0xb49fe0, 17, 0x0e63d3dc, reinterpret_cast<void *>(&A::Release)},
    {"cTSCameraSmoothSims1Controller_DoMessage", 0xb46fa0, 32, 0x793815ec, reinterpret_cast<void *>(&A::DoMessage)},
    // The registry and the behaviour face.
    {"cTSCameraSmoothSims1Controller_RegistryFor", 0xb49e80, 32, 0x5ac1a059,
     reinterpret_cast<void *>(&cTSCameraSmoothSims1ControllerRegistry::RegistryFor)},
    {"cTSCameraSmoothSims1Controller_GenericRegistry", 0xb49310, 32, 0x8ff279cf, reinterpret_cast<void *>(&A::GenericRegistry)},
    {"cTSCameraSmoothSims1Controller_GetEventIds", 0xb46990, 32, 0x9f4eb9f1, reinterpret_cast<void *>(&A::GetEventIds)},
    {"cTSCameraSmoothSims1Controller_TemplateGetEventAttribute", 0xb46c10, 32, 0x44150bbb,
     reinterpret_cast<void *>(&A::TemplateGetEventAttribute)},
    {"cTSCameraSmoothSims1Controller_GetEventAttribute", 0xb46cf0, 32, 0x44150bbb,
     reinterpret_cast<void *>(&A::GetEventAttribute)},
    {"cTSCameraSmoothSims1Controller_OnQuery", 0xb48110, 32, 0x9e36de72, reinterpret_cast<void *>(&A::OnQuery)},
    {"cTSCameraSmoothSims1Controller_GetEventCount",0xb49a90, 32, 0x8ff279cf, reinterpret_cast<void *>(&A::GetEventCount)},
    // Own slots (+0).
    {"cTSCameraSmoothSims1Controller_SetTargetPoint", 0xb4aeb0, 32, 0x99a9660a, reinterpret_cast<void *>(&A::SetTargetPoint)},
    {"cTSCameraSmoothSims1Controller_SnapToTargets", 0xb4bc60, 32, 0xd4316e06, reinterpret_cast<void *>(&A::SnapToTargets)},
    {"cTSCameraSmoothSims1Controller_ZoomSegment", 0xb4d1c0, 32, 0x137333b2, reinterpret_cast<void *>(&A::ZoomSegment)},
    {"cTSCameraSmoothSims1Controller_ClampToZoomRange", 0xb46e90, 32, 0x82ff3057,
     reinterpret_cast<void *>(&A::ClampToZoomRange)},
    // The generic face.
    {"cTSCameraSmoothSims1Controller_Init", 0xb48cc0, 32, 0x532e75a5, reinterpret_cast<void *>(&A::Init)},
    {"cTSCameraSmoothSims1Controller_Shutdown", 0xb4bbe0, 32, 0x1589f75c, reinterpret_cast<void *>(&A::Shutdown)},
    {"cTSCameraSmoothSims1Controller_CopyParams", 0xb4aef0, 32, 0xd9012a3f, reinterpret_cast<void *>(&A::CopyParams)},
    {"cTSCameraSmoothSims1Controller_EnableMessages", 0xb4ac70, 32, 0xd6e63128,
     reinterpret_cast<void *>(&A::EnableMessages)},
    {"cTSCameraSmoothSims1Controller_RegisterBindings", 0xb475b0, 32, 0xd4f3b9f9,
     reinterpret_cast<void *>(&A::RegisterBindings)},
    {"cTSCameraSmoothSims1Controller_Slot6", 0xb4b730, 32, 0x1f30cec0, reinterpret_cast<void *>(&A::UnidentifiedSlot6)},
    {"cTSCameraSmoothSims1Controller_Update", 0xb4c1b0, 32, 0x518cf2a8, reinterpret_cast<void *>(&A::Update)},
    {"cTSCameraSmoothSims1Controller_Slot18", 0xb475a0, 7, 0xbd6e6ac0, reinterpret_cast<void *>(&A::FieldOfView)},
    // The settings face.
    {"cTSCameraSmoothSims1Controller_SetFollowEnabled", 0xb4bb20, 32, 0x6958b3d6,
     reinterpret_cast<void *>(&A::SetFollowEnabled)},
    {"cTSCameraSmoothSims1Controller_SetInterpolationEnabled", 0xb4aea0, 13, 0xd903c318,
     reinterpret_cast<void *>(&A::SetInterpolationEnabled)},
    {"cTSCameraSmoothSims1Controller_SetFollowTarget", 0xb4b960, 32, 0xfa8684d1, reinterpret_cast<void *>(&A::SetFollowTarget)},
    {"cTSCameraSmoothSims1Controller_SetFollowOffset", 0xb4bb00, 28, 0x376837e0, reinterpret_cast<void *>(&A::SetFollowOffset)},
    {"cTSCameraSmoothSims1Controller_SetZoomLevels", 0xb4bbb0, 32, 0x0e9f52c5, reinterpret_cast<void *>(&A::SetZoomLevels)},
    {"cTSCameraSmoothSims1Controller_SetZoomLevel", 0xb4b600, 32, 0xc264b4ce, reinterpret_cast<void *>(&A::SetZoomLevel)},
    {"cTSCameraSmoothSims1Controller_SetZoomCurves", 0xb4b580, 32, 0xa998e726, reinterpret_cast<void *>(&A::SetZoomCurves)},
    {"cTSCameraSmoothSims1Controller_SetZoomPitches", 0xb4b810, 32, 0xf7810904, reinterpret_cast<void *>(&A::SetZoomPitches)},
    {"cTSCameraSmoothSims1Controller_SetPitchSlope", 0xb4bb50, 17, 0x78ebc8b7, reinterpret_cast<void *>(&A::SetPitchSlope)},
    {"cTSCameraSmoothSims1Controller_SetZoomScale", 0xb4bb70, 17, 0x8ca4eca4, reinterpret_cast<void *>(&A::SetZoomScale)},
    {"cTSCameraSmoothSims1Controller_SetHeadings", 0xb4b800, 11, 0x47c86510, reinterpret_cast<void *>(&A::SetHeadings)},
    {"cTSCameraSmoothSims1Controller_SetHeadingIndex", 0xb4b5b0, 32, 0xe657512d, reinterpret_cast<void *>(&A::SetHeadingIndex)},
    {"cTSCameraSmoothSims1Controller_SetSmoothing", 0xb4bb90, 31, 0xa42c0674, reinterpret_cast<void *>(&A::SetSmoothing)},
    {"cTSCameraSmoothSims1Controller_SetMoveSmoothing", 0xb4b950, 13, 0x2149f199,
     reinterpret_cast<void *>(&A::SetMoveSmoothing)},
    {"cTSCameraSmoothSims1Controller_SetZoomRamp", 0xb4b640, 32, 0xdd39e9c9, reinterpret_cast<void *>(&A::SetZoomRamp)},
    {"cTSCameraSmoothSims1Controller_GetFollowEnabled", 0xb4bcd0, 7, 0x31ed37a3,
     reinterpret_cast<void *>(&A::GetFollowEnabled)},
    {"cTSCameraSmoothSims1Controller_GetInterpolationEnabled", 0xb46710, 7, 0xd35d37f0,
     reinterpret_cast<void *>(&A::GetInterpolationEnabled)},
    {"cTSCameraSmoothSims1Controller_GetZoomFraction", 0xb4d140, 32, 0x8804e07e, reinterpret_cast<void *>(&A::GetZoomFraction)},
    {"cTSCameraSmoothSims1Controller_GetZoomRange", 0xb4d250, 32, 0x5cb09cba, reinterpret_cast<void *>(&A::GetZoomRange)},
    {"cTSCameraSmoothSims1Controller_GetZoomLevelCount", 0xb49ae0, 16, 0xd2141126,
     reinterpret_cast<void *>(&A::GetZoomLevelCount)},
    {"cTSCameraSmoothSims1Controller_GetTargetPoint", 0xb46f30, 28, 0x574e6bff, reinterpret_cast<void *>(&A::GetTargetPoint)},
    {"cTSCameraSmoothSims1Controller_GetCurrentPoint", 0xb46f00, 28, 0xdd5c5c75, reinterpret_cast<void *>(&A::GetCurrentPoint)},
    {"cTSCameraSmoothSims1Controller_GetMoveTarget", 0xb46f20, 7, 0x5829c414, reinterpret_cast<void *>(&A::GetMoveTarget)},
    {"cTSCameraSmoothSims1Controller_GetMoveCurrent", 0xb46ee0, 7, 0xada962d4, reinterpret_cast<void *>(&A::GetMoveCurrent)},
    {"cTSCameraSmoothSims1Controller_GetZoomCurrent", 0xb46ec0, 7, 0xc9783753, reinterpret_cast<void *>(&A::GetZoomCurrent)},
    {"cTSCameraSmoothSims1Controller_GetNearClip", 0xb46ef0, 7, 0x142c564c,
     reinterpret_cast<void *>(&A::GetNearClip)},
    {"cTSCameraSmoothSims1Controller_GetFarClip", 0xb46ed0, 7, 0x101d9449,
     reinterpret_cast<void *>(&A::GetFarClip)},
    {"cTSCameraSmoothSims1Controller_CaptureCurrentBookmark", 0xb48090, 28, 0x0a59658e,
     reinterpret_cast<void *>(&A::CaptureCurrentBookmark)},
    {"cTSCameraSmoothSims1Controller_RestoreBookmarkFrom", 0xb4b900, 32, 0x2c97bc85,
     reinterpret_cast<void *>(&A::RestoreBookmarkFrom)},
    {"cTSCameraSmoothSims1Controller_SetPose", 0xb4bce0, 32, 0x7d006cfb, reinterpret_cast<void *>(&A::SetPose)},
    {"cTSCameraSmoothSims1Controller_StepPointByVelocity", 0xb4cd90, 32, 0x17dcc1a8,
     reinterpret_cast<void *>(&A::StepPointByVelocity)},
    {"cTSCameraSmoothSims1Controller_CaptureBookmark", 0xb4a920, 32, 0x2aa2059c,
     reinterpret_cast<void *>(&A::CaptureBookmark)},
    {"cTSCameraSmoothSims1Controller_RestoreBookmark", 0xb4a760, 32, 0x2fec3be9,
     reinterpret_cast<void *>(&A::RestoreBookmark)},
    {"cTSCameraSmoothSims1Controller_CopyStateFrom", 0xb49360, 32, 0x1b8de1bf, reinterpret_cast<void *>(&A::CopyStateFrom)},
    {"cTSCameraSmoothSims1Controller_ComputePose", 0xb4cec0, 32, 0x2df486c2, reinterpret_cast<void *>(&A::ComputePose)},
    {"cTSCameraSmoothSims1Controller_DoMessage2", 0xb46fd0, 32, 0xd33de588, reinterpret_cast<void *>(&A::DoMessage2)},
    {"cTSCameraSmoothSims1Controller_Reset", 0xb4a000, 32, 0x6bea1829, reinterpret_cast<void *>(&A::Reset)},
    {"cTSCameraSmoothSims1Controller_PlaceOnScene", 0xb49af0, 32, 0xf9c7b327, reinterpret_cast<void *>(&A::PlaceOnScene)},
    {"cTSCameraSmoothSims1Controller_SaveState", 0xb4aa40, 32, 0xf948aac9, reinterpret_cast<void *>(&A::SaveState)},
    {"cTSCameraSmoothSims1Controller_LoadState", 0xb48f30, 32, 0x12e9d8bc, reinterpret_cast<void *>(&A::LoadState)},
    {"cTSCameraSmoothSims1Controller_PlaceFromViewer", 0xb495b0, 32, 0x9c9ca66f,
     reinterpret_cast<void *>(&A::PlaceFromViewer)},
    // The smoothed values' steps (src/sg/cTSCameraSmoothValue.cpp; also the audio's, the UI's and the first-person
    // camera's).
    {"cTSCameraSmoothFloat_Step", 0x98b980, 32, 0x2b4ad154, MemberAddress(&cTSCameraSmoothFloat::Step)},
    {"cTSCameraSmoothFloat_StepAngle", 0x98b870, 32, 0x225c467a, MemberAddress(&cTSCameraSmoothFloat::StepAngle)},
    {"cTSCameraSmoothVec3_Step", 0x98ba40, 32, 0xcec79043, MemberAddress(&cTSCameraSmoothVec3::Step)},
    {"nGZCompGeom_ReadVec2", 0x1a81c0, 32, 0xeb6fd3d6, reinterpret_cast<void *>(&nGZCompGeom::ReadVec2)},
    {"nGZCompGeom_WriteVec2", 0x1a8260, 32, 0xca455981, reinterpret_cast<void *>(&nGZCompGeom::WriteVec2)},
    {"nGZCompGeom_ReadVec3", 0x1a81f0, 32, 0x0631294c, reinterpret_cast<void *>(&nGZCompGeom::ReadVec3)},
    {"nGZCompGeom_WriteVec3", 0x1a82a0, 32, 0xf11a0ad9, reinterpret_cast<void *>(&nGZCompGeom::WriteVec3)},
};
REGISTER_HOOKS(kHooks);

} // namespace
