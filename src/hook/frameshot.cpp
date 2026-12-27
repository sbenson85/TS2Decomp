// Frame capture (src/hook/frameshot.h): the "frameshot <label>" control command's Direct3D side. Every step logs a
// "control: frameshot <label>: ..." line, so a run's log says how far a capture got:
//   requested ... device <d3d device> (cDeviceDX <device>, device <i> of <n>)   the live device was found
//   Present slot patched (vtable <v>, Present <original> -> ours)              or "already patched" for a second request
//   back buffer <format> <w>x<h> (multisample <type>)                             inside the next Present
//   <w>x<h> written (<file>, <bytes> bytes)                                       the BMP is on disk
//   failed: <step> hr=0x...                                                       any failure: dropped, the game continues
//   Present slot restored                                                         no capture pending, fast present off
// The same wrapper carries the fast-present option (SetPresentEvery, frameshot.h): while it is on, the slot stays
// patched and the Presents frameshot::PresentGate holds back return D3D_OK without reaching Direct3D.
#include "hook/frameshot.h"

#include "game/game.h"
#include "hook/log.h"
#include "rz/Singleton_20ddfb.h" // RZFramework: the framework (game global 0x10c9378)

#define NOMINMAX
#include <windows.h>
#include <d3d9.h>

#include <deque>
#include <mutex>

namespace {

// The graphic system (gz/cGraphicSystemDX.h): framework service 0x85522803 asked for its cIGraphicSystemDX face (iid
// 0xa55227bb, counted); slot 21 GetCurrentDevice, 23 GetDeviceCount, 24 GetDevice (unchecked, not counted). The
// device (gz/cDeviceDX.h): slot 48 GetD3DDevice (mDevice, +0x38, not counted). Raw slots, so the same code reaches the
// game's own objects on reference runs (TS2HOST_NOHOOKS).
constexpr uint32_t kGraphicSystemId = 0x85522803, kGraphicSystemIid = 0xa55227bb;
constexpr int kFrameworkSlotGetSystemService = 5;
constexpr int kSystemSlotGetCurrentDevice = 21, kSystemSlotGetDeviceCount = 23, kSystemSlotGetDevice = 24;
constexpr int kDeviceSlotGetD3DDevice = 48;
constexpr int kUnknownSlotRelease = 2;
constexpr int kD3DDeviceSlotPresent = 17; // IDirect3DDevice9::Present

using PresentFn = HRESULT(STDMETHODCALLTYPE *)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);

struct Request {
    std::string label;
    std::wstring path;
};

std::mutex gLock;
std::deque<Request> gPending; // one capture per Present, oldest first
void **gPatchedSlot = nullptr; // the vtable entry we point at PresentHook, while patched
PresentFn gOriginalPresent = nullptr;
// The fast-present option (frameshot.h, SetPresentEvery; off by default): which Presents reach Direct3D.
frameshot::PresentGate gGate;

template <typename Fn> Fn Slot(void *object, int slot)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot]);
}

// The live IDirect3DDevice9, or null with *why saying what was missing. SEH-guarded: a half-built framework at start-up
// must not take the game down.
IDirect3DDevice9 *FindDevice(const char *label, const char **why)
{
    *why = nullptr;
    void *system = nullptr;
    IDirect3DDevice9 *d3d = nullptr;
    __try {
        cIGZFrameWork *framework = RZFramework();
        if (!framework) {
            *why = "no framework yet";
            return nullptr;
        }
        auto get = Slot<bool(__thiscall *)(void *, uint32_t, uint32_t, void **)>(framework, kFrameworkSlotGetSystemService);
        if (!get(framework, kGraphicSystemId, kGraphicSystemIid, &system) || !system) {
            *why = "no graphic system service (0x85522803)";
            return nullptr;
        }
        const int32_t current = Slot<int32_t(__thiscall *)(void *)>(system, kSystemSlotGetCurrentDevice)(system);
        const uint32_t count = Slot<uint32_t(__thiscall *)(void *)>(system, kSystemSlotGetDeviceCount)(system);
        if (current < 0 || static_cast<uint32_t>(current) >= count) {
            *why = "no current device";
        } else {
            void *device = Slot<void *(__thiscall *)(void *, uint32_t)>(system, kSystemSlotGetDevice)(system, current);
            d3d = device ? Slot<IDirect3DDevice9 *(__thiscall *)(void *)>(device, kDeviceSlotGetD3DDevice)(device) : nullptr;
            if (!d3d) *why = "the current device has no Direct3D device (lost or not created)";
            else Log("control: frameshot %s: device %p (cDeviceDX %p, device %d of %u)", label, static_cast<void *>(d3d), device, current, count);
        }
        Slot<uint32_t(__thiscall *)(void *)>(system, kUnknownSlotRelease)(system);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *why = "exception while looking for the device";
        return nullptr;
    }
    return d3d;
}

// Writes one vtable entry (d3d9.dll's read-only data, or the device log wrapper's). Executable as well as writable
// meanwhile, in case the page also holds code; the old protection comes back after.
bool WriteSlot(void **slot, void *value)
{
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void *), PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchangePointer(slot, value);
    VirtualProtect(slot, sizeof(void *), old, &old);
    return true;
}

template <typename T> void SafeRelease(T *&p)
{
    if (p) p->Release();
    p = nullptr;
}

// Copies back buffer 0 and writes the BMP. Logs its outcome; never throws.
void Capture(IDirect3DDevice9 *device, const Request &request)
{
    const char *label = request.label.c_str();
    IDirect3DSurface9 *back = nullptr, *resolved = nullptr, *system = nullptr;
    HRESULT hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
    D3DSURFACE_DESC desc{};
    const char *step = "GetBackBuffer";
    if (SUCCEEDED(hr)) step = "GetDesc", hr = back->GetDesc(&desc);
    if (SUCCEEDED(hr)) {
        Log("control: frameshot %s: back buffer %s (%u) %ux%u (multisample %u)", label, frameshot::FormatName(desc.Format),
            static_cast<unsigned>(desc.Format), desc.Width, desc.Height, static_cast<unsigned>(desc.MultiSampleType));
        if (frameshot::FromD3DFormat(desc.Format) == frameshot::PixelFormat::Unsupported) {
            Log("control: frameshot %s: failed: back buffer format %u not supported", label, static_cast<unsigned>(desc.Format));
            SafeRelease(back);
            return;
        }
    }
    IDirect3DSurface9 *source = back;
    if (SUCCEEDED(hr) && desc.MultiSampleType != D3DMULTISAMPLE_NONE) {
        // GetRenderTargetData can't read a multisampled surface: resolve into a plain render target first.
        step = "CreateRenderTarget";
        hr = device->CreateRenderTarget(desc.Width, desc.Height, desc.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &resolved, nullptr);
        if (SUCCEEDED(hr)) step = "StretchRect", hr = device->StretchRect(back, nullptr, resolved, nullptr, D3DTEXF_NONE);
        source = resolved;
    }
    if (SUCCEEDED(hr)) {
        step = "CreateOffscreenPlainSurface";
        hr = device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &system, nullptr);
    }
    if (SUCCEEDED(hr)) step = "GetRenderTargetData", hr = device->GetRenderTargetData(source, system);
    D3DLOCKED_RECT locked{};
    if (SUCCEEDED(hr)) step = "LockRect", hr = system->LockRect(&locked, nullptr, D3DLOCK_READONLY);
    if (SUCCEEDED(hr)) {
        std::vector<uint8_t> bmp;
        const bool encoded = frameshot::EncodeBmp(static_cast<const uint8_t *>(locked.pBits), locked.Pitch, desc.Width, desc.Height,
                                                  frameshot::FromD3DFormat(desc.Format), bmp);
        system->UnlockRect();
        if (!encoded) {
            Log("control: frameshot %s: failed: could not encode %ux%u", label, desc.Width, desc.Height);
        } else {
            HANDLE file = CreateFileW(request.path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            DWORD written = 0;
            const bool ok = file != INVALID_HANDLE_VALUE && WriteFile(file, bmp.data(), static_cast<DWORD>(bmp.size()), &written, nullptr) &&
                            written == bmp.size();
            const DWORD error = ok ? 0 : GetLastError();
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
            if (ok) Log("control: frameshot %s: %ux%u written (%ls, %lu bytes)", label, desc.Width, desc.Height, request.path.c_str(), written);
            else Log("control: frameshot %s: failed: writing %ls (error %lu)", label, request.path.c_str(), error);
        }
    } else {
        Log("control: frameshot %s: failed: %s hr=0x%08lx", label, step, static_cast<unsigned long>(hr));
    }
    SafeRelease(system);
    SafeRelease(resolved);
    SafeRelease(back);
}

// Capture under SEH (a function of its own: __try can't share a frame with objects that unwind).
void CaptureGuarded(IDirect3DDevice9 *device, const Request &request)
{
    __try {
        Capture(device, request);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log("control: frameshot %s: failed: exception 0x%08lx during the capture", request.label.c_str(), GetExceptionCode());
    }
}

HRESULT STDMETHODCALLTYPE PresentHook(IDirect3DDevice9 *device, const RECT *source, const RECT *dest, HWND window, const RGNDATA *dirty)
{
    PresentFn original;
    Request request;
    bool have = false;
    {
        std::lock_guard<std::mutex> guard(gLock);
        original = gOriginalPresent;
        if (!gPending.empty()) {
            request = std::move(gPending.front());
            gPending.pop_front();
            have = true;
        }
    }
    if (have) CaptureGuarded(device, request);
    bool skip = false;
    {
        std::lock_guard<std::mutex> guard(gLock);
        if (gGate.Active()) skip = !gGate.Pass(have, GetTickCount64());
        if (gPending.empty() && gPatchedSlot && !gGate.Active()) {
            if (WriteSlot(gPatchedSlot, reinterpret_cast<void *>(gOriginalPresent))) {
                Log("control: frameshot: Present slot restored (vtable %p)", static_cast<void *>(gPatchedSlot - kD3DDeviceSlotPresent));
                gPatchedSlot = nullptr;
            } else {
                Log("control: frameshot: could not restore the Present slot (error %lu); it stays patched", GetLastError());
            }
        }
    }
    if (skip) return D3D_OK;
    return original(device, source, dest, window, dirty);
}

} // namespace

bool SetPresentEvery(const char *spec, bool quiet)
{
    unsigned every = 0;
    uint32_t intervalMs = 0;
    if (!frameshot::ParsePresentSpec(spec, &every, &intervalMs)) {
        Log("control: presentevery: failed: \"%s\" is not N or Nms", spec ? spec : "");
        return false;
    }
    if (every == 0 && intervalMs == 0) { // off: the wrapper puts the slot back at the next Present (none pending)
        std::lock_guard<std::mutex> guard(gLock);
        gGate = frameshot::PresentGate{};
        Log("control: presentevery off: every Present reaches Direct3D");
        return true;
    }
    const char *why = nullptr;
    IDirect3DDevice9 *device = FindDevice("presentevery", &why);
    if (!device) {
        if (!quiet) Log("control: presentevery: failed: %s", why ? why : "no device");
        return false;
    }
    std::lock_guard<std::mutex> guard(gLock);
    void **slot = *reinterpret_cast<void ***>(device) + kD3DDeviceSlotPresent;
    if (gPatchedSlot && gPatchedSlot != slot) {
        Log("control: presentevery: failed: another device's Present slot is still patched");
        return false;
    }
    if (!gPatchedSlot) {
        void *current = *slot;
        if (current == reinterpret_cast<void *>(&PresentHook) || !WriteSlot(slot, reinterpret_cast<void *>(&PresentHook))) {
            Log("control: presentevery: failed: could not patch the Present slot");
            return false;
        }
        gOriginalPresent = reinterpret_cast<PresentFn>(current);
        gPatchedSlot = slot;
    }
    gGate = frameshot::PresentGate{};
    gGate.every = every;
    gGate.intervalMs = intervalMs;
    if (every) Log("control: presentevery %u: only every %uth Present reaches Direct3D from now (frame captures always do)", every, every);
    else Log("control: presentevery %ums: at most one Present per %u ms reaches Direct3D from now (frame captures always do)", intervalMs, intervalMs);
    return true;
}

void RequestFrameShot(const std::wstring &directory, const char *label)
{
    const std::string safe = frameshot::SafeLabel(label);
    Log("control: frameshot %s: requested", safe.c_str());
    const char *why = nullptr;
    IDirect3DDevice9 *device = FindDevice(safe.c_str(), &why);
    if (!device) {
        Log("control: frameshot %s: failed: %s", safe.c_str(), why ? why : "no device");
        return;
    }
    std::wstring path = directory + L"ts2frame-" + std::wstring(safe.begin(), safe.end()) + L".bmp";
    std::lock_guard<std::mutex> guard(gLock);
    void **vtable = *reinterpret_cast<void ***>(device);
    void **slot = vtable + kD3DDeviceSlotPresent;
    if (gPatchedSlot && gPatchedSlot != slot) {
        // A new device with another vtable (a different d3d9 build or wrapper): unusual; keep it simple and refuse.
        Log("control: frameshot %s: failed: another device's Present slot is still patched", safe.c_str());
        return;
    }
    if (!gPatchedSlot) {
        void *current = *slot;
        if (current == reinterpret_cast<void *>(&PresentHook)) {
            Log("control: frameshot %s: failed: Present slot already ours but not tracked", safe.c_str());
            return;
        }
        gOriginalPresent = reinterpret_cast<PresentFn>(current);
        if (!WriteSlot(slot, reinterpret_cast<void *>(&PresentHook))) {
            Log("control: frameshot %s: failed: VirtualProtect on the vtable %p (error %lu)", safe.c_str(), static_cast<void *>(vtable), GetLastError());
            return;
        }
        gPatchedSlot = slot;
        Log("control: frameshot %s: Present slot patched (vtable %p, Present %p -> ours)", safe.c_str(), static_cast<void *>(vtable), current);
    } else {
        Log("control: frameshot %s: Present slot already patched (vtable %p)", safe.c_str(), static_cast<void *>(vtable));
    }
    gPending.push_back({safe, std::move(path)});
    Log("control: frameshot %s: pending (%u queued); the next Present writes %ls", safe.c_str(), static_cast<unsigned>(gPending.size()),
        gPending.back().path.c_str());
}
