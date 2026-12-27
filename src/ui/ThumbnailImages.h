#pragma once
#include <cstdint>

class cITSObject;
class cITSObjectSelector;

// The images of the pick lists' cells, from the thumbnail service. RVAs are 1.18.0.187.

struct ThumbnailSize {
    int32_t width;
    int32_t height;
};

// 0x7d6200 (__cdecl): the image of an object, a cIGZBuffer: the one in the object's own package, else one of the object
// as it is, `drawnAnew` or from the service's cache. In the service's own size when `size` is empty. False without the
// service.
bool __cdecl GetObjectImage(cITSObject *item, void **image, const ThumbnailSize *size, bool drawnAnew);

// 0x7d6319 (__cdecl): the image of an object's or a person's definition.
bool __cdecl GetSelectorImage(cITSObjectSelector *selector, void **image, const ThumbnailSize *size);
