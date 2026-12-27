#include "ui/GZWinHelpers.h"

#include "game/vtable.h"
#include "gz/cGZDrawContext.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZDrawContext.h"

namespace {

void FillStrip(ifaces::cIGZDrawContext *dc, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t strip[4] = {left, top, right, bottom};
    dc->FillRect(strip);
}

} // namespace

void __cdecl GZWinDrawFrame(void *context, const int32_t *rect, uint32_t argb, int32_t thickness)
{
    auto *dc = As<ifaces::cIGZDrawContext>(context);
    dc->PushState();
    dc->SetColor(argb);
    const int32_t left = rect[0], top = rect[1], right = rect[2], bottom = rect[3];
    FillStrip(dc, left, top, right, top + thickness);
    FillStrip(dc, left, top + thickness, left + thickness, bottom - thickness);
    FillStrip(dc, right - thickness, top + thickness, right, bottom - thickness);
    FillStrip(dc, left, bottom - thickness, right, bottom);
    dc->PopState();
}

uint32_t __cdecl GZWinShadeColor(uint32_t red, uint32_t green, uint32_t blue, int32_t delta)
{
    auto shade = [delta](uint32_t channel) -> uint32_t {
        const int32_t value = int32_t(channel & 0xff) + delta;
        return value < 0 ? 0u : value > 0xff ? 0xffu : uint32_t(value);
    };
    return 0xff000000u | shade(red) << 16 | shade(green) << 8 | shade(blue);
}

void __cdecl GZWinDrawBevel(void *context, const int32_t *rect, uint32_t argb, uint32_t raised)
{
    auto *dc = As<ifaces::cIGZDrawContext>(context);
    const uint32_t red = argb >> 16 & 0xff, green = argb >> 8 & 0xff, blue = argb & 0xff;
    const int32_t delta = (raised & 0xff) ? 0x38 : -0x38;
    dc->SetColor(argb | 0xff000000u);
    dc->FillRect(const_cast<int32_t *>(rect));
    const int32_t left = rect[0], top = rect[1], right = rect[2], bottom = rect[3];
    dc->SetColor(GZWinShadeColor(red, green, blue, delta));
    FillStrip(dc, left, top, right, top + 1);
    FillStrip(dc, left, top, left + 1, bottom);
    dc->SetColor(GZWinShadeColor(red, green, blue, -delta));
    FillStrip(dc, left + 1, bottom - 1, right, bottom);
    FillStrip(dc, right - 1, top + 1, right, bottom);
}

void __cdecl GZWinDrawBevelRect(cIGZDrawContext *context, const cGZRect *rect, uint32_t topLeftColor,
                                uint32_t bottomRightColor)
{
    context->SetColor(topLeftColor);
    const cGZRect top = {rect->left, rect->top, rect->right, rect->top + 1};
    context->FillRect(&top);
    const cGZRect left = {rect->left, rect->top, rect->left + 1, rect->bottom};
    context->FillRect(&left);

    context->SetColor(bottomRightColor);
    const cGZRect bottom = {rect->left + 1, rect->bottom - 1, rect->right, rect->bottom};
    context->FillRect(&bottom);
    const cGZRect right = {rect->right - 1, rect->top + 1, rect->right, rect->bottom};
    context->FillRect(&right);
}

void __cdecl GZWinDraw9SliceImage(cIGZDrawContext *context, cIGZUnknown *image, const cGZRect *corner,
                                  const cGZRect *dest, bool fillCenter)
{
    const int32_t cellW = corner->right - corner->left;
    const int32_t cellH = corner->bottom - corner->top;

    context->PushState();

    cIGZBufferShader *shader = nullptr;
    void *shaderRaw = nullptr;
    if (image->QueryInterface(cIGZBufferShader::kIid, &shaderRaw)) {
        shader = static_cast<cIGZBufferShader *>(shaderRaw);
        uint8_t r = 0, g = 0, b = 0, a = 0;
        if (shader->GetColor(&r, &g, &b, &a)) {
            const uint32_t argb = (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
            context->SetColor(argb);
        } else {
            context->SetColor(0xffffffffu);
        }
    } else {
        context->SetColor(0xffffffffu);
    }

    auto drawCorner = [&](const cGZRect &src, const cGZRect &dst) {
        context->SetTexture(image, static_cast<float>(dst.left - src.left), static_cast<float>(dst.top - src.top),
                            1.0f, 1.0f);
        context->FillRect(&dst);
    };

    auto drawTiled = [&](const cGZRect &src, const cGZRect &dst) {
        context->SetTexture(image, static_cast<float>(dst.left), static_cast<float>(dst.top), 1.0f, 1.0f);
        context->SetTextureClip(&src);
        context->FillRect(&dst);
        context->ClearTextureClip();
    };

    // Top row: top-left corner, top-center edge, top-right corner.
    cGZRect src = *corner;
    cGZRect dst = {dest->left, dest->top, dest->left + cellW, dest->top + cellH};
    drawCorner(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->left + cellW;
    dst.right = dest->right - cellW;
    if (dst.left < dst.right) drawTiled(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->right - cellW;
    dst.right = dest->right;
    drawCorner(src, dst);

    // Middle row: mid-left edge, optional center, mid-right edge.
    src = {corner->left, corner->top + cellH, corner->right, corner->bottom + cellH};
    dst.top = dest->top + cellH;
    dst.bottom = dest->bottom - cellH;

    dst.left = dest->left;
    dst.right = dest->left + cellW;
    if (dst.top < dst.bottom) drawTiled(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->left + cellW;
    dst.right = dest->right - cellW;
    if (fillCenter && dst.left < dst.right && dst.top < dst.bottom) drawTiled(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->right - cellW;
    dst.right = dest->right;
    if (dst.top < dst.bottom) drawTiled(src, dst);

    // Bottom row: bottom-left corner, bottom-center edge, bottom-right corner.
    src = {corner->left, corner->top + 2 * cellH, corner->right, corner->bottom + 2 * cellH};
    dst.top = dest->bottom - cellH;
    dst.bottom = dest->bottom;

    dst.left = dest->left;
    dst.right = dest->left + cellW;
    drawCorner(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->left + cellW;
    dst.right = dest->right - cellW;
    if (dst.left < dst.right) drawTiled(src, dst);

    src.left += cellW;
    src.right += cellW;
    dst.left = dest->right - cellW;
    dst.right = dest->right;
    drawCorner(src, dst);

    context->ClearTexture();
    context->PopState();
    if (shader) shader->Release();
}
