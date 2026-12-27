#include "gz/BufferPixelFormat.h"

#include "gz/cIGZBuffer.h"

namespace gzpixel {

// 0x9cd7f0
PixelFormatDesc NativeFormatOf(cIGZBuffer *buffer)
{
    const cGZColorType type = buffer->GetNativeColorType();
    PixelFormatDesc format;
    format.Assign(&type);
    return format;
}

// 0x9cd850
uint32_t ConvertPixel(const PixelFormatConverter &converter, uint32_t pixel)
{
    uint32_t converted = 0;
    for (uint32_t lane = 0; lane < 4; ++lane) converted += converter.mTables[lane][pixel >> (8 * lane) & 0xff];
    return converted;
}

} // namespace gzpixel
