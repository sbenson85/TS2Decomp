#pragma once
// A buffer's pixels as another format's, one at a time (RVAs are 1.18.0.187).
#include "gz/PixelFormatConverter.h"

#include <cstdint>

class cIGZBuffer;

namespace gzpixel {

// 32 bits, alpha in the top byte.
inline constexpr PixelFormatDesc kArgb8888{32, {0xff000000, 0x00ff0000, 0x0000ff00, 0x000000ff}};

// 0x9cd7f0 (thiscall on the result, ret 4: a constructor): the format of the buffer's pixels.
PixelFormatDesc NativeFormatOf(cIGZBuffer *buffer);

// 0x9cd850 (thiscall on the converter, ret 4): one pixel converted.
uint32_t ConvertPixel(const PixelFormatConverter &converter, uint32_t pixel);

} // namespace gzpixel
