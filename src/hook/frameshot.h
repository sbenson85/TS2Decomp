#pragma once
// Frame capture for scripted runs (the "frameshot <label>" control command, host/control.cpp): the next frame the game
// presents is written to <host directory>ts2frame-<label>.bmp, read from Direct3D inside the process, so it depends on
// neither the window (quiet runs keep it off-screen) nor the desktop or the display (PrintWindow, tools/screenshot.ps1,
// gives solid blue once the display sleeps). A diagnostic: nothing of it runs unless the command is given.
//
// Mechanism (src/hook/frameshot.cpp): the command finds the live IDirect3DDevice9 (framework service 0x85522803, the
// graphic system, iid 0xa55227bb; its current device, slots 21 and 24; that cDeviceDX's slot 48, GetD3DDevice) and
// points slot 17 (Present) of the device's COM vtable at a wrapper. The wrapper, before the real Present, copies back
// buffer 0 (GetBackBuffer; StretchRect to a plain render target first when it is multisampled; GetRenderTargetData into
// a system-memory surface; LockRect), writes the BMP and, once no capture is pending, puts the vtable entry back. No
// game function is touched: cDeviceDX::PresentFrame calls mDevice->Present through the COM vtable, which is d3d9.dll's
// (or the device log's wrapper, TS2HOST_DEVLOG).
//
// The BMP encoder is inline here so the difftest runner checks it without Direct3D (tests/hook_frameshot.cpp).
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Asks for the next presented frame to be written to <directory>ts2frame-<label>.bmp (label: letters, digits, '-', '_'
// and '.' kept, anything else becomes '_'). Logs every step as "control: frameshot <label>: ..."; never throws, and a
// failure is logged and dropped. Call on the game's main thread (the control command does).
void RequestFrameShot(const std::wstring &directory, const char *label);
// The fast-present option for test runs (off by default; docs/coverage.md "Where the time goes"): the "presentevery
// SPEC" control command, and TS2HOST_PRESENT_EVERY=SPEC in the environment (host/control_loadstate.cpp applies it as soon
// as the device exists). SPEC is N (only every Nth IDirect3DDevice9::Present reaches Direct3D) or Nms (at most one
// Present per N milliseconds reaches it); 0 or 1 turns it off. The others return D3D_OK at once. Why: in a windowed run
// each Present that reaches Direct3D 9 waits in d3d9's blit to the window's DWM redirection surface (CSwapChain::
// PresentMain -> DdBltLH -> GetRedirectionSurfaceFromDwm -> dwmapi DwmpDxGetWindowSharedSurface -> WaitForSingleObject),
// about 30 ms in quiet runs, which was ~80% of the main thread's time while loading. A frame capture's Present always
// reaches Direct3D. Returns false, logging why unless `quiet`, when it could not be applied (bad SPEC, no device yet).
bool SetPresentEvery(const char *spec, bool quiet = false);

namespace frameshot {

// The back buffer formats Direct3D 9 allows (D3DFORMAT values).
enum class PixelFormat : uint32_t {
    Unsupported = 0,
    A8R8G8B8 = 21,
    X8R8G8B8 = 22,
    R5G6B5 = 23,
    X1R5G5B5 = 24,
    A1R5G5B5 = 25,
    A2R10G10B10 = 35,
};

inline PixelFormat FromD3DFormat(uint32_t format)
{
    switch (format) {
    case 21: case 22: case 23: case 24: case 25: case 35: return static_cast<PixelFormat>(format);
    default: return PixelFormat::Unsupported;
    }
}

inline const char *FormatName(uint32_t format)
{
    switch (format) {
    case 21: return "A8R8G8B8";
    case 22: return "X8R8G8B8";
    case 23: return "R5G6B5";
    case 24: return "X1R5G5B5";
    case 25: return "A1R5G5B5";
    case 35: return "A2R10G10B10";
    default: return "unsupported";
    }
}

inline uint32_t BytesPerPixel(PixelFormat format)
{
    switch (format) {
    case PixelFormat::R5G6B5: case PixelFormat::X1R5G5B5: case PixelFormat::A1R5G5B5: return 2;
    case PixelFormat::Unsupported: return 0;
    default: return 4;
    }
}

// One source pixel as blue, green, red (the BMP's byte order).
inline void ToBgr(PixelFormat format, const uint8_t *p, uint8_t *bgr)
{
    uint32_t v = 0;
    std::memcpy(&v, p, BytesPerPixel(format));
    auto five = [](uint32_t x) { return static_cast<uint8_t>((x << 3) | (x >> 2)); };
    switch (format) {
    case PixelFormat::A8R8G8B8:
    case PixelFormat::X8R8G8B8:
        bgr[0] = static_cast<uint8_t>(v), bgr[1] = static_cast<uint8_t>(v >> 8), bgr[2] = static_cast<uint8_t>(v >> 16);
        break;
    case PixelFormat::R5G6B5:
        bgr[0] = five(v & 31), bgr[1] = static_cast<uint8_t>((((v >> 5) & 63) << 2) | (((v >> 5) & 63) >> 4)),
        bgr[2] = five((v >> 11) & 31);
        break;
    case PixelFormat::X1R5G5B5:
    case PixelFormat::A1R5G5B5:
        bgr[0] = five(v & 31), bgr[1] = five((v >> 5) & 31), bgr[2] = five((v >> 10) & 31);
        break;
    case PixelFormat::A2R10G10B10:
        bgr[0] = static_cast<uint8_t>((v & 1023) >> 2), bgr[1] = static_cast<uint8_t>(((v >> 10) & 1023) >> 2),
        bgr[2] = static_cast<uint8_t>(((v >> 20) & 1023) >> 2);
        break;
    default:
        bgr[0] = bgr[1] = bgr[2] = 0;
    }
}

// A 24-bit BMP (BITMAPFILEHEADER, BITMAPINFOHEADER, bottom-up rows padded to 4 bytes) of `width` x `height` pixels
// whose top row starts at `pixels`, rows `pitch` bytes apart. False (out untouched) for an unsupported format or an
// empty or oversized image.
inline bool EncodeBmp(const uint8_t *pixels, int32_t pitch, uint32_t width, uint32_t height, PixelFormat format,
                      std::vector<uint8_t> &out)
{
    const uint32_t bpp = BytesPerPixel(format);
    if (!bpp || !pixels || width == 0 || height == 0 || width > 16384 || height > 16384) return false;
    const uint32_t row = (width * 3 + 3) & ~3u;
    const uint32_t imageBytes = row * height, headers = 14 + 40;
    out.assign(headers + imageBytes, 0);
    uint8_t *h = out.data();
    auto put16 = [](uint8_t *at, uint32_t v) { at[0] = static_cast<uint8_t>(v), at[1] = static_cast<uint8_t>(v >> 8); };
    auto put32 = [](uint8_t *at, uint32_t v) {
        for (int i = 0; i < 4; ++i) at[i] = static_cast<uint8_t>(v >> (8 * i));
    };
    h[0] = 'B', h[1] = 'M';
    put32(h + 2, headers + imageBytes); // file size
    put32(h + 10, headers);             // pixel data offset
    put32(h + 14, 40);                  // BITMAPINFOHEADER
    put32(h + 18, width);
    put32(h + 22, height); // positive: bottom-up
    put16(h + 26, 1);      // planes
    put16(h + 28, 24);     // bits per pixel
    put32(h + 30, 0);      // BI_RGB
    put32(h + 34, imageBytes);
    put32(h + 38, 2835), put32(h + 42, 2835); // 72 dpi
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *src = pixels + static_cast<intptr_t>(pitch) * (height - 1 - y);
        uint8_t *dst = out.data() + headers + static_cast<size_t>(row) * y;
        for (uint32_t x = 0; x < width; ++x) ToBgr(format, src + x * bpp, dst + x * 3);
    }
    return true;
}

// SetPresentEvery's SPEC: "N" (every Nth Present) or "Nms" (at most one per N ms), spaces around allowed; 0 and 1 (or
// 0ms) mean off (both outputs 0). False for anything else (the outputs untouched).
inline bool ParsePresentSpec(const char *text, unsigned *every, uint32_t *intervalMs)
{
    if (!text) return false;
    while (*text == ' ') ++text;
    if (*text < '0' || *text > '9') return false;
    uint64_t n = 0;
    for (; *text >= '0' && *text <= '9'; ++text) {
        n = n * 10 + static_cast<uint64_t>(*text - '0');
        if (n > 0xffffffffull) return false;
    }
    const bool ms = text[0] == 'm' && text[1] == 's';
    if (ms) text += 2;
    while (*text == ' ') ++text;
    if (*text) return false;
    *every = !ms && n > 1 ? static_cast<unsigned>(n) : 0;
    *intervalMs = ms ? static_cast<uint32_t>(n) : 0;
    return true;
}

// Which Presents reach Direct3D (frameshot.cpp's Present wrapper asks Pass for each, under its lock).
struct PresentGate {
    unsigned every = 0;      // > 1: every Nth Present passes
    uint32_t intervalMs = 0; // > 0: a Present passes when this long has gone since the last that passed
    unsigned count = 0;      // Presents counted by `every` (captures aren't)
    uint64_t lastMs = 0;     // when the last Present passed
    bool passedAny = false;

    bool Active() const { return every > 1 || intervalMs > 0; }
    // `capture`: this Present carries a frame capture (always passes). `nowMs`: a millisecond clock.
    bool Pass(bool capture, uint64_t nowMs)
    {
        bool pass = true;
        if (capture) pass = true;
        else if (every > 1) pass = ++count % every == 0;
        else if (intervalMs > 0) pass = !passedAny || nowMs - lastMs >= intervalMs;
        if (pass) lastMs = nowMs, passedAny = true;
        return pass;
    }
};

// The file name's label part: letters, digits, '-', '_' and '.' kept, anything else '_' (at most 100 characters).
inline std::string SafeLabel(const char *label)
{
    std::string out;
    for (const char *p = label; p && *p && out.size() < 100; ++p) {
        const char c = *p;
        const bool keep = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                          c == '_' || c == '.';
        out += keep ? c : '_';
    }
    if (out.empty()) out = "frame";
    return out;
}

} // namespace frameshot
