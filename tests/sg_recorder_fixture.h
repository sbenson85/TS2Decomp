#pragma once
// recfx: the animation recorder's test fixture (lane 261128c; docs/subsystems/animation/recorder.md): the record, the
// counted named fakes, the AVIFIL32 / MSVFW32 script and the recorder's stopwatch stood in. tests/sg_animation_recorder.cpp
// uses it for R2's bodies; R3 (Start) adds its own imports to the same script (ICOpen, ICSendMessage,
// ICSeqCompressFrameStart, AVIFileInit, AVIFileOpenA, AVIFileCreateStreamA, AVIStreamSetFormat).
//
// The imports go through impfx (tests/impfx.h): the original's `call [iat]` and our ImportFunction<Fn, IatRva>() read the
// same IAT slot, which impfx points at its thunk, so both sides run one script. Each handler writes its own line to the
// record (impfx's drawfx log is not compared; its argument-kind errors are checked after each side), with the handles
// named (the file, streams and codec are opaque to the recorder: static named tokens, never dereferenced) and the data
// a call reads hashed.
#include "code_patch.h"
#include "difftest.h"
#include "impfx.h"

#include "gz/cFileParser.h"   // nGZCommandParser::ResetStopwatch
#include "rz/cRZStopwatch.h" // cRZStopwatch::Stop
#include "rz/cRZStopwatch.h"

#include <windows.h>
#include <vfw.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace recfx {

inline std::vector<std::string> *gRecord;
inline std::mt19937 gDraw; // what the fakes answer: one generator per side, seeded alike, drawn in call order

inline uint32_t Draw(uint32_t n) { return n ? uint32_t(gDraw() % n) : 0; }

inline void Note(const char *fmt, ...)
{
    char buffer[0x2000]; // room for the longest dump line
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    if (gRecord) gRecord->emplace_back(buffer);
}

inline uint32_t Word(const void *object, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(object) + offset, 4);
    return w;
}
inline void Put(void *object, uint32_t offset, uint32_t value)
{
    std::memcpy(static_cast<uint8_t *>(object) + offset, &value, 4);
}
inline void PutByte(void *object, uint32_t offset, uint32_t value)
{
    static_cast<uint8_t *>(object)[offset] = uint8_t(value);
}

inline uint32_t Hash(const void *data, size_t size, uint32_t hash = 2166136261u)
{
    const auto *const bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

// Same-thread first-difference report of two records.
inline bool Differ(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<std::string> &expected,
                   const std::vector<std::string> &actual)
{
    const size_t n = expected.size() < actual.size() ? expected.size() : actual.size();
    size_t i = 0;
    while (i < n && expected[i] == actual[i]) ++i;
    if (i == n && expected.size() == actual.size()) return false;
    ctx.Fail("%s seed %u line %u: original '%s' ours '%s' (previous '%s')", what, unsigned(seed), unsigned(i),
             i < expected.size() ? expected[i].c_str() : "<end>", i < actual.size() ? actual[i].c_str() : "<end>",
             i > 0 ? expected[i - 1].c_str() : "");
    return true;
}

// ---- counted, named fakes ----
// `created` answers IsCreated, `value` a kind's own number.
struct Fake {
    void *const *vtable;
    char name[12];
    int refs;
    uint32_t created;
    uint32_t value;
    uint32_t count;
};

constexpr int kPool = 400;
inline Fake gPool[kPool];
inline int gPoolUsed;
inline void *gObject;          // the object under test ("self", "self+%x")
inline uint32_t gObjectSize;
inline std::vector<Fake *> gStatics; // the named fakes that are not in the pool

// A data region the handlers name and bound a hash by: `base` .. `base + size`.
struct Region {
    const void *base;
    uint32_t size;
    const char *name;
};
// The test's regions (looked up at each call: buffers move): set by the test.
inline int (*gRegions)(Region *out, int max);

inline void SetName(Fake *fake, void *const *vtable, const char *format, int index = 0)
{
    fake->vtable = vtable;
    std::snprintf(fake->name, sizeof(fake->name), format, index);
    fake->refs = 0;
    fake->created = 0;
    fake->value = 0;
    fake->count = 0;
}

inline Fake *NewFake(void *const *vtable, const char *prefix)
{
    if (gPoolUsed >= kPool) {
        Note("pool exhausted");
        gPoolUsed = 0;
    }
    Fake *const fake = &gPool[gPoolUsed];
    char format[16];
    std::snprintf(format, sizeof(format), "%s%%d", prefix);
    SetName(fake, vtable, format, gPoolUsed++);
    return fake;
}

// The region holding p (its offset in *offset), or null.
inline const char *RegionOf(const void *p, uint32_t *offset, uint32_t *room)
{
    if (!gRegions || !p) return nullptr;
    Region regions[8];
    const int n = gRegions(regions, 8);
    for (int i = 0; i < n; ++i) {
        const auto at = uintptr_t(p), base = uintptr_t(regions[i].base);
        if (regions[i].base && at >= base && at < base + regions[i].size + (regions[i].size == 0)) {
            *offset = uint32_t(at - base);
            *room = regions[i].size - *offset;
            return regions[i].name;
        }
    }
    return nullptr;
}

// Objects that are not fakes but named alike (the real readbacks Start makes: "rb0", ...); cleared by the test.
struct NamedObject {
    const void *object;
    char name[12];
};
inline std::vector<NamedObject> gNamed;
inline unsigned gNamedNext; // numbered in the order named, never reused (a freed object's address may come back)
inline const char *NameObject(const void *object, const char *prefix)
{
    for (const NamedObject &n : gNamed)
        if (n.object == object) return n.name;
    NamedObject n{object, {}};
    std::snprintf(n.name, sizeof(n.name), "%s%u", prefix, gNamedNext++);
    gNamed.push_back(n);
    return gNamed.back().name;
}
inline void ForgetObject(const void *object)
{
    for (size_t i = 0; i < gNamed.size(); ++i)
        if (gNamed[i].object == object) {
            gNamed.erase(gNamed.begin() + ptrdiff_t(i));
            return;
        }
}

inline std::string Name(const void *p)
{
    if (!p) return "null";
    if (p == gObject) return "self";
    for (const NamedObject &n : gNamed)
        if (p == n.object) return n.name;
    for (int i = 0; i < gPoolUsed; ++i)
        if (p == &gPool[i]) return gPool[i].name;
    for (const Fake *f : gStatics)
        if (p == f) return f->name;
    if (gObject) {
        const auto at = uintptr_t(p), base = uintptr_t(gObject);
        if (at >= base && at < base + gObjectSize) {
            char line[24];
            std::snprintf(line, sizeof(line), "self+%x", unsigned(at - base));
            return line;
        }
    }
    uint32_t offset, room;
    if (const char *region = RegionOf(p, &offset, &room)) {
        char line[40];
        std::snprintf(line, sizeof(line), "%s+%x", region, unsigned(offset));
        return line;
    }
    return "other";
}
inline std::string NameWord(uint32_t w)
{
    const std::string name = Name(reinterpret_cast<const void *>(uintptr_t(w)));
    if (name != "other" && w) return name;
    char line[12];
    std::snprintf(line, sizeof(line), "%08x", w);
    return line;
}
inline const char *N(const void *p)
{
    static std::string ring[8];
    static int next;
    std::string &s = ring[next++ % 8];
    s = Name(p);
    return s.c_str();
}
inline const char *NW(uint32_t w) { return N(reinterpret_cast<const void *>(uintptr_t(w))); }

inline void __fastcall FakeTrap(Fake *self, void *) { Note("%s: an unexpected slot", self ? self->name : "?"); }
inline uint32_t __fastcall FakeAddRef(Fake *self, void *)
{
    Note("%s.AddRef -> %d", self->name, self->refs + 1);
    return uint32_t(++self->refs);
}
inline uint32_t __fastcall FakeRelease(Fake *self, void *)
{
    Note("%s.Release -> %d", self->name, self->refs - 1);
    return uint32_t(--self->refs);
}

// ---- the VfW handles: opaque to the recorder (AVIFileOpenA / AVIFileCreateStreamA / ICOpen made them in Start) ----
inline Fake gFile, gVideoStream, gAudioStream, gThirdStream, gCodec;

inline void NameHandles()
{
    static void *none[1] = {nullptr};
    SetName(&gFile, none, "avifile");
    SetName(&gVideoStream, none, "video");
    SetName(&gAudioStream, none, "audio");
    SetName(&gThirdStream, none, "stream3");
    SetName(&gCodec, none, "hic");
    for (Fake *f : {&gFile, &gVideoStream, &gAudioStream, &gThirdStream, &gCodec}) gStatics.push_back(f);
}

// ---- the VfW script ----
// AVIStreamWrite (AVIFIL32; stream, start, samples, data, bytes, flags, samples written, bytes written): every argument
// (the data named and hashed over the bytes asked, bounded by its region), then a result drawn: S_OK most often,
// AVIERR_NOCOMPRESSOR (0x8004406e), 0x8004406f, 0x80044070, E_FAIL, and a positive one (which the audio writes treat as
// success, the video write as a failure).
inline uint32_t StreamWriteFake(drawfx::Fake &, const uint32_t *a)
{
    uint32_t offset = 0, room = 0, hash = 0;
    const void *const data = reinterpret_cast<const void *>(uintptr_t(a[3]));
    if (RegionOf(data, &offset, &room) && int32_t(a[4]) > 0)
        hash = Hash(data, uint32_t(a[4]) < room ? a[4] : room);
    static constexpr uint32_t kResults[] = {0, 0, 0, 0, 0, 0, 0x8004406eu, 0x8004406fu, 0x80044070u, 0x80004005u, 1};
    const uint32_t result = kResults[Draw(11)];
    Note("AVIStreamWrite %s start %d samples %d data %s bytes %d flags %x out %08x %08x hash %08x -> %08x", NW(a[0]),
         int32_t(a[1]), int32_t(a[2]), NW(a[3]), int32_t(a[4]), a[5], a[6], a[7], hash, result);
    return result;
}

// ICSeqCompressFrame (MSVFW32; compvars, flags, bits, key out, size in/out): the codec settings hashed (0x40 bytes),
// the bits named, the size asked; a key flag and a size written, and the compressed frame (gCompressed, drawn bytes)
// or null.
alignas(16) inline uint8_t gCompressed[0x1000];
inline uint32_t SeqCompressFake(drawfx::Fake &, const uint32_t *a)
{
    const void *const pc = reinterpret_cast<const void *>(uintptr_t(a[0]));
    const uint32_t settings = pc ? Hash(pc, sizeof(COMPVARS)) : 0;
    auto *const key = reinterpret_cast<BOOL *>(uintptr_t(a[3]));
    auto *const size = reinterpret_cast<LONG *>(uintptr_t(a[4]));
    Note("ICSeqCompressFrame %s flags %u bits %s key %s size %d compvars %08x", NW(a[0]), a[1], NW(a[2]),
         key ? "given" : "null", size ? int32_t(*size) : -1, settings);
    static constexpr BOOL kKeys[] = {0, 1, 0x100, -1};
    if (key) *key = kKeys[Draw(4)];
    if (size) *size = LONG(Draw(0x1000));
    for (uint8_t &b : gCompressed) b = uint8_t(gDraw());
    void *const result = Draw(5) == 0 ? nullptr : gCompressed;
    Note("  key %d size %d -> %s", key ? int32_t(*key) : 0, size ? int32_t(*size) : 0, N(result));
    return uint32_t(uintptr_t(result));
}

inline uint32_t StreamReleaseFake(drawfx::Fake &, const uint32_t *a)
{
    Note("AVIStreamRelease %s", NW(a[0]));
    return 0;
}
inline uint32_t FileReleaseFake(drawfx::Fake &, const uint32_t *a)
{
    Note("AVIFileRelease %s", NW(a[0]));
    return 0;
}
inline uint32_t FileExitFake(drawfx::Fake &, const uint32_t *)
{
    Note("AVIFileExit");
    return 0;
}
inline uint32_t CloseFake(drawfx::Fake &, const uint32_t *a)
{
    Note("ICClose %s", NW(a[0]));
    return 0;
}
inline uint32_t SequenceEndFake(drawfx::Fake &, const uint32_t *a)
{
    Note("ICSeqCompressFrameEnd %s", NW(a[0]));
    return 0;
}
inline uint32_t CompressorFreeFake(drawfx::Fake &, const uint32_t *a)
{
    Note("ICCompressorFree %s", NW(a[0]));
    return 0;
}

// The imports R2's bodies call, each pointed at its handler.
inline void AddVfw(impfx::Imports &imp)
{
    IMPFX_ADD(imp, AVIStreamWrite, "uuuuuuuu").On(&StreamWriteFake);
    IMPFX_ADD(imp, AVIStreamRelease, "u").On(&StreamReleaseFake);
    IMPFX_ADD(imp, AVIFileRelease, "u").On(&FileReleaseFake);
    IMPFX_ADD(imp, AVIFileExit, "").On(&FileExitFake);
    IMPFX_ADD(imp, ICClose, "u").On(&CloseFake);
    IMPFX_ADD(imp, ICSeqCompressFrameEnd, "u").On(&SequenceEndFake);
    IMPFX_ADD(imp, ICSeqCompressFrame, "uuuuu").On(&SeqCompressFake);
    IMPFX_ADD(imp, ICCompressorFree, "u").On(&CompressorFreeFake);
}

// ---- texts read raw (both sides' std::string share MSVC's layout: the text inline below 16 bytes of capacity) ----
inline std::string RawStd(const void *s)
{
    if (!s) return "<null>";
    const uint32_t size = Word(s, 0x10), capacity = Word(s, 0x14);
    if (size > 0x400 || size > capacity) return "<bad>";
    if (capacity < 16) return std::string(static_cast<const char *>(s), size);
    return std::string(reinterpret_cast<const char *>(uintptr_t(Word(s, 0))), size);
}
// A cRZString: its vtable, then the std::string.
inline std::string RawRz(const void *rz) { return rz ? RawStd(static_cast<const uint8_t *>(rz) + 4) : "<null>"; }

// ---- Start's imports (R3) ----
// AVIFileInit; AVIFileOpenA (out, name, mode, handler): the name and mode, a result drawn (S_OK most often,
// AVIERR_FILEOPEN 0x80044069, E_FAIL) and the file written on success.
inline uint32_t FileInitFake(drawfx::Fake &, const uint32_t *)
{
    Note("AVIFileInit");
    return 0;
}
inline uint32_t FileOpenFake(drawfx::Fake &, const uint32_t *a)
{
    // 1: a positive non-zero result, a failure to the recorder (any non-zero is).
    static constexpr uint32_t kResults[] = {0, 0, 0, 0, 0, 0, 0x80044069u, 0x80004005u, 1};
    const uint32_t result = kResults[Draw(9)];
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[1]));
    Note("AVIFileOpenA %s '%s' mode %x handler %s -> %08x", NW(a[0]), name ? name : "<null>", a[2], NW(a[3]), result);
    if (result == 0 && out) *out = uint32_t(uintptr_t(&gFile));
    return result;
}
// AVIFileCreateStreamA (file, out, info): the info hashed (no pointers in it) with its type and handler; a result drawn
// (S_OK most often, AVIERR_NOCOMPRESSOR, E_FAIL) and the stream of the type written on success.
inline uint32_t CreateStreamFake(drawfx::Fake &, const uint32_t *a)
{
    const auto *const info = reinterpret_cast<const AVISTREAMINFOA *>(uintptr_t(a[2]));
    static constexpr uint32_t kResults[] = {0, 0, 0, 0, 0, 0x8004406eu, 0x80004005u};
    const uint32_t result = kResults[Draw(7)];
    Note("AVIFileCreateStreamA %s out %s type %08x handler %08x rate %u/%u sample %u frame %d %d %d %d hash %08x -> %08x",
         NW(a[0]), NW(a[1]), info->fccType, info->fccHandler, info->dwRate, info->dwScale, info->dwSampleSize,
         info->rcFrame.left, info->rcFrame.top, info->rcFrame.right, info->rcFrame.bottom, Hash(info, sizeof(*info)),
         result);
    auto *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[1]));
    if (result == 0 && out)
        *out = uint32_t(uintptr_t(info->fccType == streamtypeVIDEO   ? &gVideoStream
                                  : info->fccType == streamtypeAUDIO ? &gAudioStream
                                                                     : &gThirdStream));
    return result;
}
// AVIStreamSetFormat (stream, position, format, bytes): the format hashed over its bytes; S_OK most often.
inline uint32_t SetFormatFake(drawfx::Fake &, const uint32_t *a)
{
    const void *const format = reinterpret_cast<const void *>(uintptr_t(a[2]));
    const uint32_t bytes = a[3];
    const uint32_t hash = format && bytes <= 0x1000 ? Hash(format, bytes) : 0;
    static constexpr uint32_t kResults[] = {0, 0, 0, 0, 0, 0, 0x80044065u, 0x80004005u};
    const uint32_t result = kResults[Draw(8)];
    Note("AVIStreamSetFormat %s at %d format %s bytes %u hash %08x -> %08x", NW(a[0]), int32_t(a[1]), NW(a[2]), bytes,
         hash, result);
    return result;
}
// ICOpen (type, handler, mode): the codec, or null (the handler not installed) one time in three.
inline uint32_t OpenFake(drawfx::Fake &, const uint32_t *a)
{
    void *const hic = Draw(3) == 0 ? nullptr : &gCodec;
    Note("ICOpen %08x %08x mode %u -> %s", a[0], a[1], a[2], N(hic));
    return uint32_t(uintptr_t(hic));
}
// ICSendMessage (hic, message, a, b), by message (the VP6 codecs' answers and the failures):
// - ICM_COMPRESS_QUERY: the format hashed; ICERR_OK or ICERR_BADFORMAT;
// - ICM_GETSTATE: without a buffer, the state size (the VP6 block's 0x870, one either side of it, or 0); with one, the
//   buffer filled (its first word VP60, VP61 or another fcc) and ICERR_OK, or a failure;
// - ICM_SETSTATE: the buffer hashed over the bytes given;
// - ICM_COMPRESS_GET_FORMAT: without an output, its size (0, a bare header, one word more, or 0x40); with one, the
//   size last answered filled;
// - ICM_COMPRESS_FRAMES_INFO: every field (the formats by name).
inline uint32_t gFormatBytes;
inline uint32_t SendMessageFake(drawfx::Fake &, const uint32_t *a)
{
    const uint32_t message = a[1];
    void *const p = reinterpret_cast<void *>(uintptr_t(a[2]));
    uint32_t result = 0;
    switch (message) {
    case ICM_COMPRESS_QUERY:
        result = Draw(3) == 0 ? uint32_t(ICERR_BADFORMAT) : 0;
        Note("ICSendMessage %s COMPRESS_QUERY %s hash %08x %08x -> %d", NW(a[0]), NW(a[2]), p ? Hash(p, 0x28) : 0, a[3],
             int32_t(result));
        return result;
    case ICM_GETSTATE:
        if (!p) {
            static constexpr uint32_t kSizes[] = {0x870, 0x870, 0x870, 0x86f, 0x871, 0};
            result = kSizes[Draw(6)];
            Note("ICSendMessage %s GETSTATE size %08x -> %08x", NW(a[0]), a[3], result);
        } else {
            static constexpr uint32_t kFccs[] = {0x30365056, 0x31365056, 0x30365056, 0x44495658};
            const uint32_t bytes = a[3] <= 0x1000 ? a[3] : 0;
            for (uint32_t i = 0; i < bytes; ++i) static_cast<uint8_t *>(p)[i] = uint8_t(gDraw());
            if (bytes >= 4) Put(p, 0, kFccs[Draw(4)]);
            result = Draw(5) == 0 ? 1 : 0;
            Note("ICSendMessage %s GETSTATE %s bytes %u first %08x -> %08x", NW(a[0]), NW(a[2]), a[3],
                 bytes >= 4 ? Word(p, 0) : 0, result);
        }
        return result;
    case ICM_SETSTATE:
        Note("ICSendMessage %s SETSTATE %s bytes %u hash %08x", NW(a[0]), NW(a[2]), a[3],
             p && a[3] <= 0x1000 ? Hash(p, a[3]) : 0);
        return a[3];
    case ICM_COMPRESS_GET_FORMAT: {
        const uint32_t inHash = p ? Hash(p, 0x28) : 0;
        void *const out = reinterpret_cast<void *>(uintptr_t(a[3]));
        if (!out) {
            static constexpr uint32_t kSizes[] = {0x28, 0x28, 0x2c, 0x40, 0};
            gFormatBytes = result = kSizes[Draw(5)];
            Note("ICSendMessage %s COMPRESS_GET_FORMAT %s hash %08x size -> %u", NW(a[0]), NW(a[2]), inHash, result);
        } else {
            for (uint32_t i = 0; i < gFormatBytes; ++i) static_cast<uint8_t *>(out)[i] = uint8_t(gDraw());
            Note("ICSendMessage %s COMPRESS_GET_FORMAT %s hash %08x out %s (%u bytes)", NW(a[0]), NW(a[2]), inHash,
                 NW(a[3]), gFormatBytes);
        }
        return result;
    }
    case ICM_COMPRESS_FRAMES_INFO: {
        const auto *const f = static_cast<const ICCOMPRESSFRAMES *>(p);
        Note("ICSendMessage %s COMPRESS_FRAMES_INFO bytes %u flags %x out %s in %s count %d quality %d rate %d key %d "
             "scale %u/%u overhead %u",
             NW(a[0]), a[3], f->dwFlags, N(f->lpbiOutput), N(f->lpbiInput), f->lFrameCount, f->lQuality, f->lDataRate,
             f->lKeyRate, f->dwRate, f->dwScale, f->dwOverheadPerFrame);
        return 0;
    }
    default:
        Note("ICSendMessage %s %04x %08x %08x", NW(a[0]), message, a[2], a[3]);
        return 0;
    }
}
// ICGetInfo (hic, info, bytes): the size asked, and 0 (failed) or the bytes, the flags drawn with or without
// VIDCF_CRUNCH.
inline uint32_t GetInfoFake(drawfx::Fake &, const uint32_t *a)
{
    auto *const info = reinterpret_cast<ICINFO *>(uintptr_t(a[1]));
    const uint32_t result = Draw(5) == 0 ? 0 : a[2];
    static constexpr uint32_t kFlags[] = {VIDCF_CRUNCH, VIDCF_CRUNCH | VIDCF_QUALITY, 0, VIDCF_QUALITY};
    const uint32_t flags = kFlags[Draw(4)];
    Note("ICGetInfo %s %s bytes %u size %u -> %u flags %x", NW(a[0]), NW(a[1]), a[2], info ? info->dwSize : 0, result,
         flags);
    if (result && info) info->dwFlags = flags;
    return result;
}
// ICSeqCompressFrameStart (compvars, input format): both hashed (the compvars' only pointer is the codec, the same
// static on both sides); TRUE most often.
inline uint32_t SeqStartFake(drawfx::Fake &, const uint32_t *a)
{
    const void *const pc = reinterpret_cast<const void *>(uintptr_t(a[0]));
    const void *const in = reinterpret_cast<const void *>(uintptr_t(a[1]));
    const uint32_t result = Draw(5) != 0;
    Note("ICSeqCompressFrameStart %s compvars %08x in %s %08x -> %u", NW(a[0]), pc ? Hash(pc, sizeof(COMPVARS)) : 0,
         NW(a[1]), in ? Hash(in, 0x28) : 0, result);
    return result;
}

// Start's imports, each pointed at its handler.
inline void AddStartVfw(impfx::Imports &imp)
{
    IMPFX_ADD(imp, AVIFileInit, "").On(&FileInitFake);
    IMPFX_ADD(imp, AVIFileOpenA, "uuuu").On(&FileOpenFake);
    IMPFX_ADD(imp, AVIFileCreateStreamA, "uuu").On(&CreateStreamFake);
    IMPFX_ADD(imp, AVIStreamSetFormat, "uuuu").On(&SetFormatFake);
    IMPFX_ADD(imp, ICOpen, "uuu").On(&OpenFake);
    IMPFX_ADD(imp, ICSendMessage, "uuuu").On(&SendMessageFake);
    IMPFX_ADD(imp, ICGetInfo, "uuu").On(&GetInfoFake);
    IMPFX_ADD(imp, ICSeqCompressFrameStart, "uu").On(&SeqStartFake);
}

// ---- the recorder's stopwatch (cRZStopwatch at +0x90), stood in on both sides ----
// Construct writes marks over the words it sets; Start, Stop and the reset log; Elapsed answers the test's function.
inline uint32_t (*gElapsed)(const cRZStopwatch *self);

inline cRZStopwatch *__fastcall SwConstruct(cRZStopwatch *self, void *, int32_t mode)
{
    Note("stopwatch.Construct %s %d", N(self), mode);
    uint8_t *const p = reinterpret_cast<uint8_t *>(self);
    Put(p, 0, 0x5a000000u | uint32_t(mode));
    for (uint32_t i = 8; i < 0x18; i += 4) Put(p, i, 0x5a5a0000u | i);
    return self;
}
inline void __fastcall SwStart(cRZStopwatch *self, void *) { Note("stopwatch.Start %s", N(self)); }
inline void __fastcall SwStop(cRZStopwatch *self, void *) { Note("stopwatch.Stop %s", N(self)); }
inline uint32_t __fastcall SwElapsed(const cRZStopwatch *self, void *)
{
    const uint32_t v = gElapsed ? gElapsed(self) : Draw(100000);
    Note("stopwatch.Elapsed %s -> %u", N(self), v);
    return v;
}
inline void __fastcall SwResetImage(cRZStopwatch *self, void *) { Note("stopwatch.Reset %s", N(self)); }
inline void __cdecl SwResetOurs(cRZStopwatch *self) { Note("stopwatch.Reset %s", N(self)); }

struct StopwatchStands {
    shape::StandIn construct{0x1c9030, &cRZStopwatch::Construct, &SwConstruct};
    shape::StandIn start{0x1c982b, &cRZStopwatch::Start, &SwStart};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &SwElapsed};
    shape::StandIn stop{0x1c9842, &cRZStopwatch::Stop, &SwStop};
    shape::CodePatch resetImage{0x1c95ddu, reinterpret_cast<const void *>(&SwResetImage)};
    shape::CodePatch resetOurs{
        reinterpret_cast<void *>(static_cast<void (*)(cRZStopwatch *)>(&nGZCommandParser::ResetStopwatch)),
        reinterpret_cast<const void *>(&SwResetOurs)};
};

} // namespace recfx
