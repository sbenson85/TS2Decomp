#pragma once
// The ground tools that show a cursor effect on the lot: the base of the tools that lay or place something. RVAs are
// 1.18.0.187.
#include "ts/UserTools.h"

#include <cstddef>
#include <cstdint>

// cTSUserToolGroundCursor (vtable 0xdfe584, 63 slots; 0x68 bytes). Slot 15 stays the root base's pure call: every
// tool that is made has a class id of its own there.
class cTSUserToolGroundCursor : public cTSUserToolGroundBased {
public:
    static constexpr uint32_t kVTable = 0xdfe584;

    cTSUserToolGroundCursor();           // 0x79b883
    ~cTSUserToolGroundCursor() override; // 0x79b8b2 (deleting 0x79b8ee)

    // Stops the cursor effect and lets go of it.
    bool Shutdown() override; // 5: 0x79ba72

    // ---- for the tools ----

    // 0x79ba03 (ret 4): the cursor becomes this effect, started where the old one was.
    void ReplaceCursorEffect(const char *name);
    // 0x79ba55 and 0x79b90d: a hidden cursor's effect is suspended too.
    void ShowCursorEffect();
    void HideCursorEffect();
    // 0x79b92a: true too when there is no effect.
    bool IsCursorEffectHidden();
    // 0x79b948, 0x79b939 (a quaternion) and 0x79ba13 (ret 4)
    void SetCursorEffectPosition(const fx::Vector3 *position);
    void SetCursorEffectRotation(const float *quaternion);
    void SetCursorEffectScale(float scale);
    // 0x79b957 (ret 4): puts it on the ground of the position's level: at a pool's surface or on the ground above for a
    // basement, and on top of a deck's foundation where the nearest grid corner touches one.
    void PlaceCursorEffect(const GroundCursorPos *position);

    cITSVisualEffect *mCursorEffect; // +0x64 (counted)
};
static_assert(offsetof(cTSUserToolGroundCursor, mCursorEffect) == 0x64, "mCursorEffect offset");
static_assert(sizeof(cTSUserToolGroundCursor) == 0x68, "cTSUserToolGroundCursor size");

// Hook entry points.
struct cTSUserToolGroundCursorAdapters {
    using Self = cTSUserToolGroundCursor;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static bool __fastcall Shutdown(Self *self, void *);
};
