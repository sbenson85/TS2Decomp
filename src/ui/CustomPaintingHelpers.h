#pragma once
#include "gz/cIGZBuffer.h"

#include <cstdint>

class cIGZString;
class cIGZUnknown;

// What the dialogs that make a painting (or a design) from a picture file of the player's use: loading the picture to a
// given size, and saving it as a texture and a material of the lot. RVAs are 1.18.0.187.
namespace custom_painting {

// How a picture is brought to the size of the buffer it goes in. What fits neither way stays in its middle.
enum Fit : uint32_t {
    kFitMayGrow = 0x01,
    kFitMayShrink = 0x02,
    kFitKeepAspect = 0x04,
    kFitCrop = 0x08,      // fills the buffer: what is too much of the picture is left out
    kFitLetterbox = 0x10, // shows the whole picture: the buffer has bars beside it
};

// 0xb70680 (__cdecl): which part of a picture (`source`, at first all of it) goes to which part of a buffer (`target`,
// likewise). Without kFitCrop or kFitLetterbox the picture keeps its size.
void __cdecl FitRects(uint32_t fit, cGZRect *source, cGZRect *target);

// 0xb71620 (__cdecl): draws the picture in the file into `buffer`. False without the file or when it is no picture.
bool __cdecl DrawPictureFile(const cIGZString &path, cIGZBuffer *buffer, uint32_t fit);
// 0xb71740 (__cdecl): the same, on `background`.
bool __cdecl LoadPictureFile(const cIGZString &path, cIGZBuffer *buffer, uint32_t fit, uint32_t background);
// 0xb71870 (__cdecl; 0xb71850 draws it): the whole picture, made smaller if need be, on `background`.
bool __cdecl LoadPictureThumbnail(const cIGZString &path, cIGZBuffer *buffer, uint32_t background);

// 0xc251a0 (__cdecl): the picture as the texture `name` of the package `segment`, for the scene and saved.
bool __cdecl SaveTexture(cIGZBuffer *picture, const cIGZString &name, cIGZUnknown *segment);
// 0xc24f90 (__cdecl): a copy of the material `templateName` that shows the texture `name`, as the material `name` of the
// package `segment`, for the scene and saved.
bool __cdecl SaveMaterial(const cIGZString &templateName, const cIGZString &name, cIGZUnknown *segment);

} // namespace custom_painting
