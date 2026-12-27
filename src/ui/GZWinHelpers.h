#pragma once
#include <cstdint>

class cIGZDrawContext;
class cIGZString;
class cIGZUnknown;
struct cGZRect;

// Free helpers of the GZWin framework (not class members): drawing helpers the controls' Draw slots call (cGZWinText,
// cGZWinListBox, cGZWinGrid, cGZWinTextEdit draw frames; cGZWinGen, cGZWinCombo, cGZWinScrollbar2 draw bevels), and the
// window helpers that change a window's or its children's flags. All cdecl. The draw context is a cIGZDrawContext and
// the windows are cIGZWin (method facts in db/methods/GZWinHelpers.jsonl); tests/gz_win_helpers.cpp checks them against
// the original with the drawfx / winfx recording fakes (docs/ui-testing.md).

// 0x92ef70 (228 bytes): PushState, SetColor(argb), then four FillRects: the top strip {l, t, r, t + w}, the left strip
// {l, t + w, l + w, b - w}, the right strip {r - w, t + w, r, b - w} and the bottom strip {l, b - w, r, b}; PopState
// (a tail call in the original). No clamping: a thickness larger than the rect draws inverted strips.
void __cdecl GZWinDrawFrame(void *context, const int32_t *rect, uint32_t argb, int32_t thickness);

// 0x92ee00 (365 bytes): fills the rect with argb (alpha forced to 0xff), then the top and left one-pixel edges in the
// colour shaded by +56 (raised) or -56, and the bottom and right edges (each one pixel shorter at its start) shaded the
// other way. Only the low byte of `raised` counts.
void __cdecl GZWinDrawBevel(void *context, const int32_t *rect, uint32_t argb, uint32_t raised);

// 0x92f310 (151 bytes): 0xff000000 | each of red, green, blue (low bytes of the arguments) plus delta, clamped to 0..255.
uint32_t __cdecl GZWinShadeColor(uint32_t red, uint32_t green, uint32_t blue, int32_t delta);

// 0x9351b9 (68 bytes): for a non-null window, Hide() with flag 0x20 cleared, then flag 0x20 put back as it was.
void __cdecl GZWinHideQuiet(void *window);
// 0x935329 (70 bytes): the same around SetVisible(1).
void __cdecl GZWinShowQuiet(void *window);

// 0x93509c (54 bytes): FindChildAndSetEnabled(window, ids[i], ids[i] == selected) for each of the `count` ids.
void __cdecl GZWinEnableOnlyFromList(void *window, const uint32_t *ids, uint32_t count, uint32_t selected);
// 0x9350d2 (46 bytes): the same for the ids first .. first + count - 1 (the end is computed once, unsigned: a range that
// wraps past 0xffffffff enables nothing).
void __cdecl GZWinEnableOnlyInRange(void *window, uint32_t first, uint32_t count, uint32_t selected);

// The tooltip request cGZWinBtn::ShowTooltip sends (0x741869 initialises it; 0x2c bytes).
struct GZWinTooltipRequest {
    uint32_t version;   // +0x00 1
    uint32_t flags;     // +0x04
    cIGZString *text;   // +0x08
    int32_t area[4];    // +0x0c anchor rect (screen)
    uint32_t color[3];  // +0x1c {0, 0xffffe0, 0}
    uint32_t id;        // +0x28 written by the receiver

    GZWinTooltipRequest(); // 0x741869
};
static_assert(sizeof(GZWinTooltipRequest) == 0x2c, "GZWinTooltipRequest layout");

// Hook entry point for 0x741869 (__thiscall constructor returning this).
struct GZWinHelpersAdapters {
    static GZWinTooltipRequest *__fastcall ConstructTooltipRequest(GZWinTooltipRequest *self, void *);
};

// 0x92bc90 (212 bytes, cdecl): draws a 1-pixel bevel outline around `rect`: top and left strips in `topLeftColor`,
// bottom and right strips (inset by 1 pixel at the top-left corner) in `bottomRightColor`.
void __cdecl GZWinDrawBevelRect(cIGZDrawContext *context, const cGZRect *rect, uint32_t topLeftColor,
                                uint32_t bottomRightColor);

// 0x92bd70 (1534 bytes, cdecl): 9-slice image draw. `corner` is the top-left cell of a 3x3 grid in `image`; corners are
// drawn unclipped, edges and (when `fillCenter` is true) the center are drawn with SetTextureClip. Queries `image` for
// cIGZBufferShader (0x86d72b57) to tint with its color, or 0xffffffff otherwise.
void __cdecl GZWinDraw9SliceImage(cIGZDrawContext *context, cIGZUnknown *image, const cGZRect *corner,
                                  const cGZRect *dest, bool fillCenter);
