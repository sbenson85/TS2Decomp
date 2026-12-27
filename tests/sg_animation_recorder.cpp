// nTSSG::cAnimationRecorder (lane 261128c; docs/subsystems/animation/recorder.md): every hooked body against the
// original's, in random sequences on one object per seed and side.
//
// Each seed builds the recorder (the constructor 0x37adb0 in GameNew memory, or the factory Create 0x37b670), AddRefs
// it, then runs 8-47 operations, each followed by a dump of every member (counted pointers and handles by name, strings
// and vectors by their parts, the rest as words): QueryInterface 0x37e320, AddRef/Release 0x37e620, plants of the state
// Start (R3) would leave (the flags, frame size and format, rate, fixed step, handles, the request's ready/failed bytes,
// the audio buffer's level), CaptureFrame 0x37e380, AddAudio 0x37b6e0, Pause 0x37e280, Resume 0x37e640, Stop 0x37e6b0,
// DoMessage 0x37b5c0 through the message face, the getters, AviErrorToStatus 0x37e880, FlushAudio 0x37e8b0,
// EnsureCaptureTexture 0x37b3d0 (the slot bodies through the object's vtable, which is ours on our side). It ends in one of four ways inside a shape::DeleteRecorder: the
// last Release, the deleting destructor (flags 1), flags 0 then a free, or the destructor then a free.
//
// Around it, both sides alike:
// - the AVIFIL32 / MSVFW32 imports through impfx (recfx::AddVfw: results drawn: S_OK, the no-compressor codes, other
//   failures; ICSeqCompressFrame's null);
// - the recorder's stopwatch (recfx::StopwatchStands; Elapsed answers a time that makes the frame due one before, at or
//   after the next frame, so each comparison of CaptureFrame's sees its equality, or the last millisecond before a
//   frame far ahead, so the division by 1000 is seen at its edge);
// - GetCachedStateService (the scene system: SetFixedStep and the game clock, a cICustomAnimTimer2 fake), the device
//   and its colour formats, FindClosestColorFormat, AdjustTextureSize (the fitted size one under, at or over the
//   capture size), the director's class factory (the texture), the readback's ReadFrame / ReadYuv / ReleaseAll / Release;
// - GameNew / GameDelete (and our nothrow operator new for Create) as malloc with a fill / free.
//
// Narrowings (what the game never does or the original does not determine; docs/lane/test.md):
// - DoMessage's QueryInterface for the standard message face always answers (the framework's graphics messages are
//   standard messages); the original reads through the result unchecked too.
// - The audio level (+0x10c) stays below 0x800: AddAudio only ever leaves it below (bytes < 0x800 - level), and the
//   original copies past the buffer otherwise. mChannels (+0x60) is at least 1 (Start sets 1 or 2; 0 divides by zero).
// - The colour-format range's cursor is never null and Clone never answers null (the device enum's ranges); the
//   director always makes the texture (the class is registered by the graphics system).
// - The readback (+0x7c) is present whenever CaptureFrame gets past the request checks (Start fails without it).
// - Frame buffer bytes outside the 16-aligned region the frame occupies are not compared (the alignment pad depends
//   on where each side's allocator put the vector); the region's offset of every pointer passed is compared.
// - The freed blocks' contents are not compared (notes/decisions.md 2026-11-22), and only the object's delete has its
//   size compared (the vectors' and list's sized/unsized delete is the STL's, library code).
// - Throws (out of memory in the vectors) cannot run in the harness.
//
// Start 0x37b8d0 (lane 261128f) runs as one more operation in the same sequences, over a fresh, started, planted or
// stopped recorder, and CollectCodec 0x37b880 under it (ForEachKey's callback); ParseCodecSettings 0x37dcc0 also on
// its own (AnimationRecorderParseCodecSettings: random lists against a random state block). Start's world, both sides
// alike: the option strings (GetAppOptionText), VideoCapture.ini (cRZIniFile's Construct, GetString, ForEachKey,
// Destruct: each key's value drawn from lists at each parse's edges, or absent), the string conversions, the path
// checks (PathExists true for 0-3 names, or always: the 999999 bound), EnsureDirectory, PathDelete, the device's
// settings / readiness / back buffer and its size (around the size table's entries), the settings service and its
// property set, the real readback (Begin and Release stood in), the reflector, the capture queue and its request, the
// no-codec message box and message (the toolbar, the table texts, RZMemory::Malloc, the standard message, the
// server), and the AVI / VfW imports of Start (recfx::AddStartVfw). The original side's record must show each of
// Start's paths (kPathMarks) five times or more. Narrowings for Start:
// - The settings service is absent only when there is no device: with a device the original reads the quality
//   through it unchecked (ORIGINAL-BUG in src) and the game always has it.
// - RZMemory::Malloc never answers null for the message (the original uses the result unchecked).
// - PathExists is sampled at its edges (0-3 names taken, or all of them) rather than every count.
// - PreferredCodec's value is never shorter than 3 characters (the original copies 4 bytes of it).
#include "sg_recorder_fixture.h"

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "impfx.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "game/game.h"
#include "gz/GraphicModeSearch.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "rz/PathFileOps.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SgSystemService.h"
#include "sg/TextureDescription.h"
#include "sg/cAnimationRecorder.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cImageReadback.h"
#include "ts/cTSString.h"

#include <climits>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace recfx;
using nTSSG::cAnimationRecorder;
using nTSSG::cIAnimationRecorder;

constexpr uint32_t kSize = cAnimationRecorder::kSize;
constexpr uint32_t kGameVTable = 0xdbbee8, kGameFaceVTable = 0xdbbf28;

// ---- allocators: malloc with a fill, free ----
uint8_t gFill;
void *__cdecl GameNew(size_t size)
{
    void *const p = std::malloc(size ? size : 1);
    std::memset(p, gFill, size);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { std::free(p); }
void *__cdecl OursNothrowNew(size_t size, const std::nothrow_t &) noexcept { return GameNew(size); }

// ---- the fakes' vtables ----
void *gServiceVT[70], *gQueueVT[16], *gReflectorVT[8], *gTextureVT[32], *gReadbackVT[4], *gDeviceVT[40], *gEnumVT[12],
    *gIterVT[8], *gDirectorVT[8], *gFormatVT[4], *gMessageVT[24], *gSurfaceVT[24], *gFrameworkVT[8], *gManagerVT[8],
    *gSettingsVT[16], *gToolbarVT[90], *gStdMsgVT[8], *gServerVT[8];
Fake gService, gDevice, gEnum, gDirector, gMessage, gSurface, gTarget, gFramework, gManager, gSettings, gToolbar,
    gServer;
difftest::Context *gCtx; // the side's context (the image's tables and vtables)

// ---- Start's world (R3): what each call Start makes answers, set by the Start operation ----
bool gNoDevice;          // GetCurrentDeviceCached answers null
uint32_t gSettingsMode;  // 0 the settings service there; 1 no framework; 2 the framework without the service
uint32_t gPathTrue;      // PathExists answers true for this many calls
bool gPathAlways;        // ... or for every call (the 999999 bound)
uint32_t gPathCalls;

// The scene system's slots (sg/cAnimationRecorder.h, cITSSGSystemRecorderView): 18 SetFixedStep, 52 GetAnimTimer.
void __fastcall ServiceSetFixedStep(Fake *self, void *, uint32_t step) { Note("%s.SetFixedStep %u", self->name, step); }

// The game clock (cCustomAnimTimer2 in the game): every slot of cICustomAnimTimer2 and its bases; the recorder uses
// GetTicks, IsRunning, Reset, Start (through the virtual base) and SetOverrideTime.
class FakeClock final : public nTSSG::cICustomAnimTimer2 {
public:
    bool QueryInterface(uint32_t riid, void **) override
    {
        Note("clock.QueryInterface %08x", riid);
        return false;
    }
    uint32_t AddRef() override
    {
        Note("clock.AddRef");
        return 1;
    }
    uint32_t Release() override
    {
        Note("clock.Release");
        return 1;
    }
    void Start() override { Note("clock.Start"); }
    void Stop() override { Note("clock.Stop"); }
    void Reset(int32_t ticks) override { Note("clock.Reset %d", ticks); }
    void SetRate(float) override { Note("clock.SetRate"); }
    int32_t Update() override
    {
        Note("clock.Update");
        return 0;
    }
    void AddListener(void *) override { Note("clock.AddListener"); }
    void RemoveListenerAt(int32_t) override { Note("clock.RemoveListenerAt"); }
    void AddCallback(void *) override { Note("clock.AddCallback"); }
    void RemoveCallbackAt(int32_t) override { Note("clock.RemoveCallbackAt"); }
    bool IsRunning() override
    {
        const bool running = Draw(3) != 0;
        Note("clock.IsRunning -> %d", int(running));
        return running;
    }
    float GetRate() override
    {
        Note("clock.GetRate");
        return 1.0f;
    }
    int32_t GetTicks() override
    {
        const int32_t ticks = int32_t(1000 + Draw(100000));
        Note("clock.GetTicks -> %d", ticks);
        return ticks;
    }
    uint32_t GetTime() override
    {
        Note("clock.GetTime");
        return 0;
    }
    void *GetListener(int32_t) override
    {
        Note("clock.GetListener");
        return nullptr;
    }
    int32_t FindListener(void *) override
    {
        Note("clock.FindListener");
        return -1;
    }
    int32_t ListenerCount() override
    {
        Note("clock.ListenerCount");
        return 0;
    }
    void *GetCallback(uint32_t) override
    {
        Note("clock.GetCallback");
        return nullptr;
    }
    int32_t FindCallback(void *) override
    {
        Note("clock.FindCallback");
        return -1;
    }
    uint32_t CallbackCount() override
    {
        Note("clock.CallbackCount");
        return 0;
    }
    void SetMaxStep(int32_t) override { Note("clock.SetMaxStep"); }
    void SetMaxDelta(int32_t) override { Note("clock.SetMaxDelta"); }
    void SetClamp(uint8_t) override { Note("clock.SetClamp"); }
    void SetOverrideTime(uint32_t time) override { Note("clock.SetOverrideTime %u", time); }
    int32_t GetTotal() override
    {
        Note("clock.GetTotal");
        return 0;
    }
    int32_t GetCarry() override
    {
        Note("clock.GetCarry");
        return 0;
    }
    int32_t GetMaxStep() override
    {
        Note("clock.GetMaxStep");
        return 0;
    }
    int32_t GetMaxDelta() override
    {
        Note("clock.GetMaxDelta");
        return 0;
    }
};
FakeClock gClock;

nTSSG::cICustomAnimTimer2 *__fastcall ServiceGetAnimTimer(Fake *self, void *)
{
    Note("%s.GetAnimTimer", self->name);
    return &gClock;
}
void *__cdecl StandService()
{
    Note("GetCachedStateService");
    return &gService;
}

// The capture queue (cICaptureQueue): 10 RemoveRequest.
uint32_t __fastcall QueueRemoveRequest(Fake *self, void *, void *request)
{
    Note("%s.RemoveRequest %s", self->name, N(request));
    return 1;
}
// The device-event reflector (nGZEvent::cIGZEventReflector): 4 Reset.
void __fastcall ReflectorReset(Fake *self, void *) { Note("%s.Reset", self->name); }

// The capture texture (nGZGraphic4::cITexture): 3 ReleaseResource, 6 IsCreated, 23 CreateRenderTarget.
void __fastcall TextureReleaseResource(Fake *self, void *) { Note("%s.ReleaseResource", self->name); }
uint32_t __fastcall TextureIsCreated(Fake *self, void *)
{
    Note("%s.IsCreated -> %u", self->name, self->created);
    return self->created;
}
uint32_t __fastcall TextureCreateRenderTarget(Fake *self, void *, void *device, uint32_t width, uint32_t height,
                                              void *format, uint32_t levels)
{
    const uint32_t made = Draw(4) != 0;
    if (made) self->created = 1;
    Note("%s.CreateRenderTarget %s %u x %u %s levels %u -> %u", self->name, N(device), width, height, N(format), levels,
         made);
    return made;
}

// The device (cIDeviceDX): 16 GetDeviceEnumConst. Its enum (cIDeviceEnum): 9 GetColorFormatsForDisplay, a range of new
// iterators (counted once each, as the enum's own copy hands them over).
void *__fastcall DeviceGetEnum(Fake *self, void *)
{
    Note("%s.GetDeviceEnumConst", self->name);
    return &gEnum;
}
uint32_t *__fastcall EnumColorFormats(Fake *self, void *, uint32_t *range, uint32_t usage, uint32_t iid)
{
    for (int i = 0; i < 3; ++i) {
        Fake *const it = NewFake(gIterVT, "it");
        it->refs = 1;
        range[i] = uint32_t(uintptr_t(it));
    }
    Note("%s.GetColorFormatsForDisplay usage %u iid %u -> %s %s %s", self->name, usage, iid, NW(range[0]), NW(range[1]),
         NW(range[2]));
    return range;
}
// cIPixelFormatIterator 3 Clone: a new iterator (count 0).
Fake *__fastcall IterClone(Fake *self, void *)
{
    Fake *const copy = NewFake(gIterVT, "it");
    Note("%s.Clone -> %s", self->name, copy->name);
    return copy;
}
nGZGraphic4::cIDeviceDX *__cdecl StandDevice()
{
    Note("GetCurrentDeviceCached%s", gNoDevice ? " -> null" : "");
    return gNoDevice ? nullptr : reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice);
}
// The device's slots Start calls (gz/cDeviceDX.h): 33 GetSettings (cDeviceSettings by value through the hidden pointer,
// 0x2c bytes; the multisample type at +0x20 none or 2 samples), 35 IsDeviceReady, 39 GetBackBuffer (the surface).
void *__fastcall DeviceGetSettings(Fake *self, void *, uint8_t *out)
{
    for (uint32_t at = 0; at < 0x2c; at += 4) Put(out, at, 0x5a5a0000u | Draw(0x10000));
    static constexpr uint32_t kSamples[] = {0, 0, 2};
    Put(out, 0x20, kSamples[Draw(3)]);
    Note("%s.GetSettings multisample %u", self->name, Word(out, 0x20));
    return out;
}
uint32_t __fastcall DeviceIsReady(Fake *self, void *)
{
    const uint32_t ready = Draw(6) != 0;
    Note("%s.IsDeviceReady -> %u", self->name, ready);
    return ready;
}
void *__fastcall DeviceGetBackBuffer(Fake *self, void *, uint32_t chain)
{
    Note("%s.GetBackBuffer %u", self->name, chain);
    return &gSurface;
}
// The back buffer (cISurface 20 GetWidth, 21 GetHeight): a size of the size table (0xdbbde0) one under, at or over, or
// anything small.
uint32_t SurfaceSize(Fake *self, uint32_t which)
{
    const uint32_t *const sizes = gCtx->image.At<uint32_t>(0xdbbde0);
    uint32_t v;
    if (Draw(4) == 0) {
        v = 1 + Draw(64);
    } else {
        static constexpr int32_t kDelta[] = {-1, 0, 1};
        v = sizes[Draw(3) * 2 + which] + uint32_t(kDelta[Draw(3)]);
    }
    Note("%s.%s -> %u", self->name, which ? "GetHeight" : "GetWidth", v);
    return v;
}
uint32_t __fastcall SurfaceWidth(Fake *self, void *) { return SurfaceSize(self, 0); }
uint32_t __fastcall SurfaceHeight(Fake *self, void *) { return SurfaceSize(self, 1); }

// ---- the settings service (RZFramework 0x14323f, the framework's GetSystemService slot 5 for 0x0ac1887e as the
// property manager 0x6bb22f38, its slot 3 GetPropertySet, the set's slots 3 SetProperty and 9 GetPropertyValue) ----
void *__cdecl StandServiceObject()
{
    Note("RZFramework%s", gSettingsMode == 1 ? " -> null" : "");
    return gSettingsMode == 1 ? nullptr : &gFramework;
}
uint32_t __fastcall FrameworkGetSystemService(Fake *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    if (gSettingsMode == 2) {
        Note("%s.GetSystemService %08x %08x -> 0", self->name, clsid, iid);
        return 0;
    }
    *out = &gManager;
    ++gManager.refs;
    Note("%s.GetSystemService %08x %08x -> %s %d", self->name, clsid, iid, gManager.name, gManager.refs);
    return 1;
}
void *__fastcall ManagerGetPropertySet(Fake *self, void *)
{
    Note("%s.GetPropertySet", self->name);
    return &gSettings;
}
// The value's kind by its vtable (cAnyUint32 0xd9f534, cAnyBoolean 0xd9c670; ours by their vtable pairs).
const char *AnyKind(const void *value)
{
    const void *const vt = *static_cast<const void *const *>(value);
    return vtpair::IsTable(vt, 0xd9f534) ? "u32" : vtpair::IsTable(vt, 0xd9c670) ? "bool" : "VT?";
}
uint32_t __fastcall SettingsGetValue(Fake *self, void *, const void *key, uint8_t *out)
{
    const std::string name = RawStd(key);
    const char *const kind = AnyKind(out);
    if (Draw(4) == 0) {
        Note("%s.GetPropertyValue '%s' %s -> absent", self->name, name.c_str(), kind);
        return 0;
    }
    if (std::strcmp(kind, "bool") == 0) {
        PutByte(out, 4, Draw(2));
        Note("%s.GetPropertyValue '%s' bool -> %u", self->name, name.c_str(), Word(out, 4) & 0xff);
        return 1;
    }
    static constexpr uint32_t kQuality[] = {0, 1, 2, 3, 4, 5, 0xffffffffu};
    const uint32_t v = name.find("Size") != std::string::npos ? Draw(5) : kQuality[Draw(7)];
    Put(out, 4, v);
    Note("%s.GetPropertyValue '%s' %s -> %u", self->name, name.c_str(), kind, v);
    return 1;
}
uint32_t __fastcall SettingsSetProperty(Fake *self, void *, const void *key, const uint8_t *value)
{
    Note("%s.SetProperty '%s' %s %u", self->name, RawStd(key).c_str(), AnyKind(value), Word(value, 4));
    return 1;
}

// ---- VideoCapture.ini (cRZIniFile: Construct 0x9c5d11, GetString 0x9c679f, ForEachKey 0x9c5ef2, Destruct 0x9c5e5d,
// all called directly) ----
cRZIniFile *__fastcall StandIniConstruct(cRZIniFile *self, void *, const cIGZString *path)
{
    Note("ini.Construct '%s'", RawRz(path).c_str());
    return self;
}
void __fastcall StandIniDestruct(cRZIniFile *, void *) { Note("ini.Destruct"); }
// The values by key, the first of each list absent: the boundaries of each parse (the '0' tests, the trims, the
// number parse, the settings lists' items).
const char *IniValue(const std::string &key)
{
    static const char *const kAntialias[] = {nullptr, "0", "1", "0x0", "abc", " 0", "2", "7", " 12 "};
    static const char *const kBase[] = {nullptr, "Cap", "Movie_", ""};
    static const char *const kFolder[] = {nullptr, "clips", "a/b", "", "x\\y"};
    static const char *const kCodec[] = {nullptr, "VP61", "XVID", "VP60", "DIVX", "MP4"};
    static const char *const kSettings[] = {nullptr, "fps:15", "size: 320 x 240, fps : 30", "datarate:500,keyinterval:10",
                                            "Reset,minq:2,maxq:50,vbr:1,mode:2", "fps:0", "", ",,", "SIZE:abc",
                                            "fps:7,size:16x16", "datarate:0", "datarate:0,fps:10"};
    // The switches: '0' off, any other first character (after the trim) on.
    static const char *const kSwitch[] = {nullptr, "0", "1", " 0", "", "  ", "2", "y", " y "};
    static const char *const kDivisor[] = {nullptr, "0", "1", "2", "3", "4", "5", "8", "16", "", "-1"};
    auto pick = [](const auto &list, uint32_t) { return list[Draw(uint32_t(sizeof(list) / sizeof(list[0])))]; };
    auto ends = [&key](const char *tail) {
        const size_t n = std::strlen(tail);
        return key.size() >= n && key.compare(key.size() - n, n, tail) == 0;
    };
    if (key == "AllowAntialiasing") return pick(kAntialias, 6);
    if (key == "FilenameBase") return pick(kBase, 4);
    if (key == "Folder") return pick(kFolder, 5);
    if (key == "PreferredCodec") return pick(kCodec, 6);
    if (ends("Settings")) return pick(kSettings, 10);
    if (key == "AudioCapture" || key == "NoFillFrames" || key == "AudioStereoOutput") return pick(kSwitch, 6);
    if (key == "AudioRateDivisor") return pick(kDivisor, 11);
    return nullptr;
}
uint32_t __fastcall StandIniGetString(cRZIniFile *, void *, const cIGZString *section, const cIGZString *key,
                                      cIGZString *out)
{
    const std::string name = RawRz(key);
    const char *const text = IniValue(name);
    Note("ini.GetString [%s] %s -> %s%s%s", RawRz(section).c_str(), name.c_str(), text ? "'" : "absent",
         text ? text : "", text ? "'" : "");
    if (!text) return 0;
    out->FromChar(text, uint32_t(std::strlen(text)));
    return 1;
}
// The [Codecs] section: 0-4 keys, each value a codec's fcc (or not one), handed to the callback.
uint32_t __fastcall StandIniForEachKey(cRZIniFile *, void *, const cIGZString *section, cRZIniFile::KeyCallback callback,
                                       void *context)
{
    const uint32_t count = Draw(5);
    Note("ini.ForEachKey [%s] %s %u keys", RawRz(section).c_str(), N(context), count);
    static const char *const kValues[] = {"VP60", "VP61", "XVID", "DIVX", "MJPG", "abc"};
    for (uint32_t i = 0; i < count; ++i) {
        union Text {
            cRZString s;
            Text() {}
            ~Text() {}
        } key, value;
        char name[8];
        std::snprintf(name, sizeof(name), "c%u", i);
        const char *const fcc = kValues[Draw(6)];
        key.s.Construct(name);
        value.s.Construct(fcc);
        Note("  %s = %s", name, fcc);
        callback(key.s.AsInterface(), value.s.AsInterface(), context);
        key.s.Destruct();
        value.s.Destruct();
    }
    return 1;
}

// ---- paths and texts ----
// The app option (0x1d0c00): the ini's directory (0xade2e3ba) or the movies directory, into the string.
uint32_t __cdecl StandOption(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const s = reinterpret_cast<cIGZString *>(uintptr_t(b));
    Note("GetAppOptionText %08x '%s' %u %u %08x", a, RawRz(s).c_str(), c, d, e);
    // The movies directory with backslashes half the time: the separators the file name's normalisation rewrites.
    s->FromChar(a == 0xade2e3ba ? "C:/ini/" : (Draw(2) ? "C:\\movies\\" : "C:/movies/"));
    return 1;
}
bool __cdecl StandConvertFrom(const cIGZString *src, int32_t encoding, cIGZString *dst)
{
    const std::string text = RawRz(src);
    Note("ConvertStringFrom '%s' %d %s", text.c_str(), encoding, N(dst));
    dst->FromChar(text.data(), uint32_t(text.size()));
    return true;
}
bool __cdecl StandConvertString(const cIGZString &src, cIGZString &dst, int32_t encoding)
{
    const std::string text = RawRz(&src);
    Note("ConvertStringToString '%s' %d", text.c_str(), encoding);
    dst.FromChar(text.data(), uint32_t(text.size()));
    return true;
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    ++gPathCalls;
    const bool exists = gPathAlways || gPathCalls <= gPathTrue;
    if (gPathCalls <= 4) Note("PathExists '%s' -> %d", RawRz(&path).c_str(), int(exists));
    return exists;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Note("EnsureDirectory '%s'", RawRz(path).c_str());
    return 1;
}
bool __cdecl StandPathDelete(const cIGZString *path)
{
    Note("PathDelete '%s'", RawRz(path).c_str());
    return true;
}

// ---- the no-codec path: the toolbar's message box, the texts, the quality-changed message ----
// The main toolbar (GetCachedSingletonB 0x20de51; absent one time in four): slot 82 the message box (text, title).
uint32_t __fastcall ToolbarMessageBox(Fake *self, void *, uint32_t text, uint32_t title, uint32_t c, uint32_t d,
                                      uint32_t e)
{
    Note("%s.Slot82 '%s' '%s' %u %u %u", self->name, RawRz(reinterpret_cast<void *>(uintptr_t(text))).c_str(),
         RawRz(reinterpret_cast<void *>(uintptr_t(title))).c_str(), c, d, e);
    return 0;
}
void *__cdecl StandToolbar()
{
    const bool there = Draw(4) != 0;
    Note("GetCachedSingletonB -> %s", there ? gToolbar.name : "null");
    return there ? &gToolbar : nullptr;
}
// cTSString's table constructor (0x1d0e90): an empty string given a short text naming the entry.
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                     uint32_t type)
{
    Note("cTSString %x %x %08x %08x", table & 0xffff, entry & 0xffff, group, type);
    self->ConstructEmpty();
    char text[8];
    std::snprintf(text, sizeof(text), "s%x", entry & 0xffff);
    self->mString.FromChar(text);
    return self;
}
// RZMemory::Malloc (0x1be3b0; the original's 0x1c03b7 is a tail call to it): the message's 0x2c bytes from one block
// (never null: the game's allocator does not fail here; the original uses the result unchecked), anything else
// malloc'd.
alignas(8) uint8_t gMessageBlock[0x2c];
void *__cdecl StandMalloc(uint32_t bytes)
{
    void *const p = bytes == cRZMessage2Standard::kSize ? gMessageBlock : std::malloc(bytes ? bytes : 1);
    Note("RZMemory::Malloc %u -> %s", bytes, p == gMessageBlock ? "block" : "heap");
    return p;
}
// cRZMessage2Standard's constructor (0x1c033d): the standard message fake in the block (slot 5 SetType).
Fake *gStdMsg;
void __fastcall StdMsgSetType(Fake *self, void *, uint32_t type) { Note("%s.SetType %08x", self->name, type); }
cRZMessage2Standard *__fastcall StandMessageConstruct(cRZMessage2Standard *self, void *)
{
    gStdMsg = reinterpret_cast<Fake *>(self);
    SetName(gStdMsg, gStdMsgVT, "stdmsg");
    bool known = false;
    for (const Fake *f : gStatics) known = known || f == gStdMsg;
    if (!known) gStatics.push_back(gStdMsg);
    Note("cRZMessage2Standard.Construct %s", N(self));
    return self;
}
// The message server (GetCachedMessageServer 0x9c5a89): slot 4 MessagePost (the urgent flag a bool: its low byte).
uint32_t __fastcall ServerPost(Fake *self, void *, void *message, uint32_t urgent)
{
    Note("%s.MessagePost %s %u", self->name, N(message), urgent & 0xff);
    return 1;
}
void *__cdecl StandServer()
{
    Note("GetCachedMessageServer");
    return &gServer;
}

// FindClosestColorFormat (0x18a9b0, cdecl, the range by value: the callee destroys it, end, begin, then the cursor).
uint32_t __cdecl StandFindFormat(Fake *current, Fake *begin, Fake *end, int32_t bits, int32_t alpha)
{
    Note("FindClosestColorFormat %s %s %s bits %d alpha %d", N(current), N(begin), N(end), bits, alpha);
    for (Fake *f : {end, begin, current})
        if (f) FakeRelease(f, nullptr);
    Fake *const format = Draw(5) == 0 ? nullptr : NewFake(gFormatVT, "fmt");
    Note("  -> %s", N(format));
    return uint32_t(uintptr_t(format));
}
// AdjustTextureSize (0x18c990, cdecl): the size fitted one under, at or over the capture size (or anything), the levels
// drawn.
void __cdecl StandAdjust(void *device, void *format, int32_t *width, int32_t *height, uint32_t *levels, uint32_t round)
{
    Note("AdjustTextureSize %s %s %d x %d levels %u round %u", N(device), N(format), *width, *height, *levels,
         round & 0xff);
    for (int32_t *v : {width, height}) {
        const uint32_t k = Draw(5);
        *v = k == 0 ? *v - 1 : k == 1 ? *v + 1 : k == 2 ? int32_t(Draw(64)) : *v;
    }
    *levels = Draw(5);
    Note("  -> %d x %d levels %u", *width, *height, *levels);
}
// The director (cIGZCOM): 3 GetClassObject, a new texture (count 1), or for Start the device-event reflector
// (0xad6c43e8): none (the call failing, or answering null) or a new one (count 1).
uint32_t __fastcall DirectorGetClassObject(Fake *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    if (clsid == 0xad6c43e8) {
        const uint32_t k = Draw(4);
        if (k == 0) {
            Note("%s.GetClassObject %08x %08x -> 0", self->name, clsid, iid);
            return 0;
        }
        Fake *const reflector = k == 1 ? nullptr : NewFake(gReflectorVT, "refl");
        if (reflector) reflector->refs = 1;
        *out = reflector;
        Note("%s.GetClassObject %08x %08x -> %s", self->name, clsid, iid, N(reflector));
        return 1;
    }
    Fake *const texture = NewFake(gTextureVT, "tex");
    texture->refs = 1;
    *out = texture;
    Note("%s.GetClassObject %08x %08x -> %s", self->name, clsid, iid, texture->name);
    return 1;
}
void *StandDirector()
{
    Note("GZCOM");
    return &gDirector;
}

// The message (cIGZMessage2 and its standard face cIGZMessage2Standard, one fake): 0 QueryInterface (itself, counted),
// 4 GetType, 9 GetData1, 20 GetVoid3 (a device event record: word 1 the event).
uint32_t gRecordWords[2];
uint32_t __fastcall MessageQuery(Fake *self, void *, uint32_t iid, void **out)
{
    *out = self;
    ++self->refs;
    Note("%s.QueryInterface %08x -> self, %d", self->name, iid, self->refs);
    return 1;
}
uint32_t __fastcall MessageType(Fake *self, void *)
{
    Note("%s.GetType -> %08x", self->name, self->value);
    return self->value;
}
uint32_t __fastcall MessageData1(Fake *self, void *)
{
    Note("%s.GetData1 -> %08x", self->name, self->count);
    return self->count;
}
void *__fastcall MessageVoid3(Fake *self, void *)
{
    Note("%s.GetVoid3 -> event %u", self->name, gRecordWords[1]);
    return gRecordWords;
}

// The readback (nTSSG::cImageReadback): ReadFrame, ReadYuv and ReleaseAll stood in (ours calls them directly), Release
// through the vtable (the original) or our final Release (ours, patched to the same fake).
uint8_t *FrameStart()
{
    const uint32_t base = Word(gObject, 0x70);
    return base ? reinterpret_cast<uint8_t *>(uintptr_t(base + ((0u - base) & 15))) : nullptr;
}
int32_t FromFrame(const void *p)
{
    return int32_t(intptr_t(static_cast<const uint8_t *>(p) - FrameStart()));
}
uint32_t FillFrame()
{
    const uint32_t size = Word(gObject, 0x134);
    uint8_t *const frame = FrameStart();
    for (uint32_t i = 0; i < size; ++i) frame[i] = uint8_t(gDraw());
    return 0x5a5a5a00u | uint32_t(Draw(6) != 0);
}
uint32_t __fastcall StandReadFrame(Fake *self, void *, uint8_t *dst, int32_t pitch, void *texture, const int32_t *rect)
{
    Note("%s.ReadFrame dst %d pitch %d %s rect %d %d %d %d", N(self), FromFrame(dst), pitch, N(texture), rect[0],
         rect[1], rect[2], rect[3]);
    const uint32_t result = FillFrame();
    Note("  -> %u", result & 1);
    return result;
}
uint32_t __fastcall StandReadYuv(Fake *self, void *, uint8_t *y, int32_t yPitch, uint8_t *cr, int32_t crPitch,
                                 uint8_t *cb, int32_t cbPitch, void *texture, const int32_t *rect)
{
    Note("%s.ReadYuv y %d %d cr %d %d cb %d %d %s rect %d %d %d %d", N(self), FromFrame(y), yPitch, FromFrame(cr),
         crPitch, FromFrame(cb), cbPitch, N(texture), rect[0], rect[1], rect[2], rect[3]);
    const uint32_t result = FillFrame();
    Note("  -> %u", result & 1);
    return result;
}
void __fastcall StandReleaseAll(Fake *self, void *) { Note("%s.ReleaseAll", N(self)); }
// Start's readback is a real one (the constructor 0x401f10 runs on both sides, in GameNew memory): Begin (0x402360)
// stood in (named, its mode at +0x48 drawn, the result drawn), and Release (the image's 0x403e70 and our final
// Release, both patched here) counting its +0x4c and freeing it at the last (the destructor's work is the readback
// lane's, not Start's); the planted fakes keep FakeRelease.
uint32_t __fastcall StandBegin(uint8_t *self, void *, uint32_t width, uint32_t height)
{
    const char *const name = NameObject(self, "rb");
    Put(self, 0x48, Draw(3));
    const uint32_t ok = Draw(6) != 0;
    Note("%s.Begin %u x %u -> %u (mode %u)", name, width, height, ok, Word(self, 0x48));
    return ok;
}
uint32_t __fastcall SmartRelease(uint8_t *self, void *)
{
    if (*reinterpret_cast<void **>(self) == gReadbackVT) return FakeRelease(reinterpret_cast<Fake *>(self), nullptr);
    const uint32_t refs = Word(self, 0x4c);
    if (refs <= 1) {
        Note("%s.Release -> 0 (freed)", N(self));
        ForgetObject(self);
        std::free(self);
        return 0;
    }
    Put(self, 0x4c, refs - 1);
    Note("%s.Release -> %u", N(self), refs - 1);
    return refs - 1;
}

// ---- Start's other services ----
// The reflector (cGZEventReflector.h): 3 ReflectRegistered, 5 SetTarget, 6 Reflect.
void __fastcall ReflectorRegistered(Fake *self, void *) { Note("%s.ReflectRegistered", self->name); }
void *__fastcall ReflectorSetTarget(Fake *self, void *, void *target)
{
    Note("%s.SetTarget %s", self->name, target == static_cast<uint8_t *>(gObject) + 4 ? "recorder+4" : N(target));
    return nullptr;
}
void __fastcall ReflectorReflect(Fake *self, void *, void *source, uint32_t event)
{
    Note("%s.Reflect %s %08x", self->name, N(source), event);
}
// The capture texture's 26 GetTargetSurface (the level): the target fake.
void *__fastcall TextureTargetSurface(Fake *self, void *, uint32_t level)
{
    Note("%s.GetTargetSurface %u", self->name, level);
    return &gTarget;
}
// The scene system's 67 GetCaptureQueue: none one time in five, else a new queue (count 0: Start's Assign counts it).
void *__fastcall ServiceCaptureQueue(Fake *self, void *)
{
    Fake *const queue = Draw(5) == 0 ? nullptr : NewFake(gQueueVT, "queue");
    Note("%s.GetCaptureQueue -> %s", self->name, N(queue));
    return queue;
}
// The queue's 9 AddRequest: the request (the recorder's +0x198) and its fields.
uint32_t __fastcall QueueAddRequest(Fake *self, void *, const uint8_t *request)
{
    std::string line;
    for (uint32_t at = 0; at < 0x18; at += 4) {
        char word[16];
        std::snprintf(word, sizeof(word), " %08x", Word(request, at));
        line += word;
    }
    Note("%s.AddRequest %s surface %s%s", self->name,
         request == static_cast<uint8_t *>(gObject) + 0x198 ? "recorder+198" : N(request), NW(Word(request, 0)),
         line.c_str());
    return 1;
}

// ---- the data regions the handlers name ----
alignas(16) uint8_t gSamples[0x2000 + 16];
int Regions(Region *out, int max)
{
    int n = 0;
    if (gObject && max >= 4) {
        if (uint8_t *const frame = FrameStart()) {
            // The room every alignment leaves (the vector less 15 bytes), the same on both sides.
            const uint32_t room = Word(gObject, 0x74) - Word(gObject, 0x70);
            out[n++] = {frame, room >= 15 ? room - 15 : 0, "frame"};
        }
        if (const uint32_t audio = Word(gObject, 0x100))
            out[n++] = {reinterpret_cast<void *>(uintptr_t(audio)), Word(gObject, 0x104) - audio, "audiobuf"};
    }
    out[n++] = {gSamples, sizeof(gSamples), "samples"};
    out[n++] = {gCompressed, sizeof(gCompressed), "compressed"};
    return n;
}

// The recorder's stopwatch's Elapsed: the frame due one before, at or after the next frame (or anything; the rate 0:
// anything), at the rate at the time of the call.
uint32_t ElapsedFor(const cRZStopwatch *stopwatch)
{
    const uint8_t *const object = reinterpret_cast<const uint8_t *>(stopwatch) - 0x90;
    const uint32_t fps = Word(object, 0x68), frame = Word(object, 0x38), start = Word(object, 0xa8);
    if (!fps) return Draw(100000);
    const uint32_t k = Draw(5);
    if (k == 4) {
        // The last millisecond before a frame far ahead comes due (the frame before it due): the division by 1000
        // seen at its edge, which the first-millisecond times above never reach.
        const int64_t late = 1 + Draw(3000);
        return start + uint32_t((late * 1000 + fps - 1) / fps - 1);
    }
    int64_t target = k == 0 ? int64_t(frame) - 1 : k == 1 ? frame : k == 2 ? int64_t(frame) + 1 : int64_t(Draw(8));
    if (target < 0) target = 0;
    return start + uint32_t((target * 1000 + fps - 1) / fps);
}

void FillVTable(void **vt, int n)
{
    for (int i = 0; i < n; ++i) vt[i] = reinterpret_cast<void *>(&FakeTrap);
    vt[1] = reinterpret_cast<void *>(&FakeAddRef);
    vt[2] = reinterpret_cast<void *>(&FakeRelease);
}

void InitWorld()
{
    FillVTable(gServiceVT, 70);
    gServiceVT[18] = reinterpret_cast<void *>(&ServiceSetFixedStep);
    gServiceVT[52] = reinterpret_cast<void *>(&ServiceGetAnimTimer);
    gServiceVT[67] = reinterpret_cast<void *>(&ServiceCaptureQueue);
    FillVTable(gQueueVT, 16);
    gQueueVT[9] = reinterpret_cast<void *>(&QueueAddRequest);
    gQueueVT[10] = reinterpret_cast<void *>(&QueueRemoveRequest);
    FillVTable(gReflectorVT, 8);
    gReflectorVT[3] = reinterpret_cast<void *>(&ReflectorRegistered);
    gReflectorVT[4] = reinterpret_cast<void *>(&ReflectorReset);
    gReflectorVT[5] = reinterpret_cast<void *>(&ReflectorSetTarget);
    gReflectorVT[6] = reinterpret_cast<void *>(&ReflectorReflect);
    FillVTable(gTextureVT, 32);
    gTextureVT[3] = reinterpret_cast<void *>(&TextureReleaseResource);
    gTextureVT[6] = reinterpret_cast<void *>(&TextureIsCreated);
    gTextureVT[23] = reinterpret_cast<void *>(&TextureCreateRenderTarget);
    gTextureVT[26] = reinterpret_cast<void *>(&TextureTargetSurface);
    FillVTable(gReadbackVT, 4);
    FillVTable(gDeviceVT, 40);
    gDeviceVT[16] = reinterpret_cast<void *>(&DeviceGetEnum);
    gDeviceVT[33] = reinterpret_cast<void *>(&DeviceGetSettings);
    gDeviceVT[35] = reinterpret_cast<void *>(&DeviceIsReady);
    gDeviceVT[39] = reinterpret_cast<void *>(&DeviceGetBackBuffer);
    FillVTable(gSurfaceVT, 24);
    gSurfaceVT[20] = reinterpret_cast<void *>(&SurfaceWidth);
    gSurfaceVT[21] = reinterpret_cast<void *>(&SurfaceHeight);
    FillVTable(gFrameworkVT, 8);
    gFrameworkVT[5] = reinterpret_cast<void *>(&FrameworkGetSystemService);
    FillVTable(gManagerVT, 8);
    gManagerVT[3] = reinterpret_cast<void *>(&ManagerGetPropertySet);
    FillVTable(gSettingsVT, 16);
    gSettingsVT[3] = reinterpret_cast<void *>(&SettingsSetProperty);
    gSettingsVT[9] = reinterpret_cast<void *>(&SettingsGetValue);
    FillVTable(gToolbarVT, 90);
    gToolbarVT[82] = reinterpret_cast<void *>(&ToolbarMessageBox);
    FillVTable(gStdMsgVT, 8);
    gStdMsgVT[5] = reinterpret_cast<void *>(&StdMsgSetType);
    FillVTable(gServerVT, 8);
    gServerVT[4] = reinterpret_cast<void *>(&ServerPost);
    FillVTable(gEnumVT, 12);
    gEnumVT[9] = reinterpret_cast<void *>(&EnumColorFormats);
    FillVTable(gIterVT, 8);
    gIterVT[3] = reinterpret_cast<void *>(&IterClone);
    FillVTable(gDirectorVT, 8);
    gDirectorVT[3] = reinterpret_cast<void *>(&DirectorGetClassObject);
    FillVTable(gFormatVT, 4);
    FillVTable(gMessageVT, 24);
    gMessageVT[0] = reinterpret_cast<void *>(&MessageQuery);
    gMessageVT[4] = reinterpret_cast<void *>(&MessageType);
    gMessageVT[9] = reinterpret_cast<void *>(&MessageData1);
    gMessageVT[20] = reinterpret_cast<void *>(&MessageVoid3);

    gPoolUsed = 0;
    std::memset(gPool, 0, sizeof(gPool));
    gStatics.clear();
    NameHandles();
    SetName(&gService, gServiceVT, "system");
    SetName(&gDevice, gDeviceVT, "device");
    SetName(&gEnum, gEnumVT, "enum");
    SetName(&gDirector, gDirectorVT, "director");
    SetName(&gMessage, gMessageVT, "msg");
    SetName(&gSurface, gSurfaceVT, "backbuf");
    SetName(&gTarget, gSurfaceVT, "target");
    SetName(&gFramework, gFrameworkVT, "framework");
    SetName(&gManager, gManagerVT, "propmgr");
    SetName(&gSettings, gSettingsVT, "settings");
    SetName(&gToolbar, gToolbarVT, "toolbar");
    SetName(&gServer, gServerVT, "msgserver");
    for (Fake *f : {&gService, &gDevice, &gEnum, &gDirector, &gMessage, &gSurface, &gTarget, &gFramework, &gManager,
                    &gSettings, &gToolbar, &gServer})
        gStatics.push_back(f);
    gNamed.clear();
    gNamedNext = 0;
    gStdMsg = nullptr;
    gNoDevice = false;
    gSettingsMode = 0;
    gPathTrue = 0;
    gPathAlways = false;
    gPathCalls = 0;
    std::memset(gSamples, 0, sizeof(gSamples));
    std::memset(gCompressed, 0, sizeof(gCompressed));
    gRecordWords[0] = gRecordWords[1] = 0;
    gRegions = &Regions;
    gElapsed = &ElapsedFor;
}

enum Route { kOriginal, kOurs };

void Append(std::string &line, const char *format, ...)
{
    char buffer[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    line += buffer;
}

struct Sequence {
    Route route = kOriginal;
    difftest::Context *ctx = nullptr;
    std::mt19937 random;
    void *object = nullptr;
    const void *vtable[2] = {};

    uint32_t Next(uint32_t n) { return n ? uint32_t(random() % n) : 0; }
    cIAnimationRecorder *Face() { return static_cast<cIAnimationRecorder *>(object); }
    cAnimationRecorder *Ours() { return static_cast<cAnimationRecorder *>(object); }
    uint8_t *Bytes() { return static_cast<uint8_t *>(object); }

    // A cRZString member: its vtable, size, text (inline below 16 bytes of capacity), capacity and count.
    void String(std::string &line, uint32_t at)
    {
        const uint8_t *const s = Bytes() + at;
        const void *const vt = *reinterpret_cast<void *const *>(s);
        const bool vtOk = vt == ctx->image.At<void>(cRZString::kVTable) || vt == cRZString::VTable();
        const uint32_t size = Word(s, 0x14), capacity = Word(s, 0x18);
        std::string text;
        if (capacity < 16) text.assign(reinterpret_cast<const char *>(s + 4), size < 16 ? size : 16);
        else text.assign(reinterpret_cast<const char *>(uintptr_t(Word(s, 4))), size < 256 ? size : 256);
        Append(line, " str+%x[%s %u '%s' cap %u refs %u]", at, vtOk ? "vt" : "VT?", size, text.c_str(), capacity,
               Word(s, 0x1c));
    }
    // A std::vector<char>: size and capacity, and a hash of its bytes (the frame buffer: the aligned frame alone).
    void Vector(std::string &line, uint32_t at, bool frame)
    {
        const uint32_t first = Word(object, at), last = Word(object, at + 4), end = Word(object, at + 8);
        uint32_t hash = 0;
        if (first) {
            if (frame) {
                // The image size's bytes from the aligned start, bounded by the room every alignment leaves (the
                // vector less 15 bytes), so the bound is the same whatever the pad.
                const uint32_t pad = (0u - first) & 15, size = Word(object, 0x134), room = last - first;
                const uint32_t usable = room >= 15 ? room - 15 : 0;
                hash = Hash(reinterpret_cast<const void *>(uintptr_t(first + pad)), size < usable ? size : usable);
            } else {
                hash = Hash(reinterpret_cast<const void *>(uintptr_t(first)), last - first);
            }
        }
        Append(line, " vec+%x[%s %u/%u %08x]", at, first ? "set" : "null", last - first, end - first, hash);
    }
    void Words(std::string &line, uint32_t from, uint32_t to)
    {
        for (uint32_t at = from; at < to; at += 4) Append(line, " %x=%08x", at, Word(object, at));
    }
    void Named(std::string &line, uint32_t at) { Append(line, " %x=%s", at, NW(Word(object, at))); }

    void Dump()
    {
        std::string line = "dump";
        const bool vtOk = *reinterpret_cast<void *const *>(object) == vtable[0] &&
                          *reinterpret_cast<void *const *>(Bytes() + 4) == vtable[1];
        line += vtOk ? " vt" : " VT?";
        Named(line, 0x8);
        Named(line, 0xc);
        Words(line, 0x10, 0x18);
        String(line, 0x18);
        Words(line, 0x38, 0x48);
        for (uint32_t at = 0x48; at < 0x58; at += 4) Named(line, at);
        Words(line, 0x58, 0x70);
        Vector(line, 0x70, true);
        Named(line, 0x7c);
        Named(line, 0x80);
        {
            // The codec list (nodes {next, prev, fcc}): walked forwards to the head, each link's back pointer checked.
            const uint32_t head = Word(object, 0x84);
            Append(line, " list[%u", Word(object, 0x88));
            if (!head) {
                line += " nohead";
            } else {
                uint32_t node = head, count = 0;
                bool linked = true;
                do {
                    const uint32_t next = Word(reinterpret_cast<void *>(uintptr_t(node)), 0);
                    linked = linked && next && Word(reinterpret_cast<void *>(uintptr_t(next)), 4) == node;
                    if (!linked) break;
                    node = next;
                    if (node != head) Append(line, " %08x", Word(reinterpret_cast<void *>(uintptr_t(node)), 8));
                } while (node != head && ++count < 64);
                if (!linked || node != head) line += " BROKEN";
            }
            line += "]";
        }
        Words(line, 0x8c, 0xac);
        String(line, 0xac);
        String(line, 0xcc);
        Words(line, 0xec, 0x100);
        Vector(line, 0x100, false);
        Words(line, 0x10c, 0x148);
        Vector(line, 0x148, false);
        Words(line, 0x154, 0x15c);
        Named(line, 0x15c);
        Words(line, 0x160, kSize);
        Note("%s", line.c_str());
    }

    Fake *Counted(void **slot, void **vt, const char *prefix)
    {
        if (*slot) return nullptr;
        Fake *const f = NewFake(vt, prefix);
        f->refs = 1;
        *slot = f;
        return f;
    }

    // The state Start (R3) would leave, planted.
    void Plant()
    {
        uint8_t *const p = Bytes();
        PutByte(p, 0x14, Next(4) != 0);
        PutByte(p, 0x15, Next(2));
        PutByte(p, 0x16, Next(2));
        Put(p, 0x6c, Next(5) == 0 ? Next(4) : 0);
        PutByte(p, 0xec, Next(4) == 0);
        PutByte(p, 0x1ae, Next(3) != 0);
        PutByte(p, 0x1af, Next(6) == 0);
        static constexpr uint32_t kSteps[] = {0, 33, 40, 1};
        Put(p, 0x44, kSteps[Next(4)]);
        Put(p, 0x68, Next(8) == 0 ? 0 : 1 + Next(60));
        const uint32_t w = 1 + Next(40), h = 1 + Next(30);
        Put(p, 0x118, w);
        Put(p, 0x11c, h);
        const bool yuv = Next(3) == 0;
        Put(p, 0x130, yuv ? 0x30323449u : 0); // 'I420'
        uint32_t image = yuv ? w * h + 2 * (w / 2) * (h / 2) : ((w * 3 + 3) & ~3u) * h;
        if (Next(6) == 0) image = Next(3000);
        Put(p, 0x134, image);
        Put(p, 0x194, Next(2) ? 0 : Next(0x10000));
        Fake *const handles[] = {&gFile, &gVideoStream, &gAudioStream, &gThirdStream};
        for (uint32_t i = 0; i < 4; ++i) Put(p, 0x48 + 4 * i, Next(4) ? uint32_t(uintptr_t(handles[i])) : 0);
        Put(p, 0x15c, Next(3) ? uint32_t(uintptr_t(&gCodec)) : 0);
        PutByte(p, 0x158, (Word(p, 0x158) & ~1u) | Next(2));
        PutByte(p, 0x64, Next(2));
        Put(p, 0x60, 1 + Next(3));
        static constexpr uint32_t kLevels[] = {0x3ff, 0x400, 0x401, 0, 0x7ff, 0};
        const uint32_t level = Next(7);
        Put(p, 0x10c, level < 6 ? kLevels[level] : Next(0x800));
        Put(p, 0x5c, Next(1000));
        Put(p, 0x38, Next(6));
        Put(p, 0x40, Next(100000));
        if (Next(2)) Counted(reinterpret_cast<void **>(p + 0x8), gQueueVT, "queue");
        if (Next(2)) Counted(reinterpret_cast<void **>(p + 0xc), gTextureVT, "tex");
        Counted(reinterpret_cast<void **>(p + 0x7c), gReadbackVT, "readback");
        if (Next(2)) Counted(reinterpret_cast<void **>(p + 0x80), gReflectorVT, "reflector");
        planted = true;
        Note("planted");
    }
    bool planted = false;

    void QueryInterface()
    {
        static constexpr uint32_t kIds[] = {1, cAnimationRecorder::kIid, cAnimationRecorder::kMessageTargetIid, 0,
                                            0x6ccef68f};
        const uint32_t id = kIds[Next(5)];
        void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
        const bool answer = Face()->QueryInterface(id, &out);
        Note("QueryInterface %08x -> %d out=%s", id, int(answer),
             out == reinterpret_cast<void *>(uintptr_t(0x1234)) ? "untouched" : N(out));
        if (answer) ++held;
    }

    void AddAudio()
    {
        const uint32_t level = Word(object, 0x10c), channels = Word(object, 0x60), width = Word(object, 0x64) & 0xff ? 4 : 2;
        uint32_t count;
        switch (Next(4)) {
        case 0: count = Next(0x7f1); break;
        case 1: // the bytes exactly the room left (and one frame either side)
            count = (0x800 - level) / width * (channels ? channels : 1) + Next(3) * (channels ? channels : 1);
            count -= count >= (channels ? channels : 1) ? (channels ? channels : 1) : 0;
            break;
        case 2: count = Next(16); break;
        default: count = Next(0x200); break;
        }
        if (count > 0x7f0) count = 0x7f0;
        const uint32_t offset = 4 * Next(4);
        for (uint32_t i = 0; i < sizeof(gSamples); ++i) gSamples[i] = uint8_t(random());
        Note("AddAudio %u at samples+%x", count, offset);
        Face()->AddAudio(count, gSamples + offset);
        Note("  samples %08x", Hash(gSamples, sizeof(gSamples)));
    }

    void DoMessage()
    {
        static constexpr uint32_t kTypes[] = {cAnimationRecorder::kGraphicsMessage, cAnimationRecorder::kGraphicsMessage,
                                              0xed6c1158};
        static constexpr uint32_t kData[] = {cAnimationRecorder::kDeviceEvent, cAnimationRecorder::kDeviceEvent,
                                             0x9b6c3e16};
        static constexpr uint32_t kEvents[] = {4, 3, 5};
        gMessage.value = kTypes[Next(3)];
        gMessage.count = kData[Next(3)];
        gRecordWords[1] = kEvents[Next(3)];
        auto *const face = reinterpret_cast<cIGZMessageTarget2 *>(Bytes() + 4);
        const bool handled = face->DoMessage(&gMessage);
        Note("DoMessage -> %d (msg refs %d)", int(handled), gMessage.refs);
    }

    void Getters()
    {
        cIAnimationRecorder *const r = Face();
        const uint32_t index = r->FrameIndex(), written = r->FramesWritten(), fps = r->FramesPerSecond();
        const void *const name = r->FileName();
        const uint32_t status = r->Status();
        Note("getters %u %u %u %s %u", index, written, fps, N(name), status);
    }

    void AviError()
    {
        static constexpr uint32_t kResults[] = {0, 0x8004406eu, 0x8004406fu, 0x8004406du, 0x80044070u, 1, 0xffffffffu,
                                                0x7004406eu, 0x0004406eu};
        const uint32_t hr = kResults[Next(9)];
        uint32_t status;
        if (route == kOriginal)
            status = ctx->Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x37e880)(object, hr);
        else
            status = Ours()->AviErrorToStatus(HRESULT(hr));
        Note("AviErrorToStatus %08x -> %u", hr, status);
    }

    void FlushAudio()
    {
        bool ok;
        if (route == kOriginal) ok = ctx->Original<bool(__thiscall *)(void *)>(0x37e8b0)(object);
        else ok = Ours()->FlushAudio();
        Note("FlushAudio -> %d", int(ok));
    }

    void EnsureTexture()
    {
        bool ok;
        if (route == kOriginal) ok = ctx->Original<bool(__thiscall *)(void *)>(0x37b3d0)(object);
        else ok = Ours()->EnsureCaptureTexture();
        Note("EnsureCaptureTexture -> %d", int(ok));
    }

    // Start (R3): the world it meets drawn (the device there or not, the settings service there or not, how many file
    // names are taken, or every one: the 999999 bound), sometimes from scratch, sometimes over a started or planted
    // recorder.
    void Start()
    {
        if (Next(3) != 0) PutByte(Bytes(), 0x14, 0);
        gNoDevice = Next(6) == 0;
        gSettingsMode = gNoDevice ? Next(3) : 0;
        gPathTrue = Next(4);
        gPathAlways = Next(500) == 0;
        gPathCalls = 0;
        Note("Start (device %d settings %u taken %u%s)", int(!gNoDevice), gSettingsMode, gPathTrue,
             gPathAlways ? " all" : "");
        const bool ok = Face()->Start(nullptr, 0, nullptr);
        Note("Start -> %d after %u PathExists", int(ok), gPathCalls);
        gNoDevice = false;
        gSettingsMode = 0;
        gPathAlways = false;
        planted = false;
    }

    uint32_t held = 0;

    void Run(uint32_t seed)
    {
        InitWorld();
        gFill = uint8_t(Next(256));
        const bool factory = Next(3) == 0;
        if (factory) {
            if (route == kOriginal) object = ctx->Original<void *(__cdecl *)()>(0x37b670)();
            else object = cAnimationRecorder::Create();
        } else {
            void *const memory = GameNew(kSize);
            if (route == kOriginal) object = ctx->Original<void *(__thiscall *)(void *)>(0x37adb0)(memory);
            else object = new (memory) cAnimationRecorder;
            if (object != memory) Note("constructed elsewhere");
        }
        gObject = object;
        gObjectSize = kSize;
        vtable[0] = *static_cast<void *const *>(object);
        vtable[1] = *reinterpret_cast<void *const *>(Bytes() + 4);
        const bool game = vtable[0] == ctx->image.At<void>(kGameVTable) && vtable[1] == ctx->image.At<void>(kGameFaceVTable);
        if (route == kOriginal && !game) Note("game vtables wrong");
        if (route == kOurs && (vtable[0] == ctx->image.At<void>(kGameVTable) || vtable[1] == ctx->image.At<void>(kGameFaceVTable)))
            Note("our object has the game's vtables");
        Note("constructed by %s", factory ? "Create" : "the constructor");
        Dump();
        held = 1;
        Note("AddRef -> %u", Face()->AddRef());
        const int ops = 8 + int(seed % 40);
        for (int op = 0; op < ops; ++op) {
            const uint32_t what = Next(24);
            if (what == 0) {
                QueryInterface();
            } else if (what == 1) {
                Note("AddRef -> %u", Face()->AddRef());
                ++held;
            } else if (what == 2) {
                if (held > 1) {
                    Note("Release -> %u", Face()->Release());
                    --held;
                }
            } else if (what < 5) {
                Plant();
            } else if (what < 10) {
                if (what < 7) {
                    // Recording, a frame rendered: the deep paths (after a plant: Start sets the frame size and format
                    // before it sets the started flag, and the vector is resized to the image size).
                    if (!planted) Plant();
                    PutByte(Bytes(), 0x14, 1);
                    Put(Bytes(), 0x6c, 0);
                    PutByte(Bytes(), 0xec, Next(8) == 0);
                    PutByte(Bytes(), 0x1ae, 1);
                    PutByte(Bytes(), 0x1af, Next(8) == 0);
                    if (!Word(object, 0x7c)) Counted(reinterpret_cast<void **>(Bytes() + 0x7c), gReadbackVT, "readback");
                    Note("ready");
                }
                const bool ok = Face()->CaptureFrame();
                Note("CaptureFrame -> %d", int(ok));
            } else if (what < 12) {
                AddAudio();
            } else if (what == 12) {
                Note("Pause -> %d", int(Face()->Pause()));
            } else if (what == 13) {
                Note("Resume -> %d", int(Face()->Resume()));
            } else if (what == 14) {
                Face()->Stop();
                Note("Stop");
            } else if (what == 15) {
                DoMessage();
            } else if (what == 16) {
                Getters();
            } else if (what == 17) {
                AviError();
            } else if (what == 18) {
                FlushAudio();
            } else if (what < 21) {
                EnsureTexture();
            } else if (what >= 22) {
                Start();
            } else {
                Fake *const texture = static_cast<Fake *>(reinterpret_cast<void *>(uintptr_t(Word(object, 0xc))));
                if (texture) {
                    texture->created ^= 1;
                    Note("%s created %u", texture->name, texture->created);
                }
            }
            Dump();
        }
        while (held > 1) {
            Note("Release -> %u", Face()->Release());
            --held;
        }

        // The end: the last Release, the deleting destructor (flags 1), flags 0 or the destructor, then a free.
        const uint32_t blocks[4] = {Word(object, 0x70), Word(object, 0x100), Word(object, 0x148), Word(object, 0x84)};
        static const char *const kBlockNames[4] = {"framebuf", "audiobuf", "vec148", "listhead"};
        const uint32_t end = Next(4);
        gRecord->reserve(gRecord->size() + 256);
        shape::DeleteRecorder deletes;
        deletes.Begin();
        uint32_t result = 0;
        if (end == 0) {
            result = Face()->Release();
        } else if (route == kOriginal) {
            if (end == 3) result = uint32_t(uintptr_t(ctx->Original<void *(__thiscall *)(void *)>(0x37b0c0)(object)));
            else result = uint32_t(uintptr_t(ctx->Original<void *(__thiscall *)(void *, uint32_t)>(0x37b3a0)(object, end == 1)));
        } else {
            if (end == 3) result = uint32_t(uintptr_t(nTSSG::cAnimationRecorderAdapters::Destruct(Ours(), nullptr)));
            else result = uint32_t(uintptr_t(nTSSG::cAnimationRecorderAdapters::DeletingDestructor(Ours(), nullptr, end == 1)));
        }
        deletes.End();
        // The destructor returns nothing (its callers never read eax): its result is not compared.
        Note("end %u -> %s", end, end == 0 ? (result ? "nonzero" : "0") : end == 3 ? "-" : NW(result));
        for (int i = 0; i < deletes.Count(); ++i) {
            const shape::DeleteRecorder::Call &call = deletes.At(i);
            const uint32_t block = uint32_t(uintptr_t(call.block));
            const char *name = call.block == object ? "object" : "other";
            for (int b = 0; b < 4; ++b)
                if (blocks[b] && block == blocks[b]) name = kBlockNames[b];
            if (call.block == object) Note("delete %d object size %u", i, call.size);
            else Note("delete %d %s", i, name);
        }
        Note("deletes %d overflow %d", deletes.Count(), int(deletes.Overflowed()));
        const bool objectDeleted = deletes.Deleted(object);
        deletes.Release();
        if (!objectDeleted) std::free(object);
        gObject = nullptr;
        std::string line = "left";
        for (int i = 0; i < gPoolUsed; ++i)
            if (gPool[i].refs) Append(line, " %s=%d", gPool[i].name, gPool[i].refs);
        for (const Fake *f : gStatics)
            if (f->refs) Append(line, " %s=%d", f->name, f->refs);
        Note("%s", line.c_str());
    }
};

std::vector<std::string> RunRoute(difftest::Context &ctx, impfx::Imports &imp, Route route, uint32_t seed)
{
    std::vector<std::string> record;
    record.reserve(8192);
    gRecord = &record;
    gDraw.seed(seed * 7919u + 1);
    imp.BeginSide();
    drawfx::ResetAll();
    gCtx = &ctx;
    *ctx.image.At<uint32_t>(0x1009c54) = 0; // the preferred codec cell Start fills
    gFormatBytes = 0;
    Sequence sequence;
    sequence.route = route;
    sequence.ctx = &ctx;
    sequence.random.seed(seed);
    sequence.Run(seed);
    for (const std::string &e : drawfx::gErrors) Note("impfx error: %s", e.c_str());
    gRecord = nullptr;
    return record;
}

// The allocator service the image caches (0x10c95d4, its guard 0x10c95d8; cGZAllocatorService's slots 3 allocate and
// 4 free, the process heap's): the original's string and table code reaches it.
void *__fastcall AllocatorAlloc(void *, void *, uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __fastcall AllocatorFree(void *, void *, void *block) { std::free(block); }
struct AllocatorService {
    void *table[8] = {};
    void *object = table;
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    explicit AllocatorService(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8)), savedCache(*cache),
          savedGuard(*guard)
    {
        table[3] = reinterpret_cast<void *>(&AllocatorAlloc);
        table[4] = reinterpret_cast<void *>(&AllocatorFree);
        *cache = &object;
        *guard = INT_MIN;
    }
    AllocatorService(const AllocatorService &) = delete;
    AllocatorService &operator=(const AllocatorService &) = delete;
    ~AllocatorService() { *cache = savedCache, *guard = savedGuard; }
};

void CompareSequence(difftest::Context &ctx, uint32_t seeds)
{
    AllocatorService allocator(ctx);
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::CodePatch oursNew{
        reinterpret_cast<void *>(static_cast<void *(__cdecl *)(size_t, const std::nothrow_t &) noexcept>(&::operator new)),
        reinterpret_cast<const void *>(&OursNothrowNew)};
    StopwatchStands stopwatch;
    shape::StandIn service{0x211da3, &nTSSG::GetCachedStateService, &StandService};
    shape::StandIn device{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &StandDevice};
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    shape::StandIn findFormat{0x18a9b0, &nGZGraphic4::FindClosestColorFormat, &StandFindFormat};
    shape::StandIn adjust{0x18c990, &nGZSceneGraph::AdjustTextureSize, &StandAdjust};
    shape::StandIn readFrame{0x402ce0, &nTSSG::cImageReadback::ReadFrame, &StandReadFrame};
    shape::StandIn readYuv{0x403340, &nTSSG::cImageReadback::ReadYuv, &StandReadYuv};
    shape::StandIn releaseAll{0x404080, &nTSSG::cImageReadback::ReleaseAll, &StandReleaseAll};
    // Our final cImageReadback::Release (the body our readback's vtable holds; a probe object gives the vtable).
    alignas(16) static uint8_t probe[nTSSG::cImageReadback::kSize];
    static void *const *probeVTable = *reinterpret_cast<void *const *const *>(
        nTSSG::cImageReadbackAdapters::Construct(reinterpret_cast<nTSSG::cImageReadback *>(probe), nullptr));
    shape::CodePatch readbackRelease{shape::VirtualMemberCode(&nTSSG::cImageReadback::Release, probeVTable),
                                     reinterpret_cast<const void *>(&SmartRelease)};
    shape::CodePatch gameReadbackRelease{0x403e70, reinterpret_cast<const void *>(&SmartRelease)};
    shape::StandIn begin{0x402360, &nTSSG::cImageReadback::Begin, &StandBegin};
    // Start's (R3).
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    shape::StandIn convertFrom{0x1b0356, &as2::ConvertStringFrom, &StandConvertFrom};
    shape::StandIn convertString{0x1b025d, &RZText::ConvertStringToString, &StandConvertString};
    shape::StandIn ensureDirectory{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn pathDelete{0x1c2e25, &PathDelete, &StandPathDelete};
    shape::StandIn iniConstruct{0x9c5d11, const_cast<uint8_t *>(&cRZIniFile_Constructor), &StandIniConstruct};
    shape::StandIn iniDestruct{0x9c5e5d, const_cast<uint8_t *>(&cRZIniFile_Destructor), &StandIniDestruct};
    shape::StandIn iniGetString{0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandIniGetString};
    shape::StandIn iniForEachKey{0x9c5ef2, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &StandIniForEachKey};
    shape::StandIn serviceObject{0x14323f, &RZFramework, &StandServiceObject};
    shape::StandIn toolbar{0x20de51, &GetCachedSingletonB, &StandToolbar};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    shape::StandIn messageConstruct{0x1c033d, &cRZMessage2Standard::Construct, &StandMessageConstruct};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
    impfx::Imports imp(ctx);
    AddVfw(imp);
    AddStartVfw(imp);
    static const char *const kPathMarks[] = {
        "Start -> 1",          "Start -> 0",           "GetSettings multisample 2", "AllowAntialiasing -> '0'",
        "AllowAntialiasing -> '1'", "RZFramework -> null", "GetClassObject ad6c43e8 ad6c43f1 -> null", "GetClassObject ad6c43e8 ad6c43f1 -> 0",
        "Folder -> 'a/b'",     " all)",                 "ini.ForEachKey",            "  c1 = ",
        "Settings -> 'size",   "Settings -> 'Reset",    "AudioRateDivisor -> '16'",  "IsDeviceReady -> 0",
        "GetHeight -> 1",      "PathDelete",            "Begin ",                    "(mode 1)",
        "toolbar.Slot82",      "settings.SetProperty",  "stdmsg.SetType",            "msgserver.MessagePost",
        "refl",                ".SetTarget recorder+4", ".Reflect device",           "GetCaptureQueue -> null",
        "AddRequest recorder+198", "clock.SetOverrideTime", "(freed)",               "GetSystemService 0ac1887e 6bb22f38 -> 0",
    };
    constexpr size_t kPaths = sizeof(kPathMarks) / sizeof(kPathMarks[0]);
    uint32_t hits[kPaths] = {};
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        char mark[64];
        std::snprintf(mark, sizeof(mark), "seed %u original", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> expected = RunRoute(ctx, imp, kOriginal, seed);
        std::snprintf(mark, sizeof(mark), "seed %u ours", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> actual = RunRoute(ctx, imp, kOurs, seed);
        if (Differ(ctx, "sequence", seed, expected, actual)) return;
        for (const std::string &line : expected)
            for (size_t i = 0; i < kPaths; ++i)
                if (line.find(kPathMarks[i]) != std::string::npos) ++hits[i];
    }
    // Start's paths each seen (the original side's record).
    for (size_t i = 0; i < kPaths; ++i)
        if (seeds >= 1000 && hits[i] < 5) ctx.Fail("path '%s' seen %u times", kPathMarks[i], hits[i]);
}

// ParseCodecSettings (0x37dcc0) on its own: random settings lists (the keys in any case and padding, with and without
// their colon, values at each parse's edges, empty items) against a state block and outputs filled at random, the
// same on both sides; the block and outputs compared after.
std::string RandomSettings(std::mt19937 &random)
{
    static const char *const kKeys[] = {"size", "SIZE", " Size ", "fps", "FPS ", "datarate", "minq", "maxq", "vbr",
                                        "keyinterval", "mode", "reset", "Reset", " reset", "other", "", "fp", "fpss"};
    static const char *const kValues[] = {"0", "1", "15", "320 x 240", "16x16", "abc", "-1", "4294967295", "0x10",
                                          " 7 ", "", "1 x", "3x4x5", "  640  x  480 ", "2", "x 5", "99999999999"};
    const uint32_t items = random() % 7;
    std::string text;
    for (uint32_t i = 0; i < items; ++i) {
        if (i) text += random() % 8 ? "," : ",,";
        const uint32_t shape = random() % 8;
        if (shape == 0) continue; // an empty item
        text += kKeys[random() % (sizeof(kKeys) / sizeof(kKeys[0]))];
        if (shape == 1) continue; // no colon
        text += shape == 2 ? " : " : ":";
        text += kValues[random() % (sizeof(kValues) / sizeof(kValues[0]))];
        if (shape == 3) text += ":9"; // a second colon
    }
    if (random() % 10 == 0) text += ",";
    return text;
}

void CompareParseCodecSettings(difftest::Context &ctx, uint32_t seeds)
{
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    constexpr uint32_t kState = 0x870;
    alignas(16) static uint8_t state[2][kState];
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        std::mt19937 random(seed);
        const std::string text = RandomSettings(random);
        uint32_t outputs[2][5];
        for (uint32_t i = 0; i < kState; ++i) state[0][i] = state[1][i] = uint8_t(random());
        for (uint32_t i = 0; i < 5; ++i) outputs[0][i] = outputs[1][i] = random();
        ctx.Original<void(__cdecl *)(const char *, void *, uint32_t *, uint32_t *, uint32_t *, uint32_t *, uint32_t *)>(
            0x37dcc0)(text.c_str(), state[0], &outputs[0][0], &outputs[0][1], &outputs[0][2], &outputs[0][3],
                      &outputs[0][4]);
        cAnimationRecorder::ParseCodecSettings(text.c_str(), state[1], &outputs[1][0], &outputs[1][1], &outputs[1][2],
                                               &outputs[1][3], &outputs[1][4]);
        if (std::memcmp(state[0], state[1], kState) != 0 || std::memcmp(outputs[0], outputs[1], sizeof(outputs[0])) != 0) {
            uint32_t at = 0;
            while (at < kState && state[0][at] == state[1][at]) ++at;
            ctx.Fail("seed %u '%s': outputs %u %u %u %u %u vs %u %u %u %u %u, state first differs at %x", seed,
                     text.c_str(), outputs[0][0], outputs[0][1], outputs[0][2], outputs[0][3], outputs[0][4],
                     outputs[1][0], outputs[1][1], outputs[1][2], outputs[1][3], outputs[1][4], at);
            return;
        }
    }
}

} // namespace

DIFF_TEST(AnimationRecorderSequence, 0x37adb0) { CompareSequence(ctx, 1500); }
DIFF_TEST(AnimationRecorderParseCodecSettings, 0x37dcc0) { CompareParseCodecSettings(ctx, 20000); }
