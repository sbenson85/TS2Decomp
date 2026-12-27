#pragma once
#include <cstdint>
#include <string>

#include "game/owned.h"

#include <new>

// g_Framework (0x10c9378) and its second reference (0x10c937c) as owned statics: the image's words in the hooked game,
// owned_statics.cpp's otherwise (the image-free start-up stores the framework there).
TS2_OWNED_STATIC(void *, 10c9378);
TS2_OWNED_STATIC(void *, 10c937c);
// The framework's cIGZFrameWork face (held).
inline void *&GlobalFrameworkFace() { return ts2_rva_10c9378; }
// 0x10c937c: a second held reference to the same framework; set and released beside GlobalFrameworkFace() (0x14470b,
// 0x143782), documented in gz/Framework.h.
inline void *&GlobalFrameworkSecondRef() { return ts2_rva_10c937c; }
inline void *&UnidentifiedFrameworkReference() { return GlobalFrameworkSecondRef(); } // compat alias for standalone/
// nGZCommandParser::cError's 2 KB formatting buffer (lane RU; zeroed .bss in the image, owned_statics.cpp's otherwise).
TS2_OWNED_STATIC(char, 10cb840)[0x800];

// Small framework helpers that many game functions call (RVAs 1.18.0.187). Each is the only
// unverified callee of dozens to hundreds of functions, so they are reimplemented first. Names
// describe what the code does; the original's own names are unknown.

// 0x142080 (__thiscall, ret 4): assignment of an object pointer held in a slot. AddRefs the new
// object (vtable slot 1), stores it, then Releases the old one (slot 2). Returns the slot.
struct RZUnknownSlot {
    void *mObject;
    RZUnknownSlot *Assign(void *object);
};

// 0x1b945c (__thiscall, ret 8): QueryInterface of cRZUnknown-style objects that implement only
// cIGZUnknown (riid 1). A match stores this in *ppv, AddRefs it (slot 1) and returns true;
// anything else returns false and leaves *ppv alone. Shared by about 111 classes (shared_vf_1b945c),
// so it is verified but not hooked.
struct RZUnknownQueryInterface {
    bool QueryInterfaceUnknown(uint32_t riid, void **ppv);
};

// std::string operator= (the library's 0x14205a) over an object that holds the string at +0. Returns this.
struct RZStringSlot {
    std::string mString;
    RZStringSlot *Assign(const std::string &other);
};

// 0x1d099e is nGZCommandParser::cError's constructor (gz/CommandParser.h).

// 0x1be23b is rz::cRZFastFixedAllocator2Common::FreeRing (rz/RZFixedAllocator.h).

// The layout of a reference-counting base inside a hook-shaped class is rz/RZRefCountedLayout.h; cRZWinProc4 (its
// constructor 0xb6d920, destructor 0xb6d930) is rz/cRZWinProc4.h.

// 0x9e8850 (__thiscall): returns the dword 12 bytes before this (a field of an enclosing object,
// read through a secondary base). Not hookable (4 bytes).
struct RZEnclosedFields {
    uint32_t GetDwordMinus12() const;
    // 0x9d9570 (__thiscall): returns the byte 8 bytes before this. Not hookable (4 bytes).
    uint8_t GetByteMinus8() const;
};
