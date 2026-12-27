#pragma once
#include "gz/cRZAutoRefCount.h"

#include <cstdint>

class cIGZBuffer;
class cIGZWinBitmap;
class cITSObject;
class cITSUIThumbnailService;

// The picture of an object in the size of `control`: the one of that instance in the object's own package, else one drawn
// of the object as it is; null when there is neither. A control without an image gets an empty one meanwhile.
// Inline in the game (cTSWinProcInventoryThumbnail::SetObject 0x66d299, cTSWinProcInventoryPopup::OnBeforeShow 0x783ee5).
cRZAutoRefCount<cIGZBuffer> MakeObjectPicture(cITSUIThumbnailService *thumbnails, cIGZWinBitmap *control,
                                              cITSObject *object, uint32_t instance);

// The thumbnail service, null without the UI's services.
cITSUIThumbnailService *GetThumbnailService();
