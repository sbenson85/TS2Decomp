#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey

#include <cstdint>

// The pictures of Create-a-Sim overlays (make-up, facial hair, jewelry) the thumbnail service draws and keeps: the
// overlay twin of ui/SkinThumbnail.h. An overlay does not say who it is for; the caller does, by the codes of
// cas/AgeBits.h. RVAs 1.18.0.187.

// 0x74c991 (__cdecl): the id an overlay's picture is kept under: two CRCs of the kind of sim and the texts of the overlay's
// family and hair tone. 0 without either text.
uint64_t __cdecl OverlayThumbnailId(uint32_t age, uint32_t gender, uint32_t species, const char *family,
                                    const char *hairTone);

// 0x74e074 (__cdecl): the context for the picture of a texture or mesh overlay, asked for `iid`. False when there is no
// such overlay.
bool __cdecl CreateOverlayThumbnailContext(const cGZPersistResourceKey *key, uint32_t age, uint32_t gender,
                                           uint32_t species, uint32_t iid, void **out);

// 0x74dfc7 (__cdecl): an overlay's picture, asked for `iid`.
bool __cdecl GetOverlayThumbnail(const cGZPersistResourceKey *key, uint32_t age, uint32_t gender, uint32_t species,
                                 uint32_t iid, void **out);
