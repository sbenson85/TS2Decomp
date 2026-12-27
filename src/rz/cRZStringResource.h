#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResource.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cRZStringResource: a string that is also a persist resource (RTTI: cRZString at +0, cGZPersistResource at +0x20),
// 0x3c bytes, no fields of its own. RVAs 1.18.0.187. Lane LS; a real class since lane 261201r.
//
// The game builds it inline in four creators that are not ours (cTSResourceFactoryString::vf8 0x1ebc00,
// cTSResourceFactoryStringDescription::vf8 0x1ebd90, cRZStringResourceFactory::vf9 0x9b6330, cPITextCvt::vf4 0xcad960):
// the two base constructors (ours, hooked), then the game's vtables 0xda6738 (+0, the string face: cRZString's 34 slots
// with this class's 0, 1, 2 and 33) and 0xda67c4 (+0x20, the resource face: cGZPersistResource's 13 with its 0, 1, 2 and
// 12). Our own objects carry our compiler's two tables (a vtable pair each, tests/vt_pairs.cpp); the game's tables'
// slots of this class and their four adjustor thunks are hooked to the adapters below, which run the members qualified.
// No class derives from it (RTTI).
//
// Reference counting is the resource part's (+0x24): the string face's AddRef / Release forward there, and the
// resource's Release (0x9b6260) deletes the object through the resource face's slot 12 (the thunk 0x1eb109 to 0x1eb120).
class cRZStringResource : public cRZString, public cGZPersistResource {
public:
    static constexpr uint32_t kStringVTable = 0xda6738;   // the game's, +0
    static constexpr uint32_t kResourceVTable = 0xda67c4; // the game's, +0x20
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kResourceOffset = 0x20;
    static const void *OwnVTable();         // ours, the string face's
    static const void *OwnResourceVTable(); // ours, the resource face's

    cRZStringResource(); // the creators' inline build (no RVA of its own): the two bases, then the two tables
    ~cRZStringResource() override = default; // slot 33 / resource slot 12: the resource part, then the string
    cRZStringResource(const cRZStringResource &) = delete;
    cRZStringResource &operator=(const cRZStringResource &) = delete;

    // Both faces' cIGZUnknown slots (the resource face's reached through the compiler's adjustor thunks).
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9b63d0 (ret 8)
    uint32_t AddRef() override;                              // slot 1, 0x1eb500: the resource part's AddRef
    uint32_t Release() override;                             // slot 2, 0x1ee2e0: the resource part's Release

    cGZPersistResource *ResourceFace() { return this; }
    static cRZStringResource *FromResource(void *face)
    {
        return static_cast<cRZStringResource *>(static_cast<cGZPersistResource *>(face));
    }
};
static_assert(sizeof(cRZStringResource) == cRZStringResource::kSize);

// The game's table slots (this in ecx: the object for the string face, the +0x20 face for the thunks), hooked at their
// RVAs: each runs the member qualified, never through the object's vtable (the game's, whose slot is this hook).
struct cRZStringResourceAdapters {
    using Self = cRZStringResource;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);           // 0x9b63d0
    static uint32_t __fastcall AddRef(Self *self, void *);                                         // 0x1eb500
    static uint32_t __fastcall Release(Self *self, void *);                                        // 0x1ee2e0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                // 0x1eb120
    static bool __fastcall FaceQueryInterface(void *face, void *, uint32_t riid, void **out);       // 0x1ee218
    static uint32_t __fastcall FaceAddRef(void *face, void *);                                     // 0x1eb508
    static uint32_t __fastcall FaceRelease(void *face, void *);                                    // 0x1ee2e8
    static Self *__fastcall FaceDeletingDestructor(void *face, void *, uint32_t flags);            // 0x1eb109
};

// Our two vtables' addresses as link-time constants (cRZStringResource.cpp, /alternatename to `??_7`).
extern "C" const OwnedVTable ts2_cRZStringResource_vftable;
extern "C" const OwnedVTable ts2_cRZStringResource_resource_vftable;
inline const void *cRZStringResource::OwnVTable() { return &ts2_cRZStringResource_vftable; }
inline const void *cRZStringResource::OwnResourceVTable() { return &ts2_cRZStringResource_resource_vftable; }
