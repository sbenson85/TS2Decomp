#pragma once

#include <cstdint>

#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

// An image resource the legacy controls load (resource type 0x856ddbac): counted; slots 9 and 10 give its size.
class cIGZLegacyImage : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    virtual int32_t GetWidth() = 0;                  // 9
    virtual int32_t GetHeight() = 0;                 // 10
    virtual void GetImageRect(int32_t *outRect) = 0; // 11: fills four words (left, top, right, bottom)
    virtual const int32_t *GetRect() = 0;            // 12: the image's own rectangle (four words)
};

// The resource manager's image resource (interface 0x06f1568e): slot 3 gives the counted image.
class cIGZLegacyImageResource : public cIGZUnknown {
public:
    virtual cIGZLegacyImage *GetImage() = 0; // 3
};
