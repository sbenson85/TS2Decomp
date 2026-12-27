// Differential tests for cTSUIBitmapManager and cTSUIScriptDelayedBufferLoader (src/ui/cTSUIBitmapManager.*,
// src/ui/cTSUIScriptDelayedBufferLoader.*, standalone shape) and the two service references they share (0x5c7444,
// 0x6754b3).
//
// The original side builds its manager with the original factory 0x724926 (its constructor 0x7246ce inside), ours with
// Create(); the loader's original side is the original constructor 0x724730 on a block, ours a constructed object. Both are
// then driven through their own vtables (face +0 and +8 of the manager; face +0 of the loader), by one script per case.
//
// The world is a set of fakes (one record type, `Fk`) every slot of which the object under test may call: the framework
// (game cell 0x10c9378, answering the UI script service and the draw system), the COM registry (GZCOM 0x1ae18d stood in on
// both sides: the transient buffer and a stock buffer), the persist resource manager (cell 0x10cc2d8), the persist system
// (cell 0x10faf6c), the transient buffer and its view, the images and strings. Every call is logged with its receiver, its
// slot and its arguments (keys by their words, pointers into the objects under test by their offset); the two sides' logs,
// results and final fields must be the same. A slot nothing should call is `Unexpected`, which logs itself.
//
// Which original bodies the scripts reach (each is a slot of the two vtables, driven through them on both sides):
//   manager:  0x724789 destructor and 0x724812 deleting destructor (the scripts' final Release), 0x724d44 the factory
//             face's QueryInterface thunk, 0x724c6c Init, 0x724cb3 OnTick, 0x725078 Shutdown, 0x72495e GetBuffer,
//             0x724bf6 GetString, 0x724bcc GetStringResource;
//   loader:   0x724831 deleting destructor, 0x72480a its reference-count face's thunk, 0x724d4c QueryInterface,
//             0x724850 Attach, 0x72488c Detach, 0x725067 SetSize, 0x7248c8 Commit (tests/ui_script_delayed_buffer_loader.cpp).
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZUIScriptService.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDrawContextEngine.h"
#include "rz/StaticGetters.h"
#include "rz/cIGZVariant.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui/cTSUIBitmapManager.h"
#include "ui/cTSUIScriptDelayedBufferLoader.h"
#include "ui/cTSUIScriptServiceRefs.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Key = cGZPersistResourceKey;

// ---- vtable pairs ----

template <class T, size_t Off> const void *OwnVTable()
{
    static const T probe{};
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + Off, sizeof(vt));
    return vt;
}
const void *LoaderOwnVTable(size_t off)
{
    static const cTSUIScriptDelayedBufferLoader probe{Key{}};
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + off, sizeof(vt));
    return vt;
}
const void *LoaderTargetVTable() { return LoaderOwnVTable(0); }
const void *LoaderRefCountVTable() { return LoaderOwnVTable(4); }

const vtpair::Entry kVtPairs[] = {
    {"cTSUIBitmapManager", cTSUIBitmapManager::kPrimaryVTable, &OwnVTable<cTSUIBitmapManager, 0>},
    {"cTSUIBitmapManager+8", cTSUIBitmapManager::kFactoryVTable, &OwnVTable<cTSUIBitmapManager, 8>},
    {"cTSUIScriptDelayedBufferLoader", cTSUIScriptDelayedBufferLoader::kTargetVTable, &LoaderTargetVTable},
    {"cTSUIScriptDelayedBufferLoader+4", cTSUIScriptDelayedBufferLoader::kRefCountVTable, &LoaderRefCountVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the log ----

enum Ev : uint32_t {
    evCall = 0x100, // fake id, slot, then the call's words
    evNote = 0x200,
};
std::vector<uint32_t> gLog;

void *gManager = nullptr; // the objects under test, for normalising pointers into them
void *gLoader = nullptr;
std::vector<const uint8_t *> gLoaders; // every loader a transient buffer was given, in order
constexpr uint32_t kManagerTag = 0x1b000000, kLoaderTag = 0x1a000000;

// The fakes: every kind is this record. Pointers into one are logged by its id and the offset.
struct Fk {
    void **vt;
    uint32_t id;
    int32_t refs;
    int32_t rect[4];
    uint32_t width, height, format, bits;
    uint32_t lockOk, initOk;
    uint32_t stride;
    void *pixels;
    int32_t size[2];
    void *target;
    bool targetHeld;
    uint32_t pad[8];
    void *table[128];
};
enum Id : uint32_t {
    idFramework = 1, idScript, idDraw, idManager, idSegment, idCom, idTransient, idView, idPersist, idRemembered,
    idString, idDestination, idResource, idImage, idCopy, idCount
};
Fk gFk[idCount];

uint32_t Norm(const void *p)
{
    const auto w = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
    if (!p) return 0;
    for (const Fk &f : gFk)
        if (f.id && p >= &f && p < &f + 1) return 0xfa000000 | (f.id << 12) | uint32_t(reinterpret_cast<const uint8_t *>(p) - reinterpret_cast<const uint8_t *>(&f));
    if (gManager && p >= gManager && p < static_cast<const uint8_t *>(gManager) + 0x34)
        return kManagerTag | uint32_t(static_cast<const uint8_t *>(p) - static_cast<const uint8_t *>(gManager));
    for (size_t i = gLoaders.size(); i-- > 0;)
        if (p >= gLoaders[i] && p < gLoaders[i] + 0x2c)
            return kLoaderTag | uint32_t(i + 1) << 8 | uint32_t(static_cast<const uint8_t *>(p) - gLoaders[i]);
    if (gLoader && p >= gLoader && p < static_cast<const uint8_t *>(gLoader) + 0x2c)
        return kLoaderTag | uint32_t(static_cast<const uint8_t *>(p) - static_cast<const uint8_t *>(gLoader));
    return w;
}

void Log(const Fk *self, unsigned slot, std::initializer_list<uint32_t> words = {})
{
    gLog.push_back(evCall);
    gLog.push_back(self ? self->id : 0);
    gLog.push_back(slot);
    for (uint32_t w : words) gLog.push_back(w);
    gLog.push_back(0xe0e0e0e0);
}
uint32_t Word(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

// The world's configuration (a case changes it; both sides see the same).
struct Config {
    bool serviceKnown;     // the framework answers the UI script service and the draw system
    bool framework;        // there is a framework at all
    bool segmentFound;     // FindSegmentWithKey: found
    bool segmentObject;    // ... and writes the segment (counted)
    bool transientAvail;   // the COM registry has a transient buffer
    bool copyAvail;        // ... and a stock buffer
    bool persistKnown;     // the persist system remembers a size
    uint32_t rememberedW, rememberedH;
    uint32_t viewW, viewH, probeLock;
    bool stringFound;
    bool resourceFound;    // GetResource: found
    uint32_t imageFormat;
    uint32_t imageLeft, imageTop, imageRight, imageBottom;
    bool copyInit, copyLock, imageLock;
    uint32_t transientRefs; // the transient buffer's count when the registry hands it out (and the count a tick sees)
};
Config gCfg;

template <unsigned S> uint32_t __fastcall Unexpected(Fk *self, void *)
{
    Log(self, 1000 + S);
    return 0;
}

uint32_t __fastcall AddRef(Fk *self, void *)
{
    Log(self, 1);
    return ++self->refs;
}
void ReleaseTarget();
uint32_t __fastcall Release(Fk *self, void *)
{
    Log(self, 2);
    const int32_t r = --self->refs;
    if (r == 0 && self->id == idTransient) ReleaseTarget();
    return r;
}

// the framework
uint32_t __fastcall FwSystem(Fk *self, void *, uint32_t service, uint32_t iid, void **out)
{
    Log(self, 5, {service, iid});
    *out = nullptr;
    if (!gCfg.serviceKnown) return 0;
    if (service == cGZUIScriptService::kServiceId) *out = &gFk[idScript];
    else if (service == cIGZDrawSystem::kServiceId) *out = &gFk[idDraw];
    else return 0;
    ++static_cast<Fk *>(*out)->refs;
    return 1;
}
uint32_t __fastcall ScriptSetContext(Fk *self, void *, void *context)
{
    Log(self, 10, {Norm(context)});
    return 0;
}
uint32_t __fastcall DrawAdd(Fk *self, void *, void *buffer)
{
    Log(self, 9, {Norm(buffer)});
    return 0;
}
uint32_t __fastcall DrawRemove(Fk *self, void *, void *buffer)
{
    Log(self, 10, {Norm(buffer)});
    return 0;
}

// the COM registry
uint32_t __fastcall ComGetClassObject(Fk *self, void *, uint32_t classId, uint32_t iid, void **out)
{
    Log(self, 3, {classId, iid});
    *out = nullptr;
    if (classId == cGZTransientBuffer::kClassId && gCfg.transientAvail) {
        *out = &gFk[idTransient];
        gFk[idTransient].refs = int32_t(gCfg.transientRefs);
        gFk[idTransient].target = nullptr;
        gFk[idTransient].targetHeld = false;
        return 1;
    }
    if (classId == cGZBuffer::kClassId && gCfg.copyAvail) {
        *out = &gFk[idCopy];
        ++gFk[idCopy].refs;
        return 1;
    }
    return 0;
}
void *__cdecl StandCom()
{
    gLog.push_back(evNote + 1);
    return &gFk[idCom];
}

// the persist resource manager
uint32_t __fastcall RmGetResource(Fk *self, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t flags,
                                  uint32_t reserved)
{
    Log(self, 3, {key[0], key[1], key[2], key[3], iid, flags, reserved});
    *out = nullptr;
    if (!gCfg.resourceFound) return 0;
    *out = &gFk[idResource];
    ++gFk[idResource].refs;
    return 1;
}
uint32_t __fastcall RmGetPrivate(Fk *self, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t flags,
                                 uint32_t reserved)
{
    Log(self, 5, {key[0], key[1], key[2], key[3], iid, flags, reserved});
    *out = nullptr;
    if (!gCfg.stringFound) return 0;
    *out = &gFk[idString];
    ++gFk[idString].refs;
    return 1;
}
uint32_t __fastcall RmFindSegment(Fk *self, void *, const uint32_t *key, void **out)
{
    Log(self, 34, {key[0], key[1], key[2], key[3]});
    if (gCfg.segmentFound && gCfg.segmentObject) {
        *out = &gFk[idSegment];
        ++gFk[idSegment].refs;
    }
    return gCfg.segmentFound;
}

// the persist system
uint32_t __fastcall PsGetCached(Fk *self, void *, uint32_t group, const uint32_t *key, void **out)
{
    Log(self, 58, {group, key[0], key[1], key[2], key[3]});
    if (!gCfg.persistKnown) return 0;
    gFk[idRemembered].size[0] = int32_t(gCfg.rememberedW);
    gFk[idRemembered].size[1] = int32_t(gCfg.rememberedH);
    *out = &gFk[idRemembered];
    ++gFk[idRemembered].refs;
    return 1;
}
uint32_t __fastcall PsNote(Fk *self, void *, uint32_t group, const uint32_t *key, uint32_t value)
{
    const int32_t *size = reinterpret_cast<cIGZVariant *>(value)->GetSint32Array();
    Log(self, 59, {group, key[0], key[1], key[2], key[3], uint32_t(size[0]), uint32_t(size[1])});
    return 0;
}
int32_t *__fastcall VariantSint32Array(Fk *self, void *)
{
    Log(self, 110);
    return self->size;
}

// the transient buffer
void *__fastcall TbGetBuffer(Fk *self, void *)
{
    Log(self, 3);
    return &gFk[idView];
}
void __fastcall TbSetMemory(Fk *self, void *, void *pixels, uint32_t stride, uint32_t width, uint32_t height,
                            uint32_t format, void *owner)
{
    Log(self, 4, {Norm(pixels), stride, width, height, format, Norm(owner)});
}
void __fastcall TbSetTarget(Fk *self, void *, void *target)
{
    if (target) gLoaders.push_back(static_cast<const uint8_t *>(target)); // one per call: independent of address reuse
    Log(self, 7, {Norm(target)});
    self->target = target;
    gLoader = target;
    if (target) {
        using Fn = uint32_t(__thiscall *)(void *);
        void *const *vt = *static_cast<void *const *const *>(target);
        reinterpret_cast<Fn>(vt[1])(target); // the buffer holds its target
        self->targetHeld = true;
    }
}
void *__fastcall TbGetTarget(Fk *self, void *)
{
    Log(self, 8);
    return self->target;
}
void ReleaseTarget()
{
    Fk &t = gFk[idTransient];
    if (t.targetHeld && t.target) {
        t.targetHeld = false;
        using Fn = uint32_t(__thiscall *)(void *);
        void *const *vt = *static_cast<void *const *const *>(t.target);
        reinterpret_cast<Fn>(vt[2])(t.target);
    }
}

// buffers (the view, the image, the stock buffer)
uint32_t __fastcall BufInit(Fk *self, void *, uint32_t w, uint32_t h, uint32_t format, uint32_t bits)
{
    Log(self, 3, {w, h, format, bits});
    return self->initOk;
}
uint32_t __fastcall BufLock(Fk *self, void *, uint32_t flags)
{
    Log(self, 6, {flags});
    return self->lockOk;
}
uint32_t __fastcall BufUnlock(Fk *self, void *, uint32_t flags)
{
    Log(self, 7, {flags});
    return 1;
}
uint32_t __fastcall BufWidth(Fk *self, void *)
{
    Log(self, 9);
    return self->width;
}
uint32_t __fastcall BufHeight(Fk *self, void *)
{
    Log(self, 10);
    return self->height;
}
const int32_t *__fastcall BufBounds(Fk *self, void *)
{
    Log(self, 12);
    return self->rect;
}
cGZColorType *__fastcall BufNative(Fk *self, void *, cGZColorType *out)
{
    Log(self, 15);
    out->format = self->format;
    out->bits = self->bits;
    return out;
}
uint32_t __fastcall BufFill(Fk *self, void *, uint32_t value, const void *clip)
{
    Log(self, 18, {value, Norm(clip)});
    return 1;
}
uint32_t __fastcall BufDrawLine(Fk *self, void *, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t colour,
                                uint32_t thickness)
{
    Log(self, 28, {x0, y0, x1, y1, colour, thickness});
    return 1;
}
uint32_t __fastcall BufBlt(Fk *self, void *, void *source, const int32_t *from, const int32_t *to, void *extra)
{
    Log(self, 29, {Norm(source), Norm(from), Norm(to), Norm(extra)});
    return 1;
}
uint32_t __fastcall BufConvert(Fk *self, void *, uint32_t r, uint32_t g, uint32_t b)
{
    Log(self, 30, {r & 0xff, g & 0xff, b & 0xff});
    return 0xc0000000 | (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff);
}
void *__fastcall BufBits(Fk *self, void *)
{
    Log(self, 34);
    return self->pixels;
}
uint32_t __fastcall BufStride(Fk *self, void *)
{
    Log(self, 35);
    return self->stride;
}

// strings and the image resource
uint32_t __fastcall StringAssign(Fk *self, void *, void *other)
{
    Log(self, 16, {Norm(other)});
    return 0;
}
void *__fastcall ResourceGetImage(Fk *self, void *)
{
    Log(self, 3);
    return &gFk[idImage];
}

template <size_t... Slots> void FillUnexpected(Fk &f, std::index_sequence<Slots...>)
{
    ((f.table[Slots] = reinterpret_cast<void *>(&Unexpected<unsigned(Slots)>)), ...);
}

void Reset(Fk &f, uint32_t id)
{
    std::memset(&f, 0, sizeof(f));
    f.id = id;
    f.vt = f.table;
    FillUnexpected(f, std::make_index_sequence<128>());
    f.table[1] = reinterpret_cast<void *>(&AddRef);
    f.table[2] = reinterpret_cast<void *>(&Release);
    f.refs = 1;
}

void BuildWorld(const Config &cfg)
{
    gCfg = cfg;
    gLog.clear();
    gLog.reserve(1 << 14);
    gManager = nullptr;
    gLoader = nullptr;
    gLoaders.clear();
    for (unsigned i = 1; i < idCount; ++i) Reset(gFk[i], i);
    gFk[idFramework].table[5] = reinterpret_cast<void *>(&FwSystem);
    gFk[idScript].table[10] = reinterpret_cast<void *>(&ScriptSetContext);
    gFk[idDraw].table[9] = reinterpret_cast<void *>(&DrawAdd);
    gFk[idDraw].table[10] = reinterpret_cast<void *>(&DrawRemove);
    gFk[idCom].table[3] = reinterpret_cast<void *>(&ComGetClassObject);
    gFk[idManager].table[3] = reinterpret_cast<void *>(&RmGetResource);
    gFk[idManager].table[5] = reinterpret_cast<void *>(&RmGetPrivate);
    gFk[idManager].table[34] = reinterpret_cast<void *>(&RmFindSegment);
    gFk[idPersist].table[58] = reinterpret_cast<void *>(&PsGetCached);
    gFk[idPersist].table[59] = reinterpret_cast<void *>(&PsNote);
    gFk[idRemembered].table[110] = reinterpret_cast<void *>(&VariantSint32Array);
    Fk &t = gFk[idTransient];
    t.table[3] = reinterpret_cast<void *>(&TbGetBuffer);
    t.table[4] = reinterpret_cast<void *>(&TbSetMemory);
    t.table[7] = reinterpret_cast<void *>(&TbSetTarget);
    t.table[8] = reinterpret_cast<void *>(&TbGetTarget);
    for (uint32_t id : {uint32_t(idView), uint32_t(idImage), uint32_t(idCopy)}) {
        Fk &b = gFk[id];
        b.table[3] = reinterpret_cast<void *>(&BufInit);
        b.table[6] = reinterpret_cast<void *>(&BufLock);
        b.table[7] = reinterpret_cast<void *>(&BufUnlock);
        b.table[9] = reinterpret_cast<void *>(&BufWidth);
        b.table[10] = reinterpret_cast<void *>(&BufHeight);
        b.table[12] = reinterpret_cast<void *>(&BufBounds);
        b.table[15] = reinterpret_cast<void *>(&BufNative);
        b.table[18] = reinterpret_cast<void *>(&BufFill);
        b.table[28] = reinterpret_cast<void *>(&BufDrawLine);
        b.table[29] = reinterpret_cast<void *>(&BufBlt);
        b.table[30] = reinterpret_cast<void *>(&BufConvert);
        b.table[34] = reinterpret_cast<void *>(&BufBits);
        b.table[35] = reinterpret_cast<void *>(&BufStride);
        b.lockOk = 1;
        b.initOk = 1;
        b.width = 0x11 + id;
        b.height = 0x21 + id;
        b.format = 9;
        b.bits = 0x20;
        b.stride = 0x100 * id;
        b.pixels = reinterpret_cast<void *>(uintptr_t(0x70000000) + 0x1000 * id);
        b.rect[2] = int32_t(b.width);
        b.rect[3] = int32_t(b.height);
    }
    gFk[idView].width = cfg.viewW;
    gFk[idView].height = cfg.viewH;
    gFk[idView].lockOk = cfg.probeLock;
    gFk[idImage].format = cfg.imageFormat;
    gFk[idImage].rect[0] = int32_t(cfg.imageLeft);
    gFk[idImage].rect[1] = int32_t(cfg.imageTop);
    gFk[idImage].rect[2] = int32_t(cfg.imageRight);
    gFk[idImage].rect[3] = int32_t(cfg.imageBottom);
    gFk[idImage].width = cfg.imageRight - cfg.imageLeft;
    gFk[idImage].height = cfg.imageBottom - cfg.imageTop;
    gFk[idImage].lockOk = cfg.imageLock;
    gFk[idCopy].initOk = cfg.copyInit;
    gFk[idCopy].lockOk = cfg.copyLock;
    gFk[idString].table[16] = reinterpret_cast<void *>(&StringAssign);
    gFk[idDestination].table[16] = reinterpret_cast<void *>(&StringAssign);
    gFk[idResource].table[3] = reinterpret_cast<void *>(&ResourceGetImage);
    gFk[idString].refs = 1;
}

// The game's cells the fakes sit in, and the stand-in for GZCOM; restored on the way out.
struct WorldCells {
    void **framework, **manager, **persist;
    void *savedFramework, *savedManager, *savedPersist;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    explicit WorldCells(difftest::Context &ctx)
        : framework(ctx.image.At<void *>(0x10c9378)), manager(ctx.image.At<void *>(0x10cc2d8)),
          persist(ctx.image.At<void *>(0x10faf6c)), savedFramework(*framework), savedManager(*manager),
          savedPersist(*persist)
    {
    }
    // The cells for one side (both sides have the same cells; the pointers are the fakes').
    void Set(bool withFramework)
    {
        *framework = withFramework ? &gFk[idFramework] : nullptr;
        *manager = &gFk[idManager];
        *persist = &gFk[idPersist];
    }
    ~WorldCells()
    {
        *framework = savedFramework;
        *manager = savedManager;
        *persist = savedPersist;
    }
};

template <class R, class... A> R Slot(void *obj, uint32_t face, unsigned slot, A... args)
{
    uint8_t *const f = static_cast<uint8_t *>(obj) + face;
    void *const *vt = *static_cast<void *const *const *>(static_cast<void *>(f));
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(vt[slot])(f, args...);
}

Key MakeKey(uint32_t n) { return Key{0x1000 + n, 0x2000 + n * 3, 0x3000 + n * 5, 0x4000 + n * 7}; }

Config RandomConfig(std::mt19937 &rng)
{
    Config c{};
    c.framework = (rng() % 8) != 0;
    c.serviceKnown = (rng() % 6) != 0;
    c.segmentFound = rng() & 1;
    c.segmentObject = rng() & 1;
    c.transientAvail = (rng() % 5) != 0;
    c.copyAvail = (rng() % 4) != 0;
    c.persistKnown = rng() & 1;
    c.rememberedW = rng() % 600;
    c.rememberedH = rng() % 600;
    c.viewW = rng() % 600;
    c.viewH = rng() % 600;
    c.probeLock = rng() & 1;
    c.stringFound = rng() & 1;
    c.resourceFound = (rng() % 4) != 0;
    c.imageFormat = (rng() & 1) ? 9 : (rng() % 14);
    c.imageLeft = rng() % 8;
    c.imageTop = rng() % 8;
    c.imageRight = c.imageLeft + rng() % 300;
    c.imageBottom = c.imageTop + rng() % 300;
    c.copyInit = (rng() % 4) != 0;
    c.copyLock = (rng() % 4) != 0;
    c.imageLock = (rng() % 4) != 0;
    c.transientRefs = 1 + rng() % 2;
    // The original's conversion path uses the stock buffer class without a null check; the registry always has it
    // (narrowing: that crash is no reachable game state).
    if (c.resourceFound && c.imageFormat != 9) c.copyAvail = true;
    return c;
}

void CompareLogs(difftest::Context &ctx, const char *what, int trial, const std::vector<uint32_t> &a,
                 const std::vector<uint32_t> &b)
{
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s trial %d: logs differ at word %zu (%zu vs %zu words): original 0x%x, ours 0x%x", what, trial, i,
             a.size(), b.size(), i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u);
    for (size_t k = i > 12 ? i - 12 : 0; k < i + 3; ++k)
        ctx.Fail("   [%zu] 0x%08x | 0x%08x", k, k < a.size() ? a[k] : 0u, k < b.size() ? b[k] : 0u);
}

// The manager's state, as words: its list (keys and which fake buffer) and its count.
void Observe(const cTSUIBitmapManager *m, std::vector<uint32_t> &out)
{
    out.push_back(evNote);
    out.push_back(m->mRefCount);
    out.push_back(uint32_t(m->mBuffers.size()));
    for (const auto &e : m->mBuffers) {
        for (uint32_t w : reinterpret_cast<const uint32_t(&)[4]>(e.mKey)) out.push_back(w);
        out.push_back(Norm(e.mBuffer));
    }
    // The loader the transient buffer holds: the size the manager gave it.
    const Fk &transient = gFk[idTransient];
    if (transient.targetHeld && transient.target) {
        const auto *const loader = static_cast<const cTSUIScriptDelayedBufferLoader *>(transient.target);
        out.push_back(loader->mWidth);
        out.push_back(loader->mHeight);
        out.push_back(loader->mRefCount);
    }
}

} // namespace

// ---- the manager ----

DIFF_TEST(UIBitmapManager_Factory, 0x724926)
{
    svcfx::AllocatorScope allocScope;
    auto original = ctx.Original<void *(__cdecl *)()>(0x724926);
    size_t sizes[2][32]{};
    size_t counts[2]{};
    for (int trial = 0; trial < 3; ++trial) {
        void *objects[2];
        {
            objects[0] = original();
        }
        objects[1] = cTSUIBitmapManagerAdapters::Create();
        ++ctx.cases;
        if (!objects[0] || !objects[1]) {
            ctx.Fail("trial %d: a factory made nothing", trial);
            return;
        }
        for (uint32_t face : {0u, 8u}) {
            if (!vtpair::Same(shape::Word(objects[0], face), shape::Word(objects[1], face)))
                ctx.Fail("trial %d: face +%u vtable 0x%08x vs 0x%08x", trial, face, shape::Word(objects[0], face),
                         shape::Word(objects[1], face));
        }
        const auto *o = static_cast<const cTSUIBitmapManager *>(objects[0]);
        const auto *n = static_cast<const cTSUIBitmapManager *>(objects[1]);
        if (o->mRefCount != n->mRefCount) ctx.Fail("trial %d: count %u vs %u", trial, o->mRefCount, n->mRefCount);
        if (o->mBuffers.size() != n->mBuffers.size()) ctx.Fail("trial %d: list sizes differ", trial);
        if (o->mUnknownStrings.size() != n->mUnknownStrings.size()) ctx.Fail("trial %d: map sizes differ", trial);

        // The deleting destructor (slot 6) with flags 1 (delete) and 0 (destroy only).
        for (int side = 0; side < 2; ++side) {
            difftest::FreeRecorder rec;
            void *const r = Slot<void *>(objects[side], 0, 6, 1u);
            rec.Stop();
            if (r != objects[side]) ctx.Fail("trial %d side %d: deleting destructor returned another block", trial, side);
            counts[side] = rec.SortedSizes(sizes[side], 32);
        }
        // The standard-library blocks (the hash map's head node and bucket array) have the size of the library
        // each build uses; the game's own blocks (the list head and the object) are what must match.
        size_t own[2][32]{};
        size_t ownCount[2]{};
        for (int side = 0; side < 2; ++side)
            for (size_t i = 0; i < counts[side]; ++i)
                if (sizes[side][i] == 28 || sizes[side][i] == sizeof(cTSUIBitmapManager)) own[side][ownCount[side]++] = sizes[side][i];
        if (counts[0] != counts[1] || ownCount[0] != 2 || ownCount[0] != ownCount[1] ||
            std::memcmp(own[0], own[1], ownCount[0] * sizeof(size_t)) != 0)
        {
            ctx.Fail("trial %d: freed block sizes differ (%zu vs %zu frees)", trial, counts[0], counts[1]);
            for (int side = 0; side < 2; ++side)
                for (size_t i = 0; i < counts[side]; ++i) ctx.Fail("  side %d free %zu: %zu", side, i, sizes[side][i]);
        }
    }
}

DIFF_TEST(UIBitmapManager_Script, 0x724d07)
{
    svcfx::AllocatorScope allocScope;
    WorldCells cells(ctx);
    auto original = ctx.Original<void *(__cdecl *)()>(0x724926);
    std::mt19937 rng(0x724d07);
    for (int trial = 0; trial < 400; ++trial) {
        const Config cfg = RandomConfig(rng);
        std::vector<uint32_t> ops;
        const int count = 3 + int(rng() % 10);
        for (int i = 0; i < count; ++i) ops.push_back(rng());
        std::vector<uint32_t> logs[2];
        for (int side = 0; side < 2; ++side) {
            void *const object = side == 0 ? original() : cTSUIBitmapManagerAdapters::Create();
            if (!object) {
                ctx.Fail("script trial %d: a factory made nothing", trial);
                return;
            }
            BuildWorld(cfg);
            cells.Set(cfg.framework);
            gManager = object;
            auto *const manager = static_cast<cTSUIBitmapManager *>(object);
            for (uint32_t op : ops) {
                const Key key = MakeKey(op >> 8 & 3);
                switch (op % 9) {
                case 0:
                case 1: {
                    void *const r = Slot<void *>(object, 8, 3, &key);
                    gLog.push_back(evNote + 2), gLog.push_back(Norm(r));
                    break;
                }
                case 2: {
                    const bool r = Slot<bool>(object, 8, 4, &key, static_cast<void *>(&gFk[idDestination]));
                    gLog.push_back(evNote + 3), gLog.push_back(r);
                    break;
                }
                case 3: {
                    void *const r = Slot<void *>(object, 8, 5, &key);
                    gLog.push_back(evNote + 4), gLog.push_back(Norm(r));
                    break;
                }
                case 4: {
                    const bool r = Slot<bool>(object, 0, 3);
                    gLog.push_back(evNote + 5), gLog.push_back(r);
                    break;
                }
                case 5: {
                    const bool r = Slot<bool>(object, 0, 5, uint32_t(op >> 12) * (op & 0x100 ? 10 : 1));
                    gLog.push_back(evNote + 6), gLog.push_back(r);
                    break;
                }
                case 6: {
                    const bool r = Slot<bool>(object, 0, 4);
                    gLog.push_back(evNote + 7), gLog.push_back(r);
                    break;
                }
                case 7: {
                    const uint32_t iid = (op >> 8 & 1) ? cIGZUIScriptServiceResourceFactory::kIid : (op >> 9 & 1) ? 1 : 0x1234;
                    void *out = reinterpret_cast<void *>(0x55555555);
                    // One query in eight passes no destination: it is refused whatever the id.
                    void **const destination = (op >> 13 & 7) == 0 ? nullptr : &out;
                    const bool r = Slot<bool>(object, op >> 10 & 1 ? 8 : 0, 0, iid, destination);
                    gLog.push_back(evNote + 8), gLog.push_back(r), gLog.push_back(Norm(out));
                    break;
                }
                default: {
                    // Two AddRefs then a Release: the count never reaches the delete-at-one case.
                    const uint32_t a = Slot<uint32_t>(object, op >> 8 & 1 ? 8 : 0, 1);
                    Slot<uint32_t>(object, op >> 11 & 1 ? 8 : 0, 1);
                    const uint32_t r = Slot<uint32_t>(object, op >> 9 & 1 ? 8 : 0, 2);
                    gLog.push_back(evNote + 9), gLog.push_back(a), gLog.push_back(r);
                    break;
                }
                }
                Observe(manager, gLog);
            }
            // Let the buffers go and destroy the object, as the game does.
            Slot<bool>(object, 0, 4);
            Slot<void *>(object, 0, 6, 1u);
            logs[side] = gLog;
            gManager = nullptr;
        }
        ++ctx.cases;
        CompareLogs(ctx, "script", trial, logs[0], logs[1]);
    }
}

// ---- the loader ----

namespace {
void ObserveLoader(const cTSUIScriptDelayedBufferLoader *l, std::vector<uint32_t> &out)
{
    out.push_back(evNote + 20);
    out.push_back(l->mRefCount);
    out.push_back(Norm(l->mImage));
    out.push_back(l->mWidth);
    out.push_back(l->mHeight);
    out.push_back(l->mShutDown);
    for (uint32_t w : reinterpret_cast<const uint32_t(&)[4]>(l->mImageKey)) out.push_back(w);
}
} // namespace

DIFF_TEST(UIScriptDelayedBufferLoader_Slots, 0x724d73)
{
    svcfx::AllocatorScope allocScope;
    WorldCells cells(ctx);
    using Ctor = void *(__thiscall *)(void *, const Key *);
    auto originalCtor = ctx.Original<Ctor>(0x724730);
    using Dtor = void(__thiscall *)(void *);
    auto originalDtor = ctx.Original<Dtor>(0x7247b9);
    std::mt19937 rng(0x724d73);
    for (int trial = 0; trial < 600; ++trial) {
        const Config cfg = RandomConfig(rng);
        const uint32_t seed = rng();
        std::vector<uint32_t> logs[2];
        size_t freed[2][2]{};
        for (int side = 0; side < 2; ++side) {
            BuildWorld(cfg);
            cells.Set(cfg.framework);
            std::mt19937 script(seed);
            alignas(8) uint8_t block[0x30];
            std::memset(block, 0xa5, sizeof(block));
            const Key key = MakeKey(script() & 7);
            void *object;
            if (side == 0) {
                object = originalCtor(block, &key);
            } else {
                object = ::new (block) cTSUIScriptDelayedBufferLoader(key);
            }
            gLoader = object;
            auto *const loader = static_cast<cTSUIScriptDelayedBufferLoader *>(object);
            Slot<uint32_t>(object, 0, 1); // the test's own reference: no Release below reaches the delete
            ObserveLoader(loader, gLog);
            // QueryInterface through both faces, then the transient buffer's calls.
            for (uint32_t iid : {1u, 0x8cf55d46u, 0x1234u}) {
                void *out = reinterpret_cast<void *>(0x55555555);
                const bool r = Slot<bool>(object, 0, 0, iid, &out);
                gLog.push_back(evNote + 21), gLog.push_back(r), gLog.push_back(Norm(out));
                Slot<uint32_t>(object, 0, 2);
            }
            const unsigned steps = 1 + script() % 5;
            for (unsigned i = 0; i < steps; ++i) {
                switch (script() % 6) {
                case 5: loader->SetSize(script() % 40, script() % 40); break; // the manager's size, before the image is drawn
                case 0: Slot<void>(object, 0, 3, static_cast<void *>(&gFk[idTransient])); break; // Attach
                case 1: Slot<void>(object, 0, 4, static_cast<void *>(&gFk[idTransient])); break; // Detach
                default: {
                    const bool r = Slot<bool>(object, 0, 5, static_cast<void *>(&gFk[idTransient])); // Realize
                    gLog.push_back(evNote + 22), gLog.push_back(r);
                    if (r && (script() & 1)) Slot<void>(object, 0, 6, static_cast<void *>(&gFk[idTransient])); // Commit
                    break;
                }
                }
                ObserveLoader(loader, gLog);
            }
            // The destructor: the image goes; the number of frees (an image held, or not) is the same.
            difftest::FreeRecorder rec;
            if (side == 0) originalDtor(object);
            else loader->cTSUIScriptDelayedBufferLoader::~cTSUIScriptDelayedBufferLoader();
            rec.Stop();
            size_t sizes[8]{};
            freed[side][0] = rec.SortedSizes(sizes, 8);
            logs[side] = gLog;
            gLoader = nullptr;
        }
        ++ctx.cases;
        CompareLogs(ctx, "loader", trial, logs[0], logs[1]);
        if (freed[0][0] != freed[1][0]) ctx.Fail("loader trial %d: frees differ", trial);
    }
}

DIFF_TEST(UIScriptServiceRefs, 0x5c7444)
{
    WorldCells cells(ctx);
    using Fn = ScopedRef *(__fastcall *)(ScopedRef *);
    auto original = ctx.Original<Fn>(0x5c7444);
    auto originalDraw = ctx.Original<Fn>(0x6754b3);
    std::mt19937 rng(0x5c7444);
    for (int trial = 0; trial < 40; ++trial) {
        const Config cfg = RandomConfig(rng);
        for (int which = 0; which < 2; ++which) {
            std::vector<uint32_t> logs[2];
            uint32_t results[2][2]{};
            for (int side = 0; side < 2; ++side) {
                BuildWorld(cfg);
                cells.Set(cfg.framework);
                ScopedRef ref;
                ref.mObject = reinterpret_cast<void *>(0x5a5a5a5a);
                ScopedRef *r;
                if (which == 0) r = side == 0 ? original(&ref) : AcquireUIScriptService(&ref);
                else r = side == 0 ? originalDraw(&ref) : AcquireDrawSystem(&ref);
                results[side][0] = r == &ref;
                results[side][1] = Norm(ref.mObject);
                logs[side] = gLog;
            }
            ++ctx.cases;
            CompareLogs(ctx, which ? "draw system ref" : "script service ref", trial, logs[0], logs[1]);
            if (results[0][0] != results[1][0] || results[0][1] != results[1][1])
                ctx.Fail("service ref %d trial %d: results differ", which, trial);
        }
    }
}
