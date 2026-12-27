#pragma once
class cIGZBuffer;

// Drawing helpers of the UI's pictures, beside those of ui/cTSUIPaintingService.h.
namespace ui_image {

// 0x742865 (__cdecl): every pixel that is not fully transparent becomes the gray of its weighted red, green and blue, its
// alpha kept. False for no image or one that does not lock.
bool __cdecl ConvertToGray(cIGZBuffer *image, float redWeight, float greenWeight, float blueWeight);

} // namespace ui_image
