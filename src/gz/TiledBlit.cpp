#include "gz/TiledBlit.h"

#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cRZAutoRefCount.h"

#include <algorithm>

namespace {

// The rectangle filled with the colour of one source pixel; a transparent pixel leaves it alone.
bool FillFromPixel(cIGZBuffer *destination, cIGZBuffer *source, uint32_t x, uint32_t y, const cGZRect *rect,
                   const cGZRect *clip)
{
    if (source->IsPixelTransparent(x, y)) return true;
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    source->ConvertNativeValueToRGB(source->GetPixel(x, y), &red, &green, &blue);
    return destination->FillRect(destination->ConvertRGBValueToNative(red, green, blue), rect, clip);
}

// Where the copies lie along one axis.
struct TileSpan {
    int32_t mFirst;      // the start of the first copy, at or before the visible part
    int32_t mBegin, mEnd; // the visible part

    TileSpan(int32_t begin, int32_t end, int32_t offset, int32_t size, int32_t limit)
        : mBegin(std::max(begin, 0)), mEnd(std::min(end, limit))
    {
        int32_t phase = offset % size;
        if (phase > 0) phase -= size;
        if (begin < 0) phase = (phase + begin) % size;
        mFirst = mBegin + phase;
    }

    void Clip(int32_t begin, int32_t end, int32_t size)
    {
        const int32_t hidden = begin - mBegin;
        if (hidden > 0) {
            const int32_t phase = mFirst - mBegin;
            // ORIGINAL-BUG: the first copy should start at `begin` less the part of it that is hidden, but `begin` is
            // added twice: what lies left of (above) the first copy is not drawn (0x92cb99, 0x92cbc1).
            mFirst = begin + begin - (hidden - phase) % size;
            mBegin = begin;
        }
        mEnd = std::min(mEnd, end);
    }

    // Cuts the copy [destinationBegin, destinationEnd) and its source to the visible part.
    void Trim(int32_t &destinationBegin, int32_t &destinationEnd, int32_t &sourceBegin, int32_t &sourceEnd) const
    {
        if (destinationBegin < mBegin) {
            sourceBegin += mBegin - destinationBegin;
            destinationBegin = mBegin;
        }
        if (destinationEnd > mEnd) {
            sourceEnd -= destinationEnd - mEnd;
            destinationEnd = mEnd;
        }
    }
};

cGZRect Moved(const cGZRect &rect, int32_t dx, int32_t dy)
{
    return {rect.left + dx, rect.top + dy, rect.right + dx, rect.bottom + dy};
}

bool HasArea(const cGZRect &rect)
{
    return rect.left < rect.right && rect.top < rect.bottom;
}

} // namespace

bool __cdecl TileBlit(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *sourceRect,
                      const cGZRect *destinationRect, int32_t offsetX, int32_t offsetY, const cGZRect *clip)
{
    const int32_t width = sourceRect->right - sourceRect->left;
    const int32_t height = sourceRect->bottom - sourceRect->top;
    if (width == 1 && height == 1) {
        const cGZRect *const bounds = source->GetBoundsPtr();
        const bool inside = sourceRect->left >= bounds->left && sourceRect->top >= bounds->top &&
                            sourceRect->left < bounds->right && sourceRect->top < bounds->bottom;
        return inside && FillFromPixel(destination, source, sourceRect->left, sourceRect->top, destinationRect, clip);
    }

    cRZAutoRefCount<cIGZDrawContextAsBuffer> drawBuffer;
    if (destination->QueryInterface(cIGZDrawContextAsBuffer::kIid, drawBuffer.AsPPVoid())) {
        cIGZDrawContext *const context = drawBuffer->GetContext();
        drawBuffer->SetColorFromShader(source);
        context->PushTransform();
        if (clip) context->IntersectClip(clip);
        context->DrawTextureClipped(source, sourceRect, destinationRect, offsetX, offsetY);
        context->PopTransform();
        context->Flush();
        return true;
    }

    const cGZRect bounds = *destination->GetBoundsPtr();
    TileSpan columns(destinationRect->left, destinationRect->right, offsetX, width, bounds.right);
    TileSpan rows(destinationRect->top, destinationRect->bottom, offsetY, height, bounds.bottom);
    if (clip) {
        columns.Clip(clip->left, clip->right, width);
        rows.Clip(clip->top, clip->bottom, height);
    }
    if (rows.mBegin >= rows.mEnd || columns.mBegin >= columns.mEnd) return true;

    int32_t y = rows.mFirst;
    do {
        int32_t x = columns.mFirst;
        do {
            cGZRect from = *sourceRect;
            cGZRect to = {x, y, x + width, y + height};
            columns.Trim(to.left, to.right, from.left, from.right);
            rows.Trim(to.top, to.bottom, from.top, from.bottom);
            destination->Blt(source, &from, &to, nullptr);
            x += width;
        } while (x < columns.mEnd);
        y += height;
    } while (y < rows.mEnd);
    return true;
}

bool __cdecl BlitNinePieces(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *piece,
                            const cGZRect *destinationRect, bool drawMiddle)
{
    const int32_t width = piece->right - piece->left;
    const int32_t height = piece->bottom - piece->top;
    const int32_t x[] = {destinationRect->left, destinationRect->left + width, destinationRect->right - width,
                         destinationRect->right};
    const int32_t y[] = {destinationRect->top, destinationRect->top + height, destinationRect->bottom - height,
                         destinationRect->bottom};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const bool edgeColumn = column != 1;
            const bool edgeRow = row != 1;
            const cGZRect from = Moved(*piece, column * width, row * height);
            const cGZRect to = {x[column], y[row], x[column + 1], y[row + 1]};
            if (edgeColumn && edgeRow) {
                destination->Blt(source, &from, &to, nullptr);
            } else if ((edgeColumn || edgeRow || drawMiddle) && HasArea(to)) {
                TileBlit(destination, source, &from, &to, 0, 0, nullptr);
            }
        }
    }
    return true;
}
