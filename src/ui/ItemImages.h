#pragma once
#include "ui/ThumbnailImages.h"

#include <cstdint>

class cIGZUnknown;
class cIGZWinBitmap;
class cITSLearnedBehavior;
namespace nTSCASCore {
class cITSMeshOverlayEntry;
class cITSSkinEntryBase;
class cITSTextureOverlayEntry;
} // namespace nTSCASCore

// The images of what the pet dialogs show, from the thumbnail service: cIGZBuffers `size` big, or in the service's own
// size when `size` is empty. Each answers whether there is one. RVAs are 1.18.0.187.

// 0x7d6382 (__cdecl): the image of a learned behaviour, a Create-a-Sim overlay (a collar), an object's definition or an
// object, whichever `item` answers to first.
bool __cdecl GetItemImage(cIGZUnknown *item, void **image, const ThumbnailSize *size);

// 0x7d64f8 (__cdecl): the picture shipped with a learned behaviour's object.
bool __cdecl GetBehaviorImage(cITSLearnedBehavior *behavior, void **image, const ThumbnailSize *size);

// 0x7d6563 (__cdecl): an overlay's. The game has one body for texture and mesh overlays.
bool __cdecl GetOverlayImage(nTSCASCore::cITSMeshOverlayEntry *overlay, void **image, const ThumbnailSize *size);

// 0x7d60a0 (__cdecl): an overlay's by its skin entry, on the kind of sim the entry is for.
bool __cdecl GetOverlayEntryImage(nTSCASCore::cITSSkinEntryBase *entry, void **image, const ThumbnailSize *size);

// The size of a control's window, 0 without a control.
ThumbnailSize SizeOfPicture(cIGZWinBitmap *picture);
