// Differential tests for nTSSG::cBlurredRenderTarget (lane 261124l, scenegraph SG-LIGHT): src/sg/cBlurredRenderTarget.h.
//
// RVAs this file verifies: the constructor 0x3c9ed0, QueryInterface 0x3cab40, Render 0x3cab70, Create 0x3ca5e0, Reset
// 0x3cadc0, SetRadius 0x3cace0, the deleting destructor 0x3ca010 (the destructor 0x3c9f90), the two drawing helpers
// DrawBlurToTexture 0x3ca190 and DrawBlurToTarget 0x3ca030 (and through the vtable the shared slots it is not claimed
// for: AddRef 0x148fb0, Release 0x2c1170, BeginPass 0x300a0).
//
// Each seed runs a sequence of calls on one object and records everything: every slot's result, every call the object
// and the helpers make on their fakes with its arguments, and the object's words (and its brush's) after each call. Two
// routes, compared:
//   0: the game's code (game new, the constructor 0x3c9ed0, every slot through the game's vtable 0xdbfb4c, the helpers
//      at their RVAs);
//   1: ours (game new, cBlurredRenderTargetAdapters::Construct, every slot through our vtable, our helpers).
// The brushes Create makes are real on both sides (the original's 0x3c9e50 with the game's vtable, ours); the record
// notes their words, not their code (tests/sg_blur_brush.cpp verifies them). The end is the last Release, recorded by a
// shape::DeleteRecorder (the object, its brush).
//
// The fakes, each after its real producer:
//   - the director (GZCOM 0x1ae18d, stood in on both sides) answers GetClassObject (cIGZCOM slot 3)
//     for the render target class 0x2b96cc2b with a render target fake (nGZSceneGraph::cRenderTargetTexture's slots: 0
//     QueryInterface for 0xb96cc22, 1/2 counted, 6 IsCreated, 8 GetDeviceTexture, 9 Create, 12 SetAsTargets);
//   - their device textures (cITextureBase: 17 GetWidth, 18 GetHeight);
//   - the texture manager (cTextureManager's slots 18 AddRefId, 19 ReleaseId, 20 Add, 23 GetTexture), planted in the
//     cache 0x10f8f94 that both sides' TextureManager reads;
//   - the device (GetCurrentDeviceCached 0x18ae40 stood in; cDeviceDX's 20 GetStateConst, 27 Clear);
//   - the 2D renderer (GetDraw2DCached 0x18c000 stood in; cDraw2D's 15 SetMaterial, 18 PushClip, 19 PopClip, 21
//     FillRect);
//   - the pass (nGZSceneGraph::Pass, its fields as the display list sets them): the handle texture's slot 12, the device
//     state's 12 ApplyStateCommand and 25 SetProjection, the items' variants' slot 11 Draw;
//   - the shadow renderer DrawBlurToTarget is handed (nTSSG's render target manager: 7 GetTextureId, 9 GetRect).
//
// Masked (a narrowing): the viewport command's words +0x18 / +0x1c (the original never writes them: its stack as it was;
// ours zero), and the pad byte between each command's id and size.
#include "vt_pairs.h"
#include "code_patch.h"
#include "difftest.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/RenderStates.h"
#include "rz/StaticGetters.h"
#include "sg/cBlurredRenderTarget.h"
#include "sg/cDisplayList.h"
#include "sg/cRenderTargetTexture.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using nGZSceneGraph::DrawItem;
using nGZSceneGraph::Pass;
using nTSSG::cBlurredRenderTarget;

namespace {

constexpr uint32_t kGameVTable = 0xdbfb4c;
constexpr uint32_t kGameSlots[9] = {0x3cab40, 0x148fb0, 0x2c1170, 0x300a0, 0x3cab70, 0x3ca010, 0x3ca5e0, 0x3cadc0, 0x3cace0};

std::vector<std::string> *gRecord;
shape::DeleteRecorder *gDeletes;

void Note(const char *fmt, ...)
{
    char buffer[400];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    gRecord->emplace_back(buffer);
}

#define FN(f) reinterpret_cast<void *>(&f)

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

uint32_t Word(const void *object, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(object) + offset, 4);
    return w;
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *p) { ::operator delete(p); }

// ---- counted, named fakes ----
struct FakeBase {
    void *const *vtable;
    char name[12];
    int refs;
};

uint32_t __fastcall FakeAddRef(FakeBase *self, void *)
{
    Note("%s.AddRef -> %d", self->name, self->refs + 1);
    return uint32_t(++self->refs);
}
uint32_t __fastcall FakeRelease(FakeBase *self, void *)
{
    Note("%s.Release -> %d", self->name, self->refs - 1);
    return uint32_t(--self->refs);
}
void __fastcall FakeTrap(FakeBase *self, void *) { Note("%s: an unexpected slot", self ? self->name : "?"); }

void SetName(FakeBase *fake, void *const *vtable, const char *format, int index = 0)
{
    fake->vtable = vtable;
    std::snprintf(fake->name, sizeof(fake->name), format, index);
    fake->refs = 0;
}

// What the fakes answer, drawn by the sequence before each call.
struct Script {
    bool created;       // a render target's Create succeeds
    bool exactSize;     // its device texture is the size asked for
    uint32_t targetId;  // the renderer's GetTextureId
    int32_t rect[4];    // the renderer's GetRect
    uint32_t addIdBase; // the manager's Add answers
    uint32_t addNone;   // bit n: the n-th Add since the script was drawn answers -1 (so one target alone can fail)
    uint32_t addCalls;  // the Adds since the script was drawn
};
Script gScript;

// The device textures (17 GetWidth, 18 GetHeight).
struct FakeDeviceTexture : FakeBase {
    uint32_t width, height;
};
uint32_t __fastcall FakeGetWidth(FakeDeviceTexture *self, void *, uint32_t level)
{
    Note("%s.GetWidth %u -> %u", self->name, level, self->width);
    return self->width;
}
uint32_t __fastcall FakeGetHeight(FakeDeviceTexture *self, void *, uint32_t level)
{
    Note("%s.GetHeight %u -> %u", self->name, level, self->height);
    return self->height;
}

// The render targets.
struct FakeTarget : FakeBase {
    uint32_t created;
    FakeDeviceTexture device;
};
constexpr int kTargets = 24;
FakeTarget gTargets[kTargets];
int gNextTarget;

const char *Name(const void *object)
{
    if (!object) return "null";
    for (const FakeTarget &t : gTargets)
        if (object == &t) return t.name;
    return static_cast<const FakeBase *>(object)->name;
}

bool __fastcall FakeTargetQuery(FakeTarget *self, void *, uint32_t iid, void **out)
{
    const bool yes = iid == nGZSceneGraph::cIRenderTargetTexture::kIid;
    Note("%s.QueryInterface %08x -> %d", self->name, iid, int(yes));
    if (!yes) return false;
    *out = self;
    ++self->refs;
    return true;
}
bool __fastcall FakeTargetIsCreated(FakeTarget *self, void *)
{
    Note("%s.IsCreated -> %u", self->name, self->created);
    return self->created != 0;
}
void *__fastcall FakeTargetDevice(FakeTarget *self, void *, uint32_t face)
{
    Note("%s.GetDeviceTexture %u", self->name, face);
    return &self->device;
}
void __fastcall FakeTargetCreate(FakeTarget *self, void *, int32_t width, int32_t height, int32_t formatBits,
                                 int32_t alphaBits, int32_t stencilBits, uint32_t count, const float *clear, uint32_t flags)
{
    Note("%s.Create %d %d %d %d %d %u clear %08x %08x %08x %08x flags %u -> %d", self->name, width, height, formatBits,
         alphaBits, stencilBits, count, Bits(clear[0]), Bits(clear[1]), Bits(clear[2]), Bits(clear[3]), flags,
         int(gScript.created));
    self->created = gScript.created;
    self->device.width = gScript.exactSize ? uint32_t(width) : uint32_t(width) / 2 + 1;
    self->device.height = gScript.exactSize ? uint32_t(height) : uint32_t(height) * 2 + 3;
}
void __fastcall FakeTargetSet(FakeTarget *self, void *, void *device, int32_t index)
{
    Note("%s.SetAsTargets %s %d", self->name, Name(device), index);
}

// The director (cIGZCOM slot 3): a new render target for the class.
FakeBase gDirector;
uint32_t __fastcall FakeGetClassObject(FakeBase *, void *, uint32_t classId, uint32_t iid, void **out)
{
    FakeTarget *const target = &gTargets[gNextTarget++ % kTargets];
    Note("director.GetClassObject %08x %08x -> %s", classId, iid, target->name);
    ++target->refs;
    *out = target;
    return 1;
}
void *StandDirector() { return &gDirector; }

// The texture manager: ids 0x100 + the target's index.
FakeBase gManager;
std::vector<int> gIdTargets; // the target each id names, by id - 0x100

void __fastcall FakeAddRefId(FakeBase *, void *, uint32_t id) { Note("manager.AddRefId %08x", id); }
void __fastcall FakeReleaseId(FakeBase *, void *, uint32_t id) { Note("manager.ReleaseId %08x", id); }
uint32_t __fastcall FakeAdd(FakeBase *, void *, void *texture, const char *name, uint32_t flags)
{
    uint32_t id = 0xffffffffu;
    const uint32_t call = gScript.addCalls++;
    if (call >= 32 || !(gScript.addNone >> call & 1)) {
        int index = -1;
        for (int i = 0; i < kTargets; ++i)
            if (texture == &gTargets[i]) index = i;
        gIdTargets.push_back(index);
        id = 0x100u + uint32_t(gIdTargets.size() - 1);
    }
    Note("manager.Add %s '%s' %u -> %08x", Name(texture), name, flags, id);
    return id;
}
void *__fastcall FakeGetTexture(FakeBase *, void *, uint32_t id)
{
    FakeTarget *texture = nullptr;
    if (id >= 0x100 && id - 0x100 < gIdTargets.size() && gIdTargets[id - 0x100] >= 0) texture = &gTargets[gIdTargets[id - 0x100]];
    else texture = &gTargets[id % kTargets];
    Note("manager.GetTexture %08x -> %s", id, texture->name);
    return texture;
}

// The device: 20 GetStateConst, 27 Clear.
struct FakeDevice : FakeBase {
    FakeBase state;
};
FakeDevice gDevice;
void *__fastcall FakeGetState(FakeDevice *self, void *)
{
    Note("device.GetStateConst");
    return &self->state;
}
void __fastcall FakeClear(FakeDevice *, void *, uint32_t flags, const float *colour, float z, uint32_t stencil)
{
    Note("device.Clear %08x colour %08x %08x %08x %08x z %08x stencil %u", flags, Bits(colour[0]), Bits(colour[1]),
         Bits(colour[2]), Bits(colour[3]), Bits(z), stencil);
}
nGZGraphic4::cIDeviceDX *__cdecl StandDevice()
{
    Note("GetCurrentDeviceCached");
    return reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice);
}

// The pass's device state: 12 ApplyStateCommand, 25 SetProjection.
FakeBase gState;
Pass *gPass;
void __fastcall FakeApplyStateCommand(FakeBase *self, void *, uint32_t word)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(uintptr_t(word));
    const uint32_t size = words[1] >> 16;
    const uint32_t id = words[1] & 0xff;
    char line[200];
    int n = std::snprintf(line, sizeof(line), "%s.ApplyStateCommand vtable %08x id %u size %u:", self->name,
                          vtpair::ToGame(words[0]) - uint32_t(uintptr_t(GameAddress<void>(0))), id, size);
    for (uint32_t off = 8; off < size && off < 0x20; off += 4) {
        if (id == 1 && off >= 0x18) break; // the viewport's depth words (masked)
        n += std::snprintf(line + n, sizeof(line) - size_t(n), " %08x", words[off / 4]);
    }
    Note("%s", line);
}
void __fastcall FakeSetProjection(FakeBase *self, void *, const float *matrix)
{
    uint32_t hash = 2166136261u;
    for (int i = 0; i < 16; ++i) hash = (hash ^ Bits(matrix[i])) * 16777619u;
    Note("%s.SetProjection %s hash %08x", self->name, matrix == gPass->mMatrices[0] ? "matrix0" : "other", hash);
}

// The handle texture (12 PrepareDeviceState) and the items' variants (11 Draw).
FakeBase gHandle;
void __fastcall FakePrepare(FakeBase *self, void *, void *state, uint32_t flags)
{
    Note("%s.PrepareDeviceState %s %u", self->name, Name(state), flags);
}
constexpr int kItems = 6;
DrawItem gItems[kItems];
FakeBase gVariants[3];
void __fastcall FakeVariantDraw(FakeBase *self, void *, Pass *pass, DrawItem *item)
{
    Note("%s.Draw %s item %d", self->name, pass == gPass ? "pass" : "other", int(item - gItems));
}

// The 2D renderer: 15 SetMaterial, 18 PushClip, 19 PopClip, 21 FillRect.
FakeBase gDraw2D;
const void *gBrush; // the object's brush when the call started
void __fastcall FakeSetMaterial(FakeBase *, void *, const void *material)
{
    Note("draw2d.SetMaterial %s", !material ? "null" : (material == gBrush ? "brush" : Name(material)));
}
void __fastcall FakePushClip(FakeBase *, void *, int32_t x, int32_t y, const int32_t *rect, bool relative, float depth)
{
    Note("draw2d.PushClip %d %d rect %d %d %d %d relative %d depth %08x", x, y, rect[0], rect[1], rect[2], rect[3],
         int(relative), Bits(depth));
}
void __fastcall FakePopClip(FakeBase *, void *) { Note("draw2d.PopClip"); }
void __fastcall FakeFillRect(FakeBase *, void *, int32_t x, int32_t y, int32_t w, int32_t h)
{
    Note("draw2d.FillRect %d %d %d %d", x, y, w, h);
}
void *__cdecl StandDraw2D()
{
    Note("GetDraw2DCached");
    return &gDraw2D;
}

// The shadow renderer: 7 GetTextureId, 9 GetRect.
FakeBase gRenderer;
uint32_t __fastcall FakeGetTextureId(FakeBase *, void *, int32_t key0, int32_t key1)
{
    Note("renderer.GetTextureId %d %d -> %08x", key0, key1, gScript.targetId);
    return gScript.targetId;
}
void __fastcall FakeGetRect(FakeBase *, void *, int32_t key0, int32_t key1, int32_t *rect)
{
    Note("renderer.GetRect %d %d", key0, key1);
    std::memcpy(rect, gScript.rect, sizeof(gScript.rect));
}

void InitWorld()
{
    static void *targetVtable[20], *deviceTextureVtable[20], *directorVtable[8], *managerVtable[24], *deviceVtable[28],
        *stateVtable[26], *handleVtable[13], *variantVtable[12], *draw2dVtable[22], *rendererVtable[10];
    for (auto *table : {targetVtable, deviceTextureVtable})
        for (int i = 0; i < 20; ++i) table[i] = FN(FakeTrap);
    for (void *&v : directorVtable) v = FN(FakeTrap);
    for (void *&v : managerVtable) v = FN(FakeTrap);
    for (void *&v : deviceVtable) v = FN(FakeTrap);
    for (void *&v : stateVtable) v = FN(FakeTrap);
    for (void *&v : handleVtable) v = FN(FakeTrap);
    for (void *&v : variantVtable) v = FN(FakeTrap);
    for (void *&v : draw2dVtable) v = FN(FakeTrap);
    for (void *&v : rendererVtable) v = FN(FakeTrap);
    targetVtable[0] = FN(FakeTargetQuery);
    targetVtable[1] = deviceTextureVtable[1] = FN(FakeAddRef);
    targetVtable[2] = deviceTextureVtable[2] = FN(FakeRelease);
    targetVtable[6] = FN(FakeTargetIsCreated);
    targetVtable[8] = FN(FakeTargetDevice);
    targetVtable[9] = FN(FakeTargetCreate);
    targetVtable[12] = FN(FakeTargetSet);
    deviceTextureVtable[17] = FN(FakeGetWidth);
    deviceTextureVtable[18] = FN(FakeGetHeight);
    directorVtable[3] = FN(FakeGetClassObject);
    managerVtable[18] = FN(FakeAddRefId);
    managerVtable[19] = FN(FakeReleaseId);
    managerVtable[20] = FN(FakeAdd);
    managerVtable[23] = FN(FakeGetTexture);
    deviceVtable[20] = FN(FakeGetState);
    deviceVtable[27] = FN(FakeClear);
    stateVtable[12] = FN(FakeApplyStateCommand);
    stateVtable[25] = FN(FakeSetProjection);
    handleVtable[12] = FN(FakePrepare);
    variantVtable[11] = FN(FakeVariantDraw);
    draw2dVtable[15] = FN(FakeSetMaterial);
    draw2dVtable[18] = FN(FakePushClip);
    draw2dVtable[19] = FN(FakePopClip);
    draw2dVtable[21] = FN(FakeFillRect);
    rendererVtable[7] = FN(FakeGetTextureId);
    rendererVtable[9] = FN(FakeGetRect);
    for (int i = 0; i < kTargets; ++i) {
        SetName(&gTargets[i], targetVtable, "target%d", i);
        gTargets[i].created = 0;
        SetName(&gTargets[i].device, deviceTextureVtable, "dtex%d", i);
        gTargets[i].device.width = gTargets[i].device.height = 0;
    }
    gNextTarget = 0;
    gIdTargets.clear();
    SetName(&gDirector, directorVtable, "director");
    SetName(&gManager, managerVtable, "manager");
    SetName(&gDevice, deviceVtable, "device");
    SetName(&gDevice.state, deviceVtable, "devstate");
    SetName(&gState, stateVtable, "state");
    SetName(&gHandle, handleVtable, "handle");
    for (int i = 0; i < 3; ++i) SetName(&gVariants[i], variantVtable, "variant%d", i);
    SetName(&gDraw2D, draw2dVtable, "draw2d");
    SetName(&gRenderer, rendererVtable, "renderer");
}

enum Route { kOriginal, kOurs };

alignas(16) uint8_t gPassBytes[sizeof(Pass)];

struct Sequence {
    Route route;
    std::mt19937 random;
    difftest::Context *ctx;
    void *object = nullptr;

    uint32_t Next(uint32_t n) { return static_cast<uint32_t>(random() % n); }

    void *Brush() const { return reinterpret_cast<void *>(uintptr_t(Word(object, 0xc))); }

    void Dump()
    {
        const void *const brush = Brush();
        Note("fields count %u created %u brush %s internal %08x final %08x", Word(object, 4), Word(object, 8) & 0xff,
             brush ? "set" : "null", Word(object, 0x10), Word(object, 0x14));
        if (brush)
            Note("brush count %u texture %08x origin %08x %08x offset %08x %08x scale %08x %08x radius %d", Word(brush, 4),
                 Word(brush, 8), Word(brush, 0x10), Word(brush, 0x14), Word(brush, 0x18), Word(brush, 0x1c),
                 Word(brush, 0x20), Word(brush, 0x24), int32_t(Word(brush, 0x28)));
    }

    void RandomScript()
    {
        gScript.created = Next(6) != 0;
        gScript.exactSize = Next(3) != 0;
        gScript.addNone = Next(4) == 0 ? Next(4) : 0; // none, the internal's, the final's or both fail
        gScript.addCalls = 0;
        gScript.targetId = Next(5) == 0 ? 0xffffffffu : 0x100u + Next(6);
        for (int32_t &r : gScript.rect) r = int32_t(Next(600)) - 50;
    }

    int32_t Size()
    {
        const uint32_t kind = Next(8);
        if (kind == 0) return int32_t(Next(3));
        if (kind == 1) return 1 + int32_t(Next(1000));
        return int32_t(1u << Next(11));
    }

    void FillPass()
    {
        std::memset(gPassBytes, 0, sizeof(gPassBytes));
        gPass = reinterpret_cast<Pass *>(gPassBytes);
        for (float &f : gPass->mViewportMin) f = float(Next(1001)) / 1000.0f;
        for (float &f : gPass->mViewportMax) f = float(Next(1001)) / 1000.0f;
        for (float &f : gPass->mMatrices[0]) f = float(int32_t(Next(20001)) - 10000) / 100.0f;
        for (uint32_t &w : gPass->mDrawStats) w = Next(50);
        gPass->mHandleTexture = Next(8) == 0 ? nullptr : reinterpret_cast<cIGZUnknown *>(&gHandle);
        gPass->mDevice = reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice);
        gPass->mDeviceState = reinterpret_cast<nGZGraphic4::cDeviceStateDX *>(&gState);
        std::memset(gItems, 0x5a, sizeof(gItems));
        for (DrawItem &item : gItems) item.mMaterial = &gVariants[Next(3)];
    }

    void Render()
    {
        FillPass();
        const uint32_t count = Next(kItems + 1);
        gBrush = Brush();
        Note("Render %u handle %s", count, gPass->mHandleTexture ? "set" : "null");
        RawSlot<4, void>(object, static_cast<void *>(gPass), static_cast<void *>(gItems), count);
        Note("stats %u %u %u", gPass->mDrawStats[0], gPass->mDrawStats[1], gPass->mDrawStats[2]);
    }

    void Create()
    {
        static const char *const names[] = {"shadow", "", "objectShadow_0001", "a__b", "x%dy"};
        const char *const name = names[Next(5)];
        const int32_t internalSize = Size(), finalSize = Next(4) == 0 ? internalSize : Size();
        Note("Create '%s' %d %d", name, internalSize, finalSize);
        RawSlot<6, void>(object, name, internalSize, finalSize);
    }

    void DrawHelper()
    {
        // The brush: the object's when it has one, else a fake one (the helpers only hand it to SetMaterial).
        void *const brush = Brush() ? Brush() : static_cast<void *>(&gVariants[0]);
        gBrush = brush;
        if (Next(2)) {
            FakeTarget *const texture = &gTargets[Next(kTargets)];
            Note("DrawBlurToTexture %s", texture->name);
            using Fn = void(__cdecl *)(void *, void *);
            if (route == kOriginal) ctx->Original<Fn>(0x3ca190)(brush, texture);
            else nTSSG::DrawBlurToTexture(static_cast<nTSSG::cBlurBrush *>(brush), reinterpret_cast<cIGZUnknown *>(texture));
        } else {
            const int32_t key0 = int32_t(Next(9)) - 2, key1 = int32_t(Next(9)) - 2;
            Note("DrawBlurToTarget %d %d", key0, key1);
            using Fn = void(__cdecl *)(void *, void *, int32_t, int32_t);
            if (route == kOriginal) ctx->Original<Fn>(0x3ca030)(brush, &gRenderer, key0, key1);
            else
                nTSSG::DrawBlurToTarget(static_cast<nTSSG::cBlurBrush *>(brush), reinterpret_cast<cIGZUnknown *>(&gRenderer),
                                        key0, key1);
        }
    }

    void Run(uint32_t seed)
    {
        InitWorld();
        RandomScript();
        void *const memory = GameNew(cBlurredRenderTarget::kSize);
        std::memset(memory, 0xcd, cBlurredRenderTarget::kSize);
        if (route == kOriginal) {
            object = ctx->Original<void *(__thiscall *)(void *)>(0x3c9ed0)(memory);
            void *const *const vt = *static_cast<void *const *const *>(object);
            if (vt != ctx->image.At<void *>(kGameVTable)) Note("game vtable wrong");
            for (int i = 0; i < 9; ++i)
                if (vt[i] != ctx->image.At<void>(kGameSlots[i])) Note("game slot %d wrong", i);
        } else {
            object = nTSSG::cBlurredRenderTargetAdapters::Construct(static_cast<cBlurredRenderTarget *>(memory), nullptr);
            if (*static_cast<void *const *>(object) == ctx->image.At<void *>(kGameVTable)) Note("our object has the game's vtable");
        }
        Note("constructed %s", object == memory ? "in place" : "elsewhere");
        Dump();
        uint32_t held = 1;
        RawSlot<1>(object);
        const int ops = 10 + int(seed % 30);
        for (int op = 0; op < ops; ++op) {
            RandomScript();
            const uint32_t what = Next(16);
            if (what == 0) {
                const uint32_t ids[] = {1, cBlurredRenderTarget::kIid, 0, 2, 0x0b96cc22, 0x0bf077fc, 0x0bf077fe};
                const uint32_t id = ids[Next(7)];
                void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
                const bool nullOut = Next(6) == 0;
                const bool answer = RawSlot<0, bool>(object, id, nullOut ? nullptr : &out);
                Note("QueryInterface %08x null=%d -> %d out=%s", id, int(nullOut), int(answer),
                     out == object ? "self" : (out == reinterpret_cast<void *>(uintptr_t(0x1234)) ? "untouched" : "other"));
                if (answer && !nullOut) ++held;
            } else if (what == 1) {
                Note("AddRef -> %u", RawSlot<1>(object));
                ++held;
            } else if (what == 2) {
                if (held > 1) {
                    Note("Release -> %u", RawSlot<2>(object));
                    --held;
                }
            } else if (what == 3) {
                RawSlot<3, void>(object, static_cast<void *>(gPass));
                Note("BeginPass");
            } else if (what < 7) {
                Create();
            } else if (what < 10) {
                Render();
            } else if (what == 10) {
                Note("Reset");
                RawSlot<7, void>(object);
            } else if (what == 11) {
                if (Brush()) {
                    const int32_t radius = int32_t(Next(6)) - 1;
                    Note("SetRadius %d", radius);
                    RawSlot<8, void>(object, radius);
                }
            } else if (what == 12) {
                FakeTarget &t = gTargets[Next(kTargets)];
                t.created = 0;
                Note("lost %s", t.name);
            } else {
                DrawHelper();
            }
            Dump();
        }
        while (held > 1) {
            Note("Release -> %u", RawSlot<2>(object));
            --held;
        }
        const void *const brush = Brush();
        gRecord->reserve(gRecord->size() + 64);
        gDeletes->Begin();
        const uint32_t count = RawSlot<2>(object);
        gDeletes->End();
        Note("final Release -> %u", count);
        for (int i = 0; i < gDeletes->Count(); ++i) {
            const shape::DeleteRecorder::Call &call = gDeletes->At(i);
            Note("delete %d %s size %u", i, call.block == object ? "object" : (call.block == brush ? "brush" : "other"),
                 call.size);
        }
        Note("deletes %d overflow %d", gDeletes->Count(), int(gDeletes->Overflowed()));
        gDeletes->Release();
        // The references the fakes still hold.
        char line[300];
        int length = 0;
        for (const FakeTarget &t : gTargets)
            if (t.refs && length < 250) length += std::snprintf(line + length, sizeof(line) - size_t(length), "%s=%d ", t.name, t.refs);
        Note("left %s", length ? line : "none");
    }
};

std::vector<std::string> RunRoute(difftest::Context &ctx, Route route, uint32_t seed)
{
    std::vector<std::string> record;
    record.reserve(4096);
    gRecord = &record;
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    Sequence sequence;
    sequence.route = route;
    sequence.ctx = &ctx;
    sequence.random.seed(seed);
    sequence.Run(seed);
    gRecord = nullptr;
    gDeletes = nullptr;
    return record;
}

struct PlantManager {
    void **cache;
    void *saved;
    explicit PlantManager(difftest::Context &ctx) : cache(ctx.image.At<void *>(0x10f8f94)), saved(*cache) { *cache = &gManager; }
    ~PlantManager() { *cache = saved; }
};

void Compare(difftest::Context &ctx, uint32_t seeds)
{
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn device{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &StandDevice};
    shape::StandIn draw2d{0x18c000, &nGZGraphic4::GetDraw2DCached, &StandDraw2D};
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    PlantManager manager(ctx);
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        char mark[64];
        std::snprintf(mark, sizeof(mark), "seed %u original", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> expected = RunRoute(ctx, kOriginal, seed);
        std::snprintf(mark, sizeof(mark), "seed %u ours", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> actual = RunRoute(ctx, kOurs, seed);
        const size_t n = expected.size() < actual.size() ? expected.size() : actual.size();
        size_t i = 0;
        while (i < n && expected[i] == actual[i]) ++i;
        if (i == n && expected.size() == actual.size()) continue;
        ctx.Fail("seed %u line %u: original '%s' ours '%s' (previous '%s')", unsigned(seed), unsigned(i),
                 i < expected.size() ? expected[i].c_str() : "<end>", i < actual.size() ? actual[i].c_str() : "<end>",
                 i > 0 ? expected[i - 1].c_str() : "");
    }
}

} // namespace

DIFF_TEST(BlurredRenderTarget, 0x3ca5e0) { Compare(ctx, 400); }
