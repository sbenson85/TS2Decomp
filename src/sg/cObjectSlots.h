#pragma once
// nTSSG::cObject's own bodies, lane 261125l (cObject G3): two of its primary virtuals and the small cIObject slots
// (layout and member names: sg/cObject.h, cObjectMembers). The class itself is not declared yet (lane G5), so the
// bodies are written here as the hooks' entry points, each taking `this` as the game hands it: the object for the
// primary slots, the object + 0x144 for the cIObject slots (the derived classes' thunks bring it there). Hooked at
// their RVAs (src/hook/tables/cObjectSlots.cpp).
//
// The owner (+0x88) is the simulator object the scene-graph object shows (ifaces::cTSObject): its attributes 0x6c-0x6e
// place the object (hundredths of a unit), 0x6f turns it (degrees about z), 0x47 is cached at +0xf0.
#include "sg/cObject.h"

#include <cstdint>

namespace nTSSG {

struct cObjectSlotBodies {
    // ---- the primary table (`this` = the object) ----
    // 0x258690: the local translation plus the owner's attributes 0x6c / 0x6d / 0x6e (signed, times 0.01f); nothing
    // without an owner.
    static void __fastcall ApplyTranslationAttributes(void *object, void *);
    // 0x258770: the local rotation turned about z by the owner's attribute 0x6f (signed degrees); nothing without an
    // owner.
    static void __fastcall ApplyRotationAttribute(void *object, void *);

    // ---- cIObject slots (`this` = the object + 0x144) ----
    static void __fastcall ResetOptions(void *face, void *);                        // 77  0x25d680
    static void __fastcall ZeroLastDetailFrame(void *face, void *);                         // 90  0x25c4e0
    static void __fastcall CallPrimary9(void *face, void *, const float *position, const uint32_t *facingNotch); // 92 0x266b30
    static int32_t __fastcall LoadAttribute47(void *face, void *);                  // 95  0x269cc0
    static void __fastcall SetOption(void *face, void *, uint32_t index, uint8_t on); // 96  0x266ae0
    static void __fastcall ResetState(void *face, void *, bool flagBit0);           // 97  0x265930
    static void __fastcall SetUnidentified117(void *face, void *, uint8_t value);           // 107 0x265970
    static uint16_t __fastcall GetHolderId(void *face, void *);                      // 108 0x25cc40
    static void __fastcall SetHolderId(void *face, void *, uint32_t value);          // 109 0x266790
    static void __fastcall ClearHolderId(void *face, void *);                        // 110 0x25a020
    static uint8_t __fastcall IsOutside(void *face, void *);                        // 112 0x25dcd0
    static uint8_t __fastcall GetOutsideSupport(void *face, void *);                        // 113 0x25dce0
    static void __fastcall SetAllOptionsShown(void *face, void *, uint8_t value);            // 116 0x265670
    static void __fastcall InvalidateLastDetailFrame(void *face, void *);                   // 117 0x264850
    static ifaces::cTSObject *__fastcall GetOwner(void *face, void *);              // 120 0x2675e0
    static float __fastcall GetWorldHeading(void *face, void *);                      // 121 0x25cc50
    static bool __fastcall HasName(void *face, void *);                             // 123 0x25dd10
    static const char *__fastcall GetName(void *face, void *);                      // 124 0x264910
    static bool __fastcall GetFlagBit0(void *face, void *);                         // 127 0x25d900
    static bool __fastcall TestOption(void *face, void *, uint32_t index);          // 128 0x26b160
    static cIShadow *__fastcall GetShadow(void *face, void *);                      // 129 0x266bc0
    static bool __fastcall IsShadowEnabled(void *face, void *);                     // 130 0x25d4a0
    static uint8_t __fastcall GetAllOptionsShown(void *face, void *);                        // 131 0x25d910
    static bool __fastcall HasHolderId(void *face, void *);                          // 132 0x25dab0
};

} // namespace nTSSG
