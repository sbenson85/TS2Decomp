#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

#include "game/owned.h"

// The day and month names, am / pm and currency symbols shown to the player: the image's strings, not copied into the
// source (the image-free
// programs define them empty, standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const char, d9d538)[];
TS2_OWNED_STATIC(const char, d9d544)[];
TS2_OWNED_STATIC(const char, d9d548)[];
TS2_OWNED_STATIC(const char, d9d54c)[];
TS2_OWNED_STATIC(const char, da30e8)[];
TS2_OWNED_STATIC(const char, da30ec)[];
TS2_OWNED_STATIC(const char, da30f0)[];
TS2_OWNED_STATIC(const char, da30f4)[];
TS2_OWNED_STATIC(const char, da30f8)[];
TS2_OWNED_STATIC(const char, da30fc)[];
TS2_OWNED_STATIC(const char, da3100)[];
TS2_OWNED_STATIC(const char, da3104)[];
TS2_OWNED_STATIC(const char, da3108)[];
TS2_OWNED_STATIC(const char, da310c)[];
TS2_OWNED_STATIC(const char, da3110)[];
TS2_OWNED_STATIC(const char, da3114)[];
TS2_OWNED_STATIC(const char, da31d4)[];
TS2_OWNED_STATIC(const char, db0888)[];
TS2_OWNED_STATIC(const char, df3b38)[];
TS2_OWNED_STATIC(const char, e095ac)[];
TS2_OWNED_STATIC(const char, e095b0)[];
TS2_OWNED_STATIC(const char, e095b4)[];
TS2_OWNED_STATIC(const char, e095b8)[];
TS2_OWNED_STATIC(const char, e095c0)[];
TS2_OWNED_STATIC(const char, e095c4)[];
TS2_OWNED_STATIC(const char, e095c8)[];
TS2_OWNED_STATIC(const char, e095d0)[];
TS2_OWNED_STATIC(const char, e095d8)[];
TS2_OWNED_STATIC(const char, e095e0)[];
TS2_OWNED_STATIC(const char, e095ec)[];
TS2_OWNED_STATIC(const char, e095f8)[];
TS2_OWNED_STATIC(const char, e09600)[];
TS2_OWNED_STATIC(const char, e0960c)[];
TS2_OWNED_STATIC(const char, e09614)[];
TS2_OWNED_STATIC(const char, e09620)[];
TS2_OWNED_STATIC(const char, e09628)[];
TS2_OWNED_STATIC(const char, e09630)[];
TS2_OWNED_STATIC(const char, e09638)[];
TS2_OWNED_STATIC(const char, e09640)[];
TS2_OWNED_STATIC(const char, e09648)[];
TS2_OWNED_STATIC(const char, e09654)[];
TS2_OWNED_STATIC(const char, e0965c)[];
TS2_OWNED_STATIC(const char, e09668)[];
TS2_OWNED_STATIC(const char, e51e74)[];
TS2_OWNED_STATIC(const char, e51e90)[];
TS2_OWNED_STATIC(const char, e9f538)[];
TS2_OWNED_STATIC(const char, e9f59c)[];
TS2_OWNED_STATIC(const char, e9f7fc)[];
TS2_OWNED_STATIC(const char, e9f804)[];
TS2_OWNED_STATIC(const char, e9f80c)[];
TS2_OWNED_STATIC(const char, e9f818)[];
TS2_OWNED_STATIC(const char, e9f820)[];
TS2_OWNED_STATIC(const char, e9f82c)[];
TS2_OWNED_STATIC(const char, e9f834)[];
TS2_OWNED_STATIC(const char, e9f840)[];
TS2_OWNED_STATIC(const char, e9f848)[];
TS2_OWNED_STATIC(const char, e9f854)[];
TS2_OWNED_STATIC(const char, e9f860)[];
TS2_OWNED_STATIC(const char, e9f86c)[];
TS2_OWNED_STATIC(const char, e9f874)[];
TS2_OWNED_STATIC(const char, e9f87c)[];
TS2_OWNED_STATIC(const char, e9f884)[];
TS2_OWNED_STATIC(const char, e9f88c)[];
TS2_OWNED_STATIC(const char, e9f894)[];
TS2_OWNED_STATIC(const char, e9f8a0)[];
TS2_OWNED_STATIC(const char, e9f8a8)[];
TS2_OWNED_STATIC(const char, e9f8b0)[];
TS2_OWNED_STATIC(const char, e9f8b8)[];
TS2_OWNED_STATIC(const char, e9f8c0)[];
TS2_OWNED_STATIC(const char, e9f8d0)[];
TS2_OWNED_STATIC(const char, e9f8dc)[];
TS2_OWNED_STATIC(const char, e9f8ec)[];
TS2_OWNED_STATIC(const char, e9f8fc)[];
TS2_OWNED_STATIC(const char, e9f908)[];
TS2_OWNED_STATIC(const char, e9f910)[];
TS2_OWNED_STATIC(const char, e9f918)[];
TS2_OWNED_STATIC(const char, e9f920)[];
TS2_OWNED_STATIC(const char, e9f92c)[];
TS2_OWNED_STATIC(const char, e9f938)[];
TS2_OWNED_STATIC(const char, e9f940)[];
TS2_OWNED_STATIC(const char, e9f94c)[];
TS2_OWNED_STATIC(const char, e9f954)[];
TS2_OWNED_STATIC(const char, e9f95c)[];
TS2_OWNED_STATIC(const char, e9f968)[];
TS2_OWNED_STATIC(const char, e9f974)[];
TS2_OWNED_STATIC(const char, e9f980)[];
TS2_OWNED_STATIC(const char, e9f98c)[];
TS2_OWNED_STATIC(const char, e9f994)[];
TS2_OWNED_STATIC(const char, e9f9a0)[];
TS2_OWNED_STATIC(const char, e9f9ac)[];
TS2_OWNED_STATIC(const char, e9f9b4)[];
TS2_OWNED_STATIC(const char, e9f9c0)[];
TS2_OWNED_STATIC(const char, e9f9c8)[];
TS2_OWNED_STATIC(const char, e9f9d4)[];
TS2_OWNED_STATIC(const char, e9f9e0)[];
TS2_OWNED_STATIC(const char, e9f9ec)[];
TS2_OWNED_STATIC(const char, e9f9f4)[];
TS2_OWNED_STATIC(const char, e9f9fc)[];
TS2_OWNED_STATIC(const char, e9fa04)[];
TS2_OWNED_STATIC(const char, e9fa0c)[];
TS2_OWNED_STATIC(const char, e9fa14)[];
TS2_OWNED_STATIC(const char, e9fa1c)[];
TS2_OWNED_STATIC(const char, e9fa24)[];
TS2_OWNED_STATIC(const char, e9fa30)[];
TS2_OWNED_STATIC(const char, e9fa3c)[];
TS2_OWNED_STATIC(const char, e9fa48)[];
TS2_OWNED_STATIC(const char, e9fa54)[];
TS2_OWNED_STATIC(const char, e9fa60)[];
TS2_OWNED_STATIC(const char, e9fa6c)[];
TS2_OWNED_STATIC(const char, e9fa78)[];
TS2_OWNED_STATIC(const char, e9fa84)[];
TS2_OWNED_STATIC(const char, e9fa90)[];
TS2_OWNED_STATIC(const char, e9fa9c)[];
TS2_OWNED_STATIC(const char, e9faa8)[];
TS2_OWNED_STATIC(const char, e9fab4)[];
TS2_OWNED_STATIC(const char, e9fac0)[];
TS2_OWNED_STATIC(const char, e9facc)[];
TS2_OWNED_STATIC(const char, e9fad8)[];
TS2_OWNED_STATIC(const char, e9fae4)[];
TS2_OWNED_STATIC(const char, e9faf0)[];
TS2_OWNED_STATIC(const char, e9fafc)[];
TS2_OWNED_STATIC(const char, e9fb08)[];
TS2_OWNED_STATIC(const char, e9fb14)[];
TS2_OWNED_STATIC(const char, e9fb20)[];
TS2_OWNED_STATIC(const char, e9fb28)[];
TS2_OWNED_STATIC(const char, e9fb2c)[];
TS2_OWNED_STATIC(const char, e9fb30)[];
TS2_OWNED_STATIC(const char, e9fb34)[];
TS2_OWNED_STATIC(const char, e9fb38)[];
TS2_OWNED_STATIC(const char, e9fb3c)[];
TS2_OWNED_STATIC(const char, e9fb40)[];
TS2_OWNED_STATIC(const char, e9fb44)[];
TS2_OWNED_STATIC(const char, e9fb48)[];
TS2_OWNED_STATIC(const char, e9fb4c)[];
TS2_OWNED_STATIC(const char, e9fb50)[];
TS2_OWNED_STATIC(const char, e9fb54)[];
TS2_OWNED_STATIC(const char, e9fb58)[];
TS2_OWNED_STATIC(const char, e9fb5c)[];
TS2_OWNED_STATIC(const char, e9fb60)[];
TS2_OWNED_STATIC(const char, e9fb64)[];
TS2_OWNED_STATIC(const char, e9fb68)[];
TS2_OWNED_STATIC(const char, e9fb6c)[];
TS2_OWNED_STATIC(const char, e9fb70)[];
TS2_OWNED_STATIC(const char, e9fb74)[];
TS2_OWNED_STATIC(const char, e9fb78)[];
TS2_OWNED_STATIC(const char, e9fb7c)[];
TS2_OWNED_STATIC(const char, e9fb84)[];
TS2_OWNED_STATIC(const char, e9fb88)[];
TS2_OWNED_STATIC(const char, e9fb8c)[];
TS2_OWNED_STATIC(const char, e9fb90)[];
TS2_OWNED_STATIC(const char, e9fb94)[];
TS2_OWNED_STATIC(const char, e9fb9c)[];
TS2_OWNED_STATIC(const char, e9fba4)[];
TS2_OWNED_STATIC(const char, e9fba8)[];
TS2_OWNED_STATIC(const char, e9fbac)[];
TS2_OWNED_STATIC(const char, e9fbb0)[];
TS2_OWNED_STATIC(const char, e9fbb4)[];
TS2_OWNED_STATIC(const char, e9fbb8)[];
TS2_OWNED_STATIC(const char, e9fbbc)[];
TS2_OWNED_STATIC(const char, e9fbc0)[];
TS2_OWNED_STATIC(const char, e9fbc4)[];
TS2_OWNED_STATIC(const char, e9fbc8)[];
TS2_OWNED_STATIC(const char, e9fbcc)[];
TS2_OWNED_STATIC(const char, e9fbd0)[];
TS2_OWNED_STATIC(const char, e9fbd4)[];
TS2_OWNED_STATIC(const char, e9fbd8)[];
TS2_OWNED_STATIC(const char, e9fbdc)[];
TS2_OWNED_STATIC(const char, e9fbe0)[];
TS2_OWNED_STATIC(const char, e9fbe4)[];
TS2_OWNED_STATIC(const char, e9fbe8)[];
TS2_OWNED_STATIC(const char, e9fbec)[];
TS2_OWNED_STATIC(const char, e9fbf0)[];
TS2_OWNED_STATIC(const char, e9fbf4)[];
TS2_OWNED_STATIC(const char, e9fbf8)[];
TS2_OWNED_STATIC(const char, e9fbfc)[];
TS2_OWNED_STATIC(const char, e9fc00)[];
TS2_OWNED_STATIC(const char, e9fc04)[];
TS2_OWNED_STATIC(const char, e9fc08)[];
TS2_OWNED_STATIC(const char, e9fc0c)[];
TS2_OWNED_STATIC(const char, e9fc10)[];
TS2_OWNED_STATIC(const char, e9fc18)[];
TS2_OWNED_STATIC(const char, e9fc1c)[];
TS2_OWNED_STATIC(const char, e9fc20)[];
TS2_OWNED_STATIC(const char, e9fc24)[];
TS2_OWNED_STATIC(const char, e9fc2c)[];
TS2_OWNED_STATIC(const char, e9fc30)[];
TS2_OWNED_STATIC(const char, e9fc34)[];
TS2_OWNED_STATIC(const char, e9fc38)[];
TS2_OWNED_STATIC(const char, e9fc3c)[];
TS2_OWNED_STATIC(const char, e9fc40)[];
TS2_OWNED_STATIC(const char, e9fc44)[];
TS2_OWNED_STATIC(const char, e9fc48)[];
TS2_OWNED_STATIC(const char, e9fc4c)[];
TS2_OWNED_STATIC(const char, e9fc50)[];
TS2_OWNED_STATIC(const char, e9fc58)[];
TS2_OWNED_STATIC(const char, e9fc60)[];
TS2_OWNED_STATIC(const char, e9fc68)[];
TS2_OWNED_STATIC(const char, e9fc70)[];
TS2_OWNED_STATIC(const char, e9fc78)[];
TS2_OWNED_STATIC(const char, e9fc80)[];
TS2_OWNED_STATIC(const char, e9fc84)[];
TS2_OWNED_STATIC(const char, e9fc8c)[];
TS2_OWNED_STATIC(const char, e9fc94)[];
TS2_OWNED_STATIC(const char, e9fc9c)[];
TS2_OWNED_STATIC(const char, e9fca8)[];
TS2_OWNED_STATIC(const char, e9fcb0)[];
TS2_OWNED_STATIC(const char, e9fcbc)[];
TS2_OWNED_STATIC(const char, e9fcc8)[];
TS2_OWNED_STATIC(const char, e9fcd0)[];
TS2_OWNED_STATIC(const char, e9fcd8)[];
TS2_OWNED_STATIC(const char, e9fce0)[];
TS2_OWNED_STATIC(const char, e9fce4)[];
TS2_OWNED_STATIC(const char, e9fcec)[];
TS2_OWNED_STATIC(const char, e9fcf4)[];
TS2_OWNED_STATIC(const char, e9fcfc)[];
TS2_OWNED_STATIC(const char, e9fd08)[];
TS2_OWNED_STATIC(const char, e9fd10)[];
TS2_OWNED_STATIC(const char, e9fd18)[];
TS2_OWNED_STATIC(const char, e9fd20)[];
TS2_OWNED_STATIC(const char, e9fd28)[];
TS2_OWNED_STATIC(const char, e9fd30)[];
TS2_OWNED_STATIC(const char, e9fd38)[];
TS2_OWNED_STATIC(const char, e9fd40)[];
TS2_OWNED_STATIC(const char, e9fd48)[];
TS2_OWNED_STATIC(const char, e9fd54)[];
TS2_OWNED_STATIC(const char, e9fd5c)[];
TS2_OWNED_STATIC(const char, e9fd68)[];
TS2_OWNED_STATIC(const char, e9fd74)[];
TS2_OWNED_STATIC(const char, e9fd7c)[];
TS2_OWNED_STATIC(const char, e9fd88)[];
TS2_OWNED_STATIC(const char, e9fd90)[];
TS2_OWNED_STATIC(const char, e9fd98)[];
TS2_OWNED_STATIC(const char, e9fda0)[];
TS2_OWNED_STATIC(const char, e9fda8)[];
TS2_OWNED_STATIC(const char, e9fdb4)[];
TS2_OWNED_STATIC(const char, e9fdbc)[];
TS2_OWNED_STATIC(const char, e9fdc8)[];
TS2_OWNED_STATIC(const char, e9fdd4)[];
TS2_OWNED_STATIC(const char, e9fddc)[];
TS2_OWNED_STATIC(const char, e9fde8)[];
TS2_OWNED_STATIC(const char, e9fdf0)[];
TS2_OWNED_STATIC(const char, e9fdf4)[];
TS2_OWNED_STATIC(const char, e9fdfc)[];
TS2_OWNED_STATIC(const char, e9fe04)[];
TS2_OWNED_STATIC(const char, e9fe08)[];
TS2_OWNED_STATIC(const char, e9fe14)[];
TS2_OWNED_STATIC(const char, e9fe1c)[];
TS2_OWNED_STATIC(const char, e9fe28)[];
TS2_OWNED_STATIC(const char, e9fe30)[];
TS2_OWNED_STATIC(const char, e9fe38)[];
TS2_OWNED_STATIC(const char, e9fe40)[];
TS2_OWNED_STATIC(const char, e9fe48)[];
TS2_OWNED_STATIC(const char, e9fe54)[];
TS2_OWNED_STATIC(const char, e9fe5c)[];
TS2_OWNED_STATIC(const char, e9fe68)[];
TS2_OWNED_STATIC(const char, e9fe74)[];
TS2_OWNED_STATIC(const char, e9fe7c)[];
TS2_OWNED_STATIC(const char, e9fe88)[];
TS2_OWNED_STATIC(const char, e9fe94)[];
TS2_OWNED_STATIC(const char, e9fea0)[];
TS2_OWNED_STATIC(const char, e9feac)[];
TS2_OWNED_STATIC(const char, e9feb4)[];
TS2_OWNED_STATIC(const char, e9fec0)[];
TS2_OWNED_STATIC(const char, e9fec8)[];
TS2_OWNED_STATIC(const char, e9fed0)[];
TS2_OWNED_STATIC(const char, e9fed8)[];
TS2_OWNED_STATIC(const char, e9fee4)[];
TS2_OWNED_STATIC(const char, e9fef0)[];
TS2_OWNED_STATIC(const char, e9fef8)[];
TS2_OWNED_STATIC(const char, e9ff00)[];
TS2_OWNED_STATIC(const char, e9ff08)[];
TS2_OWNED_STATIC(const char, e9ff10)[];
TS2_OWNED_STATIC(const char, e9ff14)[];
TS2_OWNED_STATIC(const char, e9ff1c)[];
TS2_OWNED_STATIC(const char, e9ff24)[];
TS2_OWNED_STATIC(const char, e9ff2c)[];
TS2_OWNED_STATIC(const char, e9ff38)[];
TS2_OWNED_STATIC(const char, e9ff40)[];
TS2_OWNED_STATIC(const char, e9ff4c)[];
TS2_OWNED_STATIC(const char, e9ff58)[];
TS2_OWNED_STATIC(const char, e9ff60)[];
TS2_OWNED_STATIC(const char, e9ff68)[];
TS2_OWNED_STATIC(const char, e9ff70)[];
TS2_OWNED_STATIC(const char, e9ff7c)[];
TS2_OWNED_STATIC(const char, e9ff88)[];
TS2_OWNED_STATIC(const char, e9ff90)[];
TS2_OWNED_STATIC(const char, e9ff9c)[];
TS2_OWNED_STATIC(const char, e9ffa8)[];
TS2_OWNED_STATIC(const char, e9ffb8)[];
TS2_OWNED_STATIC(const char, e9ffc4)[];
TS2_OWNED_STATIC(const char, e9ffd0)[];
TS2_OWNED_STATIC(const char, e9ffd8)[];
TS2_OWNED_STATIC(const char, e9ffe0)[];
TS2_OWNED_STATIC(const char, e9ffe8)[];
TS2_OWNED_STATIC(const char, e9fff0)[];
TS2_OWNED_STATIC(const char, e9fff8)[];
TS2_OWNED_STATIC(const char, ea0000)[];
TS2_OWNED_STATIC(const char, ea0008)[];
TS2_OWNED_STATIC(const char, ea0010)[];
TS2_OWNED_STATIC(const char, ea0018)[];
TS2_OWNED_STATIC(const char, ea0020)[];
TS2_OWNED_STATIC(const char, ea0028)[];
TS2_OWNED_STATIC(const char, ea0030)[];
TS2_OWNED_STATIC(const char, ea0038)[];
TS2_OWNED_STATIC(const char, ea0040)[];
TS2_OWNED_STATIC(const char, ea0048)[];
TS2_OWNED_STATIC(const char, ea0050)[];
TS2_OWNED_STATIC(const char, ea0058)[];
TS2_OWNED_STATIC(const char, ea0060)[];
TS2_OWNED_STATIC(const char, ea0068)[];
TS2_OWNED_STATIC(const char, ea0070)[];
TS2_OWNED_STATIC(const char, ea0078)[];
TS2_OWNED_STATIC(const char, ea0080)[];
TS2_OWNED_STATIC(const char, ea0088)[];
TS2_OWNED_STATIC(const char, ea0090)[];
TS2_OWNED_STATIC(const char, ea0098)[];
TS2_OWNED_STATIC(const char, ea00a0)[];
TS2_OWNED_STATIC(const char, ea00a8)[];
TS2_OWNED_STATIC(const char, ea00b0)[];
TS2_OWNED_STATIC(const char, ea00b8)[];
TS2_OWNED_STATIC(const char, ea00c0)[];
TS2_OWNED_STATIC(const char, ea00c8)[];
TS2_OWNED_STATIC(const char, ea00d0)[];
TS2_OWNED_STATIC(const char, ea00d8)[];
TS2_OWNED_STATIC(const char, ea00e0)[];
TS2_OWNED_STATIC(const char, ea00ec)[];
TS2_OWNED_STATIC(const char, ea00f0)[];
TS2_OWNED_STATIC(const char, ea00f4)[];
TS2_OWNED_STATIC(const char, ea00f8)[];
TS2_OWNED_STATIC(const char, ea0100)[];
TS2_OWNED_STATIC(const char, ea0108)[];
TS2_OWNED_STATIC(const char, ea010c)[];
TS2_OWNED_STATIC(const char, ea0110)[];
TS2_OWNED_STATIC(const char, ea0114)[];
TS2_OWNED_STATIC(const char, ea0118)[];
TS2_OWNED_STATIC(const char, ea011c)[];
TS2_OWNED_STATIC(const char, ea0120)[];
TS2_OWNED_STATIC(const char, ea0124)[];
TS2_OWNED_STATIC(const char, ea0128)[];
TS2_OWNED_STATIC(const char, ea012c)[];
TS2_OWNED_STATIC(const char, ea0130)[];
TS2_OWNED_STATIC(const char, ea0134)[];
TS2_OWNED_STATIC(const char, ea0138)[];
TS2_OWNED_STATIC(const char, ea013c)[];
TS2_OWNED_STATIC(const char, ea0140)[];
TS2_OWNED_STATIC(const char, ea0144)[];
TS2_OWNED_STATIC(const char, ea0148)[];
TS2_OWNED_STATIC(const char, ea014c)[];
TS2_OWNED_STATIC(const char, ea0150)[];
TS2_OWNED_STATIC(const char, ea0154)[];
TS2_OWNED_STATIC(const char, ea0158)[];
TS2_OWNED_STATIC(const char, ea015c)[];
TS2_OWNED_STATIC(const char, ea0160)[];
TS2_OWNED_STATIC(const char, ea0164)[];
TS2_OWNED_STATIC(const char, ea0168)[];
TS2_OWNED_STATIC(const char, ea016c)[];
TS2_OWNED_STATIC(const char, ea0170)[];
TS2_OWNED_STATIC(const char, ea0174)[];
TS2_OWNED_STATIC(const char, ea0178)[];
TS2_OWNED_STATIC(const char, ea017c)[];
TS2_OWNED_STATIC(const char, ea0180)[];
TS2_OWNED_STATIC(const char, ea0188)[];
TS2_OWNED_STATIC(const char, ea018c)[];
TS2_OWNED_STATIC(const char, ea0190)[];
TS2_OWNED_STATIC(const char, ea0194)[];
TS2_OWNED_STATIC(const char, ea0198)[];
TS2_OWNED_STATIC(const char, ea01a0)[];
TS2_OWNED_STATIC(const char, ea01a4)[];
TS2_OWNED_STATIC(const char, ea01a8)[];
TS2_OWNED_STATIC(const char, ea01ac)[];
TS2_OWNED_STATIC(const char, ea01b0)[];
TS2_OWNED_STATIC(const char, ea01b4)[];
TS2_OWNED_STATIC(const char, ea01b8)[];
TS2_OWNED_STATIC(const char, ea01bc)[];
TS2_OWNED_STATIC(const char, ea01c4)[];
TS2_OWNED_STATIC(const char, ea020c)[];
TS2_OWNED_STATIC(const char, ea0210)[];

// cIGZLanguageUtility (interface id 0x1054b7d5): the per-language formatting helper (names of days and months, times,
// dates, currency and numbers, case mapping, comparison, code pages). Its only implementer is cRZLanguageUtility; the
// language manager hands it out (slots 38 and 39 of cIGZLanguageManager). Slots 3 to 30; the class adds the deleting
// destructor (31) and the two setters (32, 33).
//
// Language ids are the language manager's (1 US English, 2 UK English, 3 French, 4 German, 5 Italian, 6 Spanish, 7 Dutch,
// 8 Danish, 9 Swedish, 0xa Norwegian, 0xb Finnish, 0xc Hebrew, 0xd Russian, 0xe Portuguese, 0xf Japanese, 0x10 Polish,
// 0x11 Simplified Chinese, 0x12 Traditional Chinese, 0x13 Thai, 0x14 Korean, ... 0x23 Brazilian Portuguese, 0x2a
// Mexican Spanish: the LCIDs of cIGZLanguageManager slot 11). The country (+0xc) is a separate id, 0x36 the United States.
class cIGZLanguageUtility : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x1054b7d5;

    virtual bool Init() = 0;                                                  // slot 3
    virtual bool Shutdown() = 0;                                              // slot 4
    virtual bool GetDayName(uint8_t day, cIGZString *out) = 0;                // slot 5 (1..7, Sunday 7)
    virtual bool GetShortDayName(uint8_t day, cIGZString *out) = 0;           // slot 6
    virtual bool GetMonthName(uint8_t month, cIGZString *out) = 0;            // slot 7 (1..12)
    virtual bool GetShortMonthName(uint8_t month, cIGZString *out) = 0;       // slot 8
    virtual bool FormatTime(int32_t hour, int32_t minute, int32_t second, cIGZString *out) = 0;          // slot 9
    virtual bool FormatDate(uint32_t month, uint32_t day, uint32_t year, cIGZString *out, uint32_t style) = 0; // slot 10
    virtual bool GetCurrencySymbol(cIGZString *out) = 0;                      // slot 11
    virtual bool CurrencySymbolFirst() = 0;                                   // slot 12
    virtual bool CurrencySymbolSpaced() = 0;                                  // slot 13
    virtual bool GetThousandsSeparator(cIGZString *out) = 0;                  // slot 14
    virtual bool GetDecimalSeparator(cIGZString *out) = 0;                    // slot 15
    virtual bool FormatMoney(int64_t value, cIGZString *out, const cIGZString *symbol) = 0;              // slot 16
    virtual bool FormatMoneyFloat(double value, cIGZString *out, const cIGZString *format,
                                  const cIGZString *symbol) = 0;                                          // slot 17
    virtual bool FormatInteger(int64_t value, cIGZString *out) = 0;           // slot 18
    virtual bool FormatFloat(double value, cIGZString *out, const cIGZString *format) = 0;               // slot 19
    virtual void ToLower(const cIGZString *src, cIGZString *dst) = 0;        // slot 20
    virtual void ToUpper(const cIGZString *src, cIGZString *dst) = 0;        // slot 21
    virtual int32_t Compare(const cIGZString *a, const cIGZString *b, bool caseSensitive) = 0;           // slot 22
    virtual uint32_t GetCodePage() = 0;                                       // slot 23
    virtual bool SupportsCodePage(uint32_t codePage) = 0;                     // slot 24
    // 0xc7224e (slot 25 of vtable 0xe9f014, referenced only from it) is true unless the language is 2 (UK English) or
    // 0xf (Japanese); nothing calls it.
    virtual bool UnidentifiedLanguageRule() = 0;                                                  // slot 25 (purpose unknown)
    virtual uint32_t CountryIsNotDefault() = 0;                               // slot 26
    virtual bool FamilyNameFirst() = 0;                                       // slot 27
    virtual void FormatFullName(const cIGZString *given, const cIGZString *family, cIGZString *out) = 0; // slot 28
    virtual bool IsEastAsianLanguage() = 0;                                                  // slot 29: Japanese, Chinese or Korean
    virtual bool TextMayBeMultiByte() = 0;                                                  // slot 30: under the default encoding
};

// cRZLanguageUtility (0x34 bytes): the standalone shape (docs/standalone-shape.md). Game vtable 0xe9f014 (34 slots), one
// face. Built by the language manager's constructor (embedded at +0x34) and its slot 39 (`new`), both through the
// constructor 0xc6ed94, whose hook builds this class.
//
// Slots: QueryInterface 0xc747f9; AddRef the folded 0x148fb0 (`inc [ecx + 4]`); Release 0xc748d9; Init 0xc7347d;
// Shutdown the folded 0x144910 (true); then 0xc70b3b, 0xc6f35f, 0xc724d4, 0xc6fb1f, 0xc74531, 0xc73504, 0xc709ef, 0xc6f11b,
// 0xc7349d, 0xc733c2, 0xc7112f, 0xc73f26, 0xc73a5b, 0xc74318, 0xc73ddf, 0xc6efb6, 0xc6f018, 0xc6eed9, 0xc704ed, 0xc6f16a,
// 0xc7224e, 0xc724ca, 0xc6ee8c, 0xc73e0c, 0xc6f2d3, 0xc6f2f0 (slots 5 to 30); the deleting destructor 0xc6ee49 (destructor
// 0xc6ee0d); SetLanguage the folded 0x14a260 (`[ecx + 8] = arg`); SetCountry the folded 0x149c60 (`[ecx + 0xc] = arg`).
class cRZLanguageUtility : public cIGZLanguageUtility {
public:
    static constexpr uint32_t kVTable = 0xe9f014; // the game's, for tests
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kDefaultLanguage = 1;
    static constexpr uint32_t kDefaultCountry = 0x36;

    // 0xc6ed94: count 0, language 1, country 0x36, the flag clear, the separator text a no-break space.
    cRZLanguageUtility();
    // 0xc6ee0d: the separator text's destructor (the game's cRZString vtable stored back, its text freed).
    virtual ~cRZLanguageUtility(); // slot 31 (deleting 0xc6ee49)
    cRZLanguageUtility(const cRZLanguageUtility &) = delete;
    cRZLanguageUtility &operator=(const cRZLanguageUtility &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZLanguageUtility
    bool Init() override;
    bool Shutdown() override;
    bool GetDayName(uint8_t day, cIGZString *out) override;
    bool GetShortDayName(uint8_t day, cIGZString *out) override;
    bool GetMonthName(uint8_t month, cIGZString *out) override;
    bool GetShortMonthName(uint8_t month, cIGZString *out) override;
    bool FormatTime(int32_t hour, int32_t minute, int32_t second, cIGZString *out) override;
    bool FormatDate(uint32_t month, uint32_t day, uint32_t year, cIGZString *out, uint32_t style) override;
    bool GetCurrencySymbol(cIGZString *out) override;
    bool CurrencySymbolFirst() override;
    bool CurrencySymbolSpaced() override;
    bool GetThousandsSeparator(cIGZString *out) override;
    bool GetDecimalSeparator(cIGZString *out) override;
    bool FormatMoney(int64_t value, cIGZString *out, const cIGZString *symbol) override;
    bool FormatMoneyFloat(double value, cIGZString *out, const cIGZString *format, const cIGZString *symbol) override;
    bool FormatInteger(int64_t value, cIGZString *out) override;
    bool FormatFloat(double value, cIGZString *out, const cIGZString *format) override;
    void ToLower(const cIGZString *src, cIGZString *dst) override;
    void ToUpper(const cIGZString *src, cIGZString *dst) override;
    int32_t Compare(const cIGZString *a, const cIGZString *b, bool caseSensitive) override;
    uint32_t GetCodePage() override;
    bool SupportsCodePage(uint32_t codePage) override;
    bool UnidentifiedLanguageRule() override;
    uint32_t CountryIsNotDefault() override;
    bool FamilyNameFirst() override;
    void FormatFullName(const cIGZString *given, const cIGZString *family, cIGZString *out) override;
    bool IsEastAsianLanguage() override;
    bool TextMayBeMultiByte() override;

    virtual void SetLanguage(uint32_t language); // slot 32
    virtual void SetCountry(uint32_t country);   // slot 33

    // 0xc6f07a (__cdecl): re-encodes a text the tables wrote into the default string encoding. That encoding is UTF-8
    // (RZText::DefaultEncoding), the tables' own, so it returns at once.
    static void __cdecl ToDefaultEncoding(cIGZString *text);

    uint32_t mRefCount;      // +0x04 (cRZUnknown style, not interlocked)
    uint32_t mLanguage;      // +0x08
    uint32_t mCountry;       // +0x0c
    bool mLocalCurrency;     // +0x10 cleared by the constructor, set by no slot: while clear the currency symbol is the dollar
    cRZString mGroupSpace;   // +0x14 the no-break space (U+00A0) some languages group digits with and put after a symbol
};

static_assert(sizeof(cRZLanguageUtility) == cRZLanguageUtility::kSize, "cRZLanguageUtility size");
static_assert(offsetof(cRZLanguageUtility, mRefCount) == 0x04, "cRZLanguageUtility layout");
static_assert(offsetof(cRZLanguageUtility, mLanguage) == 0x08, "cRZLanguageUtility layout");
static_assert(offsetof(cRZLanguageUtility, mCountry) == 0x0c, "cRZLanguageUtility layout");
static_assert(offsetof(cRZLanguageUtility, mLocalCurrency) == 0x10, "cRZLanguageUtility layout");
static_assert(offsetof(cRZLanguageUtility, mGroupSpace) == 0x14, "cRZLanguageUtility layout");

// The constructor hook's entry point. The slots' adapters are gone: only the game's vtable reaches their RVAs.
struct cRZLanguageUtilityAdapters {
    static cRZLanguageUtility *__fastcall Construct(void *memory, void *edx); // 0xc6ed94
};
