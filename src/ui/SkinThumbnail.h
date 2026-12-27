#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "ui/cITSUIThumbnailFactoryCASContext.h"

#include <cstdint>

class cIGZString;

// The pictures of Create-a-Sim skins (clothes and hair) the thumbnail service draws and keeps: what a picture is of (the
// CAS context) and the id it is kept under. Free functions of the game's that the clothing thumbnails and the Create-a-Sim
// panels share. RVAs 1.18.0.187.

// How a skin is framed (cITSUIThumbnailFactoryCASContext::SetFraming), by the parts it covers.
enum SkinPictureKind : uint32_t {
    kPictureHair = 0,
    kPictureFace = 1,
    kPictureTop = 2,
    kPictureBottom = 3,
    kPictureBody = 4,
    kPicturePet = 0xe,
    // Overlays (ui/OverlayThumbnail.h); caspicture::Framing says what each number shows.
    kPictureOverlay7 = 7,
    kPicturePetOverlay = 0xf,
    kPictureAccessory13 = 0x13,
    kPictureAccessory14 = 0x14,
    kPictureAccessory15 = 0x15,
    kPictureAccessory16 = 0x16,
    kPictureAccessory17 = 0x17,
    kPictureAccessory18 = 0x18,
    kPictureAccessory19 = 0x19,
    kPictureAccessory1A = 0x1a,
};

// 0x74c3f1 (__cdecl): the name of a kind of sim, "adultfemale" or "elderdog"; with `unique`, a new number after it.
// The codes are AgeFlagsToCode's, GenderFlagsToCode's and SpeciesFlagsToCode's (cas/AgeBits.h).
void __cdecl SimKindName(cIGZString *out, uint32_t age, uint32_t gender, uint32_t species, bool unique);

// 0x74c53e and 0x74c609 (__cdecl): the id a skin's picture is kept under: the CRC of the kind of sim and the skin's key
// in the low word, the key's instance in the high one. The second is for a skin with a hair tone, whose text goes into
// the CRC and the species does not; without the text it is 0.
uint64_t __cdecl SkinThumbnailId(uint32_t age, uint32_t gender, uint32_t species, const cGZPersistResourceKey *key);
uint64_t __cdecl TonedSkinThumbnailId(uint32_t age, uint32_t gender, uint32_t species, const cGZPersistResourceKey *key,
                                      const char *hairTone);

// 0x74d599 (__cdecl): the lowest outfit category of a set of them; 0 for none.
uint32_t __cdecl FirstOutfitCategory(uint32_t categories);

// 0x74e4bf (__cdecl): the context for a skin's picture, asked for `iid`. False when there is no such skin.
bool __cdecl CreateSkinThumbnailContext(const cGZPersistResourceKey *key, uint32_t iid, void **out);

// 0x74e41b (__cdecl): a skin's picture, asked for `iid`.
bool __cdecl GetSkinThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out);
