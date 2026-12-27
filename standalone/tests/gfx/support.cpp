#include "tests/gfx/support.h"

#include <cmath>
#include <cstdio>

namespace golden::gfx {

void Near(Test &test, const std::string &what, double actual, double expected, double tolerance)
{
    if (std::fabs(actual - expected) <= tolerance) test.True(what, true);
    else test.Equal(what, std::to_string(actual) + " (not close)", std::to_string(expected));
}

void Near3(Test &test, const std::string &what, const float *actual, float x, float y, float z, double tolerance)
{
    Near(test, what + " x", actual[0], x, tolerance);
    Near(test, what + " y", actual[1], y, tolerance);
    Near(test, what + " z", actual[2], z, tolerance);
}

std::string Hex8(uint32_t value)
{
    char text[9];
    std::snprintf(text, sizeof(text), "%08x", static_cast<unsigned>(value));
    return text;
}

Canvas::Canvas(uint32_t width, uint32_t height, uint32_t format, uint32_t bits) : mBuffer(new cGZBuffer)
{
    mBuffer->AddRef();
    mBuffer->Init(width, height, format, bits);
    mBuffer->Fill(0, nullptr);
}

Canvas::~Canvas() { mBuffer->Release(); }

std::string Picture(cIGZBuffer *buffer)
{
    std::string text;
    for (uint32_t y = 0; y < buffer->GetHeight(); ++y) {
        if (y != 0) text += '/';
        for (uint32_t x = 0; x < buffer->GetWidth(); ++x) {
            const uint32_t pixel = buffer->GetPixel(x, y);
            text += pixel == 0 ? '.' : pixel < 16 ? "0123456789abcdef"[pixel] : '#';
        }
    }
    return text;
}

} // namespace golden::gfx
