// cGZWinFileBrowser's own pictures: the icons of its lists and the images of its buttons, drawn line by line for when the
// game's data has none.
#include "gz/cGZWinFileBrowser.h"

#include "gz/GZBufferShapes.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h" // GetGraphicSystem, ColorFormatBits
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"

#include <span>

namespace {

constexpr uint32_t kDisplayFormat = 3; // the buffer picks the display's 16-bit format

// What a buffer is locked for.
constexpr uint32_t kLockFill = 0x8001;
constexpr uint32_t kLockLines = 0x8004;
constexpr uint32_t kLockCopy = 0x8010;
constexpr uint32_t kLockEllipse = 0x8100;
constexpr uint32_t kLockPixels = 0x8200;

// A buffer locked for as long as it is drawn on. Nothing is drawn when the lock fails.
class BufferLock {
public:
    BufferLock(cIGZBuffer *buffer, uint32_t flags) : mBuffer(buffer), mFlags(flags), mLocked(buffer->Lock(flags)) {}
    ~BufferLock()
    {
        if (mLocked) mBuffer->Unlock(mFlags);
    }
    BufferLock(const BufferLock &) = delete;
    BufferLock &operator=(const BufferLock &) = delete;
    explicit operator bool() const { return mLocked; }

private:
    cIGZBuffer *mBuffer;
    uint32_t mFlags;
    bool mLocked;
};

struct Rgb {
    uint8_t red, green, blue;
};

// ---- the icons of the lists ----

enum Ink : uint8_t {
    kTransparent,
    kBlack,
    kFolderYellow,
    kPaperShade,
    kPaperEdge,
    kCaseEdge,
    kCase,
    kWhite,
    kBaseInkCount,
    // The inks below are looked up where a line uses them.
    kCaseSide = kBaseInkCount,
    kCaseHighlight,
    kCaseShade,
    kLightOn,
    kLightOff,
    kDriveLightOn,
    kCable,
};
constexpr Rgb kInkColors[] = {
    {255, 0, 255},   {0, 0, 0},       {255, 248, 144}, {191, 184, 191}, {127, 120, 127}, {112, 112, 112},
    {175, 176, 175}, {255, 255, 255}, {144, 144, 144}, {208, 208, 208}, {175, 175, 175}, {0, 200, 0},
    {0, 120, 0},     {0, 248, 0},     {255, 255, 0},
};
constexpr Rgb kDiscGray = {191, 191, 191};

struct Line {
    int8_t x0, y0, x1, y1; // both ends are drawn
    Ink ink;
};

constexpr Line kFolderLines[] = {
    {1, 4, 15, 4, kBlack},         {1, 5, 1, 14, kBlack}, {2, 14, 15, 14, kBlack}, {15, 5, 15, 13, kBlack},
    {3, 3, 8, 3, kFolderYellow}, // the tab
    {3, 2, 8, 2, kBlack},          {2, 3, 2, 4, kBlack},  {9, 3, 9, 4, kBlack},
};
constexpr Line kUpArrowLines[] = {
    {6, 6, 6, 12, kBlack}, {7, 12, 12, 12, kBlack}, {5, 7, 7, 7, kBlack}, {4, 8, 8, 8, kBlack},
};
constexpr Line kFileLines[] = {
    {3, 16, 15, 16, kBlack},      {15, 15, 15, 4, kBlack},      {12, 4, 14, 4, kBlack},
    {4, 15, 14, 15, kPaperShade}, {14, 14, 14, 5, kPaperShade}, {12, 2, 12, 3, kPaperShade},
    {3, 2, 3, 15, kPaperEdge},    {3, 1, 11, 1, kPaperEdge},    {12, 1, 14, 3, kPaperEdge}, // the turned corner
};
constexpr Line kHardDriveLines[] = {
    {2, 12, 14, 12, kBlack},    {15, 11, 15, 11, kBlack},   {16, 10, 16, 5, kBlack},      {3, 4, 15, 4, kCaseEdge},
    {15, 5, 15, 10, kCaseEdge}, {2, 11, 14, 11, kCaseEdge}, {1, 6, 1, 11, kCaseEdge},     {2, 5, 2, 5, kCaseEdge},
    {3, 9, 12, 9, kCaseEdge},   {2, 6, 13, 6, kWhite},      {3, 10, 12, 10, kWhite},      {14, 6, 14, 10, kCaseSide},
    {2, 7, 2, 10, kCaseHighlight}, {11, 7, 11, 7, kLightOn}, {12, 7, 12, 7, kLightOff},
};
// The hard drive two rows higher (its right edge one row longer), on a network cable.
constexpr Line kNetworkDriveLines[] = {
    {2, 10, 14, 10, kBlack},   {15, 9, 15, 9, kBlack},   {16, 9, 16, 3, kBlack},        {3, 2, 15, 2, kCaseEdge},
    {15, 3, 15, 8, kCaseEdge}, {2, 9, 14, 9, kCaseEdge}, {1, 4, 1, 9, kCaseEdge},       {2, 3, 2, 3, kCaseEdge},
    {3, 7, 12, 7, kCaseEdge},  {2, 4, 13, 4, kWhite},    {3, 8, 12, 8, kWhite},         {14, 4, 14, 8, kCaseSide},
    {2, 5, 2, 8, kCaseHighlight}, {11, 5, 11, 5, kLightOn}, {12, 5, 12, 5, kLightOff},
    {8, 10, 9, 10, kBlack},      {9, 11, 9, 11, kBlack},      {1, 13, 6, 13, kBlack}, // the cable
    {11, 13, 16, 13, kBlack},    {7, 14, 9, 14, kBlack},      {10, 12, 10, 14, kBlack},
    {8, 11, 8, 11, kPaperShade}, {1, 12, 6, 12, kPaperShade}, {11, 12, 16, 12, kPaperShade},
    {7, 12, 8, 12, kLightOff},   {9, 12, 9, 13, kLightOff},   {7, 13, 7, 13, kCable},
};
// The flat drive that the removable drive's disk and the CD drive's disc are drawn over.
constexpr Line kFlatDriveLines[] = {
    {2, 15, 14, 15, kBlack},     {15, 14, 15, 14, kBlack},    {16, 13, 16, 10, kBlack},   {2, 9, 15, 9, kCaseEdge},
    {15, 10, 15, 13, kCaseEdge}, {2, 14, 14, 14, kCaseEdge},  {1, 10, 1, 14, kCaseEdge},  {3, 12, 12, 12, kCaseEdge},
    {3, 10, 13, 10, kWhite},     {2, 10, 2, 13, kWhite},      {5, 13, 12, 13, kWhite},    {14, 10, 14, 13, kCaseSide},
    {3, 11, 12, 11, kCaseShade}, {13, 11, 13, 13, kCaseShade}, {3, 13, 3, 13, kDriveLightOn}, {4, 13, 4, 13, kLightOff},
};
constexpr Line kDiskLines[] = {
    {9, 2, 9, 8, kCaseEdge},     {10, 1, 15, 1, kCaseEdge},  {16, 2, 16, 8, kBlack},      {10, 9, 15, 9, kBlack},
    {10, 6, 15, 6, kCase},       {10, 7, 10, 8, kCase},      {15, 7, 15, 8, kCase},       {11, 7, 14, 7, kPaperEdge},
    {11, 7, 14, 7, kPaperEdge},  {11, 8, 11, 8, kPaperEdge}, {14, 8, 14, 8, kPaperEdge},  {12, 8, 12, 8, kBlack},
    {15, 4, 15, 4, kBlack},
};
constexpr Line kDiscHoleLines[] = {
    {10, 7, 10, 7, kTransparent}, {9, 7, 9, 7, kBlack}, {10, 6, 10, 6, kBlack}, {11, 7, 11, 7, kBlack}, {10, 8, 10, 8, kBlack},
};

// Draws the icons in the native colours of the window's display.
class IconPainter {
public:
    IconPainter(cGZWin &window, cIGZBuffer *buffer) : mWindow(window), mBuffer(buffer)
    {
        for (uint32_t ink = 0; ink < kBaseInkCount; ++ink) mBaseColors[ink] = Convert(kInkColors[ink]);
    }
    void Clear(const cGZRect *area)
    {
        if (BufferLock lock{mBuffer, kLockFill}) mBuffer->Fill(mBaseColors[kTransparent], area);
        mBuffer->SetTransparency(mBaseColors[kTransparent]);
    }
    void Fill(Ink ink, const cGZRect &area)
    {
        if (BufferLock lock{mBuffer, kLockFill})
            mBuffer->FillCoords(mBaseColors[ink], area.left, area.top, area.right, area.bottom, nullptr);
    }
    // The lines of up to two parts of a picture.
    void DrawLines(std::span<const Line> lines, std::span<const Line> more = {})
    {
        if (BufferLock lock{mBuffer, kLockLines}) {
            for (const std::span<const Line> part : {lines, more})
                for (const Line &line : part) mBuffer->DrawLine(line.x0, line.y0, line.x1, line.y1, ColorOf(line.ink), 1);
        }
    }
    void DrawDisc()
    {
        if (BufferLock lock{mBuffer, kLockPixels}) DrawCircle(mBuffer, 4, 1, 16, 13, mBaseColors[kBlack], 1);
        if (BufferLock lock{mBuffer, kLockEllipse}) FillEllipse(mBuffer, 5, 2, 15, 12, Convert(kDiscGray));
    }

private:
    uint32_t Convert(Rgb color) { return mWindow.ConvertRGBToNative(color.red, color.green, color.blue); }
    uint32_t ColorOf(Ink ink) { return ink < kBaseInkCount ? mBaseColors[ink] : Convert(kInkColors[ink]); }

    cGZWin &mWindow;
    cIGZBuffer *mBuffer;
    uint32_t mBaseColors[kBaseInkCount];
};

// ---- the images of the buttons ----

// A strip has a tile for each state of a button, the disabled one first.
constexpr int32_t kTileCount = 4;
constexpr int32_t kTileWidth = 21;
constexpr int32_t kTileHeight = 22;
constexpr int32_t kArrowTileWidth = 16;
constexpr int32_t kArrowTileHeight = 15;

// A button's picture has an outline and a filling.
struct TileLine {
    int8_t x0, y0, x1, y1;
    bool filling;
};
struct TilePicture {
    cGZRect body;
    std::span<const TileLine> lines;
};
constexpr TileLine kUpFolderLines[] = {
    {3, 6, 16, 6},  {3, 6, 3, 16},     {3, 16, 17, 16}, {17, 7, 17, 16},
    {8, 8, 8, 13},  {9, 13, 13, 13},   {7, 9, 9, 9},    {6, 10, 10, 10}, // the arrow
    {5, 5, 9, 5, true}, {4, 5, 4, 6},  {10, 5, 10, 6},  {5, 4, 9, 4},    // the tab
};
constexpr TileLine kNewFolderLines[] = {
    {3, 8, 13, 8},      {3, 9, 3, 16},  {4, 16, 14, 16}, {14, 9, 14, 15},
    {5, 7, 8, 7, true}, {4, 7, 4, 8},   {5, 6, 8, 6},    {9, 7, 9, 8}, // the tab
    {13, 7, 11, 5},     {14, 6, 14, 6}, {14, 4, 14, 4},  {14, 2, 14, 2}, // the sparkle
    {15, 7, 17, 5},     {16, 8, 16, 8}, {18, 8, 18, 8},  {15, 9, 17, 11},
};
constexpr TilePicture kUpFolderTile = {{4, 7, 17, 16}, kUpFolderLines};
constexpr TilePicture kNewFolderTile = {{4, 9, 14, 16}, kNewFolderLines};

void DrawTile(cIGZBuffer *buffer, const TilePicture &picture, int32_t left, uint32_t outline, uint32_t filling)
{
    if (BufferLock lock{buffer, kLockFill}) {
        const cGZRect &body = picture.body;
        buffer->FillCoords(filling, left + body.left, body.top, left + body.right, body.bottom, nullptr);
    }
    if (BufferLock lock{buffer, kLockLines}) {
        for (const TileLine &line : picture.lines)
            buffer->DrawLine(left + line.x0, line.y0, left + line.x1, line.y1, line.filling ? filling : outline, 1);
    }
}

} // namespace

// ---- cGZWinFileBrowser ----------------------------------------------------------------------------------------------

// A new buffer in the display's format: the framework's class, else the graphics system's. False (and null) without one.
bool cGZWinFileBrowser::CreateBuffer(cIGZBuffer **out, int32_t width, int32_t height)
{
    if (!uint8_t(GZCOM()->GetClassObject(kBufferClass, cIGZBuffer::kIid, out))) {
        if (ifaces::cIGZGraphicSystem *graphics = GetGraphicSystem()) graphics->CreateBuffer(out);
    }
    if (!*out) return false;
    if ((*out)->Init(width, height, kDisplayFormat, ColorFormatBits(kDisplayFormat))) return true;
    (*out)->Release();
    *out = nullptr;
    return false;
}

// 0x966e6d
bool cGZWinFileBrowser::CreateListIcon(uint32_t icon)
{
    cIGZBuffer *buffer = nullptr;
    if (!CreateBuffer(&buffer, kListIconWidth, kListIconHeight)) return false;

    const cGZRect area = {0, 0, kListIconWidth, kListIconHeight};
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    if (auto *const strip = controls ? static_cast<cIGZBuffer *>(controls->GetImage(kIconStripImageId)) : nullptr) {
        const int32_t left = int32_t(icon) * kListIconWidth;
        const cGZRect source = {left, 0, left + kListIconWidth, kListIconHeight};
        if (BufferLock lock{buffer, kLockCopy}) buffer->Blt(strip, &source, &area, nullptr);
        buffer->SetTransparency(TransparentColor());
    } else {
        DrawListIcon(icon, buffer, &area);
    }
    SetIcon(icon, buffer);
    buffer->Release();
    return true;
}

// 0x96428b
bool cGZWinFileBrowser::DrawListIcon(uint32_t icon, cIGZBuffer *buffer, const cGZRect *area)
{
    using namespace winfilebrowser;
    if (!buffer) return true;
    IconPainter painter(*this, buffer);
    painter.Clear(area);
    switch (icon) {
    case kUpFolderIcon:
        painter.Fill(kFolderYellow, {1, 4, 16, 15});
        painter.DrawLines(kFolderLines, kUpArrowLines);
        break;
    case kFolderIcon:
        painter.Fill(kFolderYellow, {1, 4, 16, 15});
        painter.DrawLines(kFolderLines);
        break;
    case kFileIcon:
        painter.Fill(kWhite, {4, 2, 14, 15});
        painter.DrawLines(kFileLines);
        break;
    case kHardDriveIcon:
        painter.Fill(kCase, {3, 5, 15, 11});
        painter.DrawLines(kHardDriveLines);
        break;
    case kNetworkDriveIcon:
        painter.Fill(kCase, {3, 3, 15, 9});
        painter.DrawLines(kNetworkDriveLines);
        break;
    case kCdDriveIcon:
        painter.DrawLines(kFlatDriveLines);
        painter.DrawDisc();
        painter.DrawLines(kDiscHoleLines);
        break;
    case kRemovableDriveIcon:
        painter.DrawLines(kFlatDriveLines, kDiskLines);
        break;
    }
    return true;
}

// 0x9639d8
bool cGZWinFileBrowser::CreateButtonStrip(uint32_t button, cIGZBuffer **out)
{
    const cGZRect area = {0, 0, kTileCount * kTileWidth, kTileHeight};
    if (!CreateBuffer(out, area.right, area.bottom)) return false;
    cIGZBuffer *const strip = *out;

    const uint32_t grayOutline = ConvertRGBToNative(125, 125, 125);
    const uint32_t grayFilling = ConvertRGBToNative(170, 170, 170);
    const uint32_t transparent = TransparentColor();
    const uint32_t light = ConvertRGBToNative(255, 255, 255);
    const uint32_t shadow = ConvertRGBToNative(100, 100, 100);
    if (BufferLock lock{strip, kLockFill}) strip->Fill(transparent, &area);
    strip->SetTransparency(transparent);

    // The last tile has a raised edge.
    if (BufferLock lock{strip, kLockLines}) {
        const int32_t left = (kTileCount - 1) * kTileWidth, right = area.right - 1, bottom = area.bottom - 1;
        strip->DrawLine(left, 0, left, bottom - 1, light, 1);
        strip->DrawLine(left + 1, 0, right - 1, 0, light, 1);
        strip->DrawLine(left, bottom, right, bottom, shadow, 1);
        strip->DrawLine(right, 0, right, bottom - 1, shadow, 1);
    }

    if (button != winfilebrowser::kUpFolderButton && button != winfilebrowser::kNewFolderButton) return true;
    const TilePicture &picture = button == winfilebrowser::kUpFolderButton ? kUpFolderTile : kNewFolderTile;
    DrawTile(strip, picture, 0, grayOutline, grayFilling);
    const uint32_t black = ConvertRGBToNative(0, 0, 0);
    const uint32_t yellow = ConvertRGBToNative(255, 248, 144);
    // ORIGINAL-BUG: one tile too many; the last one lies right of the strip, where the buffer draws nothing.
    for (int32_t tile = 1; tile <= kTileCount; ++tile) DrawTile(strip, picture, tile * kTileWidth, black, yellow);
    return true;
}

// 0x963877
bool cGZWinFileBrowser::CreateArrowStrip(cIGZBuffer **out)
{
    const cGZRect area = {0, 0, kTileCount * kArrowTileWidth, kArrowTileHeight};
    if (!CreateBuffer(out, area.right, area.bottom)) return false;
    cIGZBuffer *const strip = *out;

    const uint32_t black = ConvertRGBToNative(0, 0, 0);
    const uint32_t transparent = TransparentColor();
    if (BufferLock lock{strip, kLockFill}) strip->Fill(transparent, &area);
    strip->SetTransparency(transparent);
    for (int32_t tile = 0; tile < kTileCount; ++tile) {
        BufferLock lock(strip, kLockLines);
        if (!lock) continue;
        const int32_t left = tile * kArrowTileWidth + 4;
        for (int32_t row = 0; row < 4; ++row) strip->DrawLine(left + row, 5 + row, left + 7 - row, 5 + row, black, 1);
    }
    return true;
}
