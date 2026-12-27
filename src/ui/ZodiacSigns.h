#pragma once
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// The pictures and names of the twelve star signs, for a panel to show. RVAs are 1.18.0.187.
class ZodiacSigns {
public:
    static constexpr int kSigns = 12;

    struct Sign { // 0x24 bytes
        cRZAutoRefCount<cIGZBuffer> mImage;
        cRZString mName;

        Sign() {}  // 0x65c5b4
        ~Sign() {} // 0x65c6ec: the image goes
    };

    ZodiacSigns() {}
    ~ZodiacSigns() {} // 0x65c5cc

    // 0x780348: every sign's picture and name, up to the first whose picture is missing (false).
    bool Load();
    cIGZBuffer *GetImage(int16_t sign); // 0x780297: not counted; null for a number that is no sign
    const cRZString *GetName(int16_t sign); // 0x780328: empty for a number that is no sign

private:
    Sign mSigns[kSigns + 1]; // by number; 0 is the empty one
};
static_assert(sizeof(ZodiacSigns::Sign) == 0x24, "size");
static_assert(sizeof(ZodiacSigns) == 0x1d4, "size");

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp).
struct ZodiacSignsAdapters {
    static ZodiacSigns::Sign *__fastcall ConstructSign(void *memory);                 // 0x65c5b4
    static void __fastcall DestroySign(ZodiacSigns::Sign *sign);                      // 0x65c6ec
    static void __fastcall Destroy(ZodiacSigns *self);                                // 0x65c5cc
    static bool __fastcall Load(ZodiacSigns *self);                                   // 0x780348
    static cIGZBuffer *__fastcall GetImage(ZodiacSigns *self, void *, int16_t sign);  // 0x780297
    static const cRZString *__fastcall GetName(ZodiacSigns *self, void *, int16_t sign); // 0x780328
};
