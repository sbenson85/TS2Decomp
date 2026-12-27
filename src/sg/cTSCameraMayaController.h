#pragma once
// cTSCameraMayaController (lane 261127g): the Maya-style camera (the class factory 0xcc1b30, class id 0xaafc73d2). The
// mouse orbit camera (sg/cTSCameraMouseController.h) with Maya's bindings: Alt with a mouse button turns, zooms or pans,
// the wheel zooms, and F (Reset) frames the scene the manager's viewer shows. Its zoom drag follows whichever pointer
// axis moved further.
//
// The image's classes (RTTI) and ours:
//
//   class cTSCameraMayaController : public cTSCameraMouseController   (0x118 bytes; no interface of its own)
//
//   +0x000 the class's own vtable 0xeb8544 (Mouse's ten slots, none overridden), +0x004 the vbptr (0xeb8618),
//          +0x008..0x0dc cTSCameraMouseController's members
//   +0x0dc..0x0f0 the members below
//   +0x0f0 vtordisp, +0x0f4 the behaviour face (vtable 0xeb8570, 15 slots)
//   +0x0f8 vtordisp, +0x0fc the generic face (vtable 0xeb85b0, 19 slots), its vbptr +0x100 (0xeb862c)
//   +0x104 vtordisp, +0x108 the message face (vtable 0xeb8600)
//   +0x10c the template's vtable 0xeb8614 (the deleting destructor 0xcc1480, delete 0x118), its vbptr +0x110 (0xeb8634),
//          the count +0x114
//
// Bodies and their `this`: OnQuery 0xcc1bf0 and the registry slots 12-14 the behaviour face (+0xf4); RegisterBindings
// 0xcc1870 the generic face (+0xfc); the destructor 0xcc13d0 and the deleting destructor 0xcc1480 the template (+0x10c).
// Every other slot is Mouse's or the generic controller's, reached through this class's vtordisp thunks (listed in
// db/status/cTSCameraMayaController.jsonl).
#include "sg/cTSCameraMouseController.h"

#include <cstddef>
#include <cstdint>

// The record GetEventAttribute answers for an unknown event (an owned static: the image's cell).
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 10881a0);

// The class's registry (0xcc1e00, its map the game global 0x11077f0 behind the guard 0x11077f8; the events registered
// once by 0xcc1070, its flag byte 0x11077fc): a copy of the mouse camera's registry with Reset added.
struct cTSCameraMayaControllerRegistry {
    static constexpr uint32_t kResetId = 0x0afc791d;
    // The Reset record (the image's 0x108840c): a cNullEvent's type, kept 4 words.
    static constexpr nGZEvent::cEventAttribute kReset = {kResetId, "Reset", 1, 0x7b256782, 1, 4};

    // 0xcc1e00 (cdecl): RegisterEvents first, the map (built on first use from the mouse registry as it then stands),
    // then a non-zero `id` stores `*attribute`. Not inlined: hooked.
    __declspec(noinline) static nGZEvent::cEventAttributeMap *__cdecl RegistryFor(uint32_t id,
                                                                                const nGZEvent::cEventAttribute *attribute);
    // 0xcc1070 (cdecl, no arguments): once (its flag), the holder's work (RegisterHeldEvents; the original builds a
    // 0x16-byte holder object as a function-local static, which nothing reads, so ours keeps only the flag), then Reset
    // stored through RegistryFor. Not inlined: hooked.
    __declspec(noinline) static void __cdecl RegisterEvents();
    // 0xcc1160 (the holder's constructor; its object unread): the generic controller's events (0xb45960), then the six
    // drag events and MouseEvent stored in the mouse registry (0xcc0660). Not inlined: hooked.
    __declspec(noinline) static void RegisterHeldEvents();
    static nGZEvent::cEventAttributeMap *Registry(); // the default record, id 0
    static void ResetRegistryForTest();              // tests only: the flag and the map run again (Mouse's too)
};

class cTSCameraMayaController : public cTSCameraMouseController {
public:
    static constexpr size_t kSize = 0x118;
    static constexpr uint32_t kClassId = 0xaafc73d2; // the factory's class id
    static constexpr int kBehaviorOffset = 0xf4;
    static constexpr int kGenericOffset = 0xfc;
    static constexpr int kMessage2Offset = 0x108;
    static constexpr int kTemplateOffset = 0x10c;

    static constexpr uint32_t kReset = cTSCameraMayaControllerRegistry::kResetId; // frames the viewer's scene
    static constexpr uint32_t kResetKey = 0x46;                                     // 'F'

    cTSCameraMayaController(); // 0xcc12b0 (the most-derived flag on the stack, ret 4): Mouse's constructor, nothing more
    cTSCameraMayaController(const cTSCameraMayaController &) = delete;
    cTSCameraMayaController &operator=(const cTSCameraMayaController &) = delete;
    ~cTSCameraMayaController() override; // 0xcc13d0 (`this` the template): Mouse's destructor

    // 0xcc1b30 (cdecl): a new object, answered as its behaviour face (null when the allocation fails).
    static nGZEvent::cIAbstractBehavior *__cdecl Create();

    // ---- cIAbstractBehavior (+0xf4) ----
    bool OnQuery(uint32_t type, uint32_t arg1, void *data) override;     // 0xcc1bf0: Reset and the zoom (the body's comment)
    uint32_t GetEventCount() override;                                    // 0xcc1d70
    nGZEvent::cAttributeIDRange GetEventIds() override;                   // 0xcc14c0
    // The face's other slots stay the template's, as in Mouse: vtordisp thunks step from the face to the template
    // (`sub ecx, [ecx-4]; mov eax, [ecx-0xf0]; add ecx, [eax+0x10]; add ecx, -0xe0`), onto the bodies Mouse's reach:
    //   slot 3 OnEvent 0xcc1bc4 -> 0xb480c0, slot 5 Notify 0xcc1f16 -> 0xb4ab50, slot 6 Ask 0xcc1b12 -> 0xb47ec0,
    //   slot 8 Connect 0xcc1815 -> 0xb46dd0, slot 9 Disconnect 0xcc182c -> 0xb46f60 (the generic class's hooks),
    //   slots 7 / 10 0xcc1ddb -> 0x377e0, slot 11 IsActive 0xcc1d35 -> 0xa3bdb0 (folded, not hooked).
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t event) override; // 0xcc1740

    // ---- cITSCameraGenericController (+0xfc) ----
    void RegisterBindings(cITSCameraBindingTable *table) override; // 0xcc1870: the Alt drags, the wheel and F

    int32_t mZoomStartX;                   // +0xdc: the pointer at a zoom drag's start
    int32_t mZoomStartY;                   // +0xe0
    nGZCompGeom::Vec3 mZoomSavedEyeOffset; // +0xe4: the eye offset at a zoom drag's start
};

// The RVA hooks' entry points (src/hook/tables/cTSCameraMayaController.cpp). Each takes the `this` the game's thunks
// deliver (the static positions above) and calls the body qualified (inlined).
struct cTSCameraMayaControllerAdapters {
    using Self = cTSCameraMayaController;
    static Self *At(void *face, int offset) { return reinterpret_cast<Self *>(static_cast<uint8_t *>(face) - offset); }
    static Self *FromBehavior(void *face) { return At(face, Self::kBehaviorOffset); }
    static Self *FromGeneric(void *face) { return At(face, Self::kGenericOffset); }

    // The template's slot 0 (+0x10c): the deleting destructor (flag 1: free the 0x118 bytes).
    static void *__fastcall Delete(void *face, void *, uint32_t flags); // 0xcc1480
    // 0xcc1160 (thiscall on the holder object, which it answers untouched).
    static void *__fastcall HolderConstruct(void *holder, void *); // 0xcc1160
    // The behaviour face (+0xf4).
    static bool __fastcall OnQuery(void *face, void *, uint32_t type, uint32_t arg1, void *data); // 0xcc1bf0
    static uint32_t __fastcall GetEventCount(void *face, void *);                               // 0xcc1d70
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(void *face, void *, nGZEvent::cAttributeIDRange *out); // 0xcc14c0
    static nGZEvent::cEventAttribute *__fastcall GetEventAttribute(void *face, void *, nGZEvent::cEventAttribute *out,
                                                                   uint32_t event);             // 0xcc1740
    // The generic face (+0xfc).
    static void __fastcall RegisterBindings(void *face, void *, cITSCameraBindingTable *table); // 0xcc1870
};

// 0xcc12b0's and 0xcc13d0's hooks: our constructor and destructor, named for the linker by /alternatename in
// cTSCameraMayaController.cpp (a wrong decoration fails the link).
extern "C" const uint8_t L261127g_cTSCameraMayaController_Constructor;
extern "C" const uint8_t L261127g_cTSCameraMayaController_Destructor;
inline const void *CameraMayaControllerConstructor() { return &L261127g_cTSCameraMayaController_Constructor; }
inline const void *CameraMayaControllerDestructor() { return &L261127g_cTSCameraMayaController_Destructor; }
