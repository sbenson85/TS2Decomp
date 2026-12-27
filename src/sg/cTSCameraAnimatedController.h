#pragma once
// cTSCameraAnimatedController (lane 261127g): the camera an animation drives (the class factory 0xcc2180, class id
// 0xcd374e0f). A generic controller that keeps no bindings and no position of its own: the animation player moves the
// viewer itself. Turning it on or off sets the settings' enablePostProcessing to match.
//
// The image's classes (RTTI) and ours:
//
//   class cITSCameraAnimatedController : public virtual cITSCameraGenericController   (no slots of its own; a vbptr)
//   class cTSCameraAnimatedController : public cTSCameraGenericController,
//                                       public virtual cITSCameraAnimatedController     (0x84 bytes)
//
//   +0x000 the class's own vtable 0xeb86ec (the generic controller's three slots), +0x004 the vbptr (0xeb87a4),
//          +0x008..0x058 the generic controller's members
//   +0x058 vtordisp, +0x05c the behaviour face (vtable 0xeb86fc, 15 slots)
//   +0x060 vtordisp, +0x064 the generic face (vtable 0xeb873c, 19 slots), its vbptr +0x068 (0xeb87bc)
//   +0x06c vtordisp, +0x070 the message face (vtable 0xeb878c)
//   +0x074 the template's vtable 0xeb87a0 (the deleting destructor 0xcc2150, delete 0x84), its vbptr +0x078 (0xeb87c4),
//          the count +0x07c
//   +0x080 the interface's vbptr (0xeb87d4): the face QueryInterface answers for kIid
//
// Bodies and their `this`: QueryInterface 0xcc2220 the behaviour face (+0x5c; the message face's slot 0 reaches it
// through the thunk 0xcc220e); EnableMessages 0xcc2280 and Update 0xcc2380 the generic face (+0x64, through the thunks
// 0xcc226c and 0xcc2372); the destructor 0xcc20e0 and the deleting destructor 0xcc2150 the template (+0x74).
// Shutdown, Reset and RegisterBindings are overridden by folded bodies the generic face reaches through shared thunks
// (Shutdown 0x2bd07d -> 0x144910, true; Reset 0x25f51d -> 0x140fe0 and RegisterBindings 0x258684 -> 0x300a0, nothing):
// not hooked. Every other slot is the generic controller's, through its own thunks (0xb4d5xx..0xb4dbxx).
#include "sg/cTSCameraGenericController.h"

#include <cstddef>
#include <cstdint>

class cITSCameraAnimatedController : public virtual cITSCameraGenericController {
public:
    static constexpr uint32_t kIid = 0xad374e09;
};

class cTSCameraAnimatedController : public cTSCameraGenericController, public virtual cITSCameraAnimatedController {
public:
    static constexpr size_t kSize = 0x84;
    static constexpr uint32_t kClassId = 0xcd374e0f; // the factory's class id
    static constexpr int kBehaviorOffset = 0x5c;
    static constexpr int kGenericOffset = 0x64;
    static constexpr int kTemplateOffset = 0x74;
    static constexpr int kInterfaceOffset = 0x80;

    cTSCameraAnimatedController(); // 0xcc1fa0 (the most-derived flag on the stack, ret 4): the generic constructor only
    cTSCameraAnimatedController(const cTSCameraAnimatedController &) = delete;
    cTSCameraAnimatedController &operator=(const cTSCameraAnimatedController &) = delete;
    ~cTSCameraAnimatedController() override; // 0xcc20e0 (`this` the template): the generic part (0xb46130)

    // 0xcc2180 (cdecl): a new object, answered as its behaviour face (null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- cIGZUnknown (the behaviour face, +0x5c) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xcc2220

    // ---- cITSCameraGenericController (+0x64) ----
    bool Shutdown() override { return true; }                       // 0x144910 (folded): the message ids stay
    void EnableMessages(bool enable, void *context) override;       // 0xcc2280: the settings' enablePostProcessing
    void Reset() override {}                                        // 0x140fe0 (folded): nothing
    void Update(uint32_t ms, nGZSceneGraph::cIViewerRefNode *viewer) override; // 0xcc2380: the generic Update
    void RegisterBindings(cITSCameraBindingTable *) override {}     // 0x300a0 (folded): no bindings
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraAnimatedController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cTSCameraAnimatedControllerAdapters {
    using Self = cTSCameraAnimatedController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }
    static Self *FromBehavior(void *face) { return At(face, Self::kBehaviorOffset); }
    static Self *FromGeneric(void *face) { return At(face, Self::kGenericOffset); }

    // The template's slot 0 (+0x74): the deleting destructor (flag 1: free the 0x84 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags); // 0xcc2150
    // The behaviour face (+0x5c).
    static bool __fastcall QueryInterface(void *face, void *, uint32_t iid, void **out); // 0xcc2220
    // The generic face (+0x64).
    static void __fastcall EnableMessages(void *face, void *, bool enable, void *context); // 0xcc2280
};

// 0xcc1fa0's and 0xcc20e0's hooks: our constructor and destructor, named for the linker by /alternatename in
// cTSCameraAnimatedController.cpp (a wrong decoration fails the link).
extern "C" const uint8_t L261127g_cTSCameraAnimatedController_Constructor;
extern "C" const uint8_t L261127g_cTSCameraAnimatedController_Destructor;
inline const void *CameraAnimatedControllerConstructor() { return &L261127g_cTSCameraAnimatedController_Constructor; }
inline const void *CameraAnimatedControllerDestructor() { return &L261127g_cTSCameraAnimatedController_Destructor; }
