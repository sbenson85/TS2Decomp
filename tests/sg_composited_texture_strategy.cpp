// Differential tests for row LT3b (lane 261113h): nTSSG's cCompositedTextureUpdateStrategy, the composited textures'
// base (src/sg/cCompositedTextureUpdateStrategy.h). Each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h).
//
// The world: the framework (cell 0x10c9378, fake 0) answers slot 5 (GetSystemService) with the resource manager (fake 1)
// or nothing; the manager's slot 3 (Load) logs the key's four words and the cell it fills, then takes the next scripted
// answer (success with an image fake 4-11 handed out counted, failure, now and then failure that still wrote an image).
// The director's framework (fake 2) makes blank images (slot 3, GetClassObject: fake 12-15 counted, or nothing). The
// surface (fake 3) answers its size (slots 20 / 21). The images answer their top level's size (slots 26 / 27, drawn:
// zero, small, the surface's, larger, negative, INT32_MAX) and their scale (slot 34, a float: NaN, infinity, negative,
// zero, under and over 1e-4). The strategy object is a test class whose vtable word is replaced by a recording table:
// slots 7-11 log their arguments (and whether `this` is the object) and answer scripted bools, slot 5 (Finish) logs.
// Stood in on both sides: StringKeyParser::ParseKey 0xae6e60 (logs the out's words before, the text, the preset and the
// extension; writes scripted words, the group sometimes the fallback 0x1c0532fa).
//
// The allocation log (AllocLog): the image's operator new / deletes (0x824632, 0x824624, 0x82540f) and ours go to
// malloc / free for the test's lifetime; inside a side's window every allocation's size and every delete's block (by the
// number of its allocation in the window, 0xffff a block from before) are logged in order with the calls. The object is
// built inside the window, so the strategy's own vectors are numbered too.
//
// Compared: the event log, the result, the object's fields (count word, each image list's size, capacity and cells, the
// size, the quality's bits, the post-process flag, the name and alpha lists' sizes) and every fake's count.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "rz/StringKeyParser.h"
#include "sg/cCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

#include <windows.h>

namespace compstrat_test {

using namespace svcfx;
using lotimpdisp_test::Take;
using Self = nTSSG::cCompositedTextureUpdateStrategy;
using Adapters = nTSSG::cCompositedTextureUpdateStrategyAdapters;

enum : uint32_t { evNew = 0x7c00, evDelete, evParse, evScale, evSlot, evDirector };
constexpr uint32_t kObjectTag = 0x7b000000, kCellTag = 0x7a000000;

// ---- the allocation log ----
struct AllocLog {
    static constexpr int kMax = 256;
    static inline void *sBlocks[kMax];
    static inline int sCount = 0;
    static inline bool sRecording = false, sBusy = false;
    static inline DWORD sThread = 0;

    static bool Logging() { return sRecording && !sBusy && GetCurrentThreadId() == sThread; }
    static void *__cdecl New(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (Logging()) {
            sBusy = true;
            if (sCount < kMax) sBlocks[sCount] = block;
            ++sCount;
            Ev(evNew), Ev(uint32_t(size));
            sBusy = false;
        }
        return block;
    }
    static void Free(void *block)
    {
        if (!block) return;
        if (Logging()) {
            sBusy = true;
            uint32_t which = 0xffff;
            for (int i = 0; i < sCount && i < kMax; ++i)
                if (sBlocks[i] == block) which = uint32_t(i);
            Ev(evDelete), Ev(which);
            sBusy = false;
        }
        std::free(block);
    }
    static void __cdecl Sized(void *block, size_t) { Free(block); }
    static void __cdecl Unsized(void *block) { Free(block); }

    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&New)};
    shape::CodePatch imageSized{0x824624u, reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch imageUnsized{0x82540fu, reinterpret_cast<const void *>(&Unsized)};
    shape::CodePatch oursNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&New)};
    shape::CodePatch oursSized{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                               reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch oursUnsized{reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)),
                                 reinterpret_cast<const void *>(&Unsized)};

    AllocLog() { sThread = GetCurrentThreadId(); }
    ~AllocLog() { sRecording = false, sThread = 0; }
    AllocLog(const AllocLog &) = delete;
    AllocLog &operator=(const AllocLog &) = delete;
    static void Begin()
    {
        gEv.reserve(1 << 14);
        sCount = 0;
        sRecording = true;
    }
    static void End() { sRecording = false; }
};

// ---- the world ----
enum : unsigned { fFramework = 0, fManager = 1, fDirector = 2, fSurface = 3, fImage = 4, fMade = 12 };
constexpr unsigned kImages = 8, kMade = 4, kScript = 48, kMaxNames = 6;
constexpr uint8_t kNone = 0xff;

struct Answer {
    uint8_t ok, image, writeOnFail;
};
struct World {
    bool manager = true;
    uint32_t parseId[kScript] = {};
    uint8_t parseResult[kScript] = {};
    uint32_t parseWords[3] = {};
    Answer load[kScript] = {};
    uint8_t made[kScript] = {};
    int32_t w[kImages + kMade] = {}, h[kImages + kMade] = {};
    uint32_t scale[kImages + kMade] = {};
    uint32_t surfaceW = 0, surfaceH = 0;
    uint8_t answers[kScript] = {};
    // the object
    unsigned layers = 0, masks = 0;
    uint8_t layerName[kMaxNames] = {}, maskName[kMaxNames] = {};
    unsigned alphas = 0;
    uint8_t alpha[kMaxNames + 2] = {};
    bool bigAlphas = false;
    unsigned layerCells = 0, maskCells = 0, layerSpare = 0, maskSpare = 0;
    uint8_t layerCell[kMaxNames] = {}, maskCell[kMaxNames] = {};
    int32_t width = 0, height = 0;
    uint32_t quality = 0, refs = 0;
    uint8_t post = 0;
    uint32_t face = 0;
    uint8_t first = 0;
};

const std::string &NameText(unsigned k)
{
    static const std::string names[] = {std::string(), "a", "grass", "dirt_short", "0123456789a",
                                        "a_longer_layer_name_here", "#12!grass", std::string("x\0yz", 4), "Grass"};
    return names[k % (sizeof(names) / sizeof(names[0]))];
}
constexpr unsigned kNameCount = 9;

World gW;
unsigned gLoads, gMakes, gParses, gAnswerCalls, gSlotCalls[12];
const void *gSelf;

// The framework's slot 5: the resource manager, counted, when the world has one.
uint32_t Query(Obj *, uint32_t *a)
{
    if (!gW.manager) return 0;
    *reinterpret_cast<void **>(a[2]) = &F(fManager);
    ++F(fManager).refs;
    return 1;
}
// The manager's slot 3: Load(key, iid, out, 0, 0).
uint32_t Load(Obj *, uint32_t *a)
{
    const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
    for (unsigned k = 0; k < 4; ++k) Ev(key[k]);
    auto **out = reinterpret_cast<void **>(a[2]);
    Ev(Norm(P(*out)));
    const Answer &answer = gW.load[gLoads++ % kScript];
    if ((answer.ok || answer.writeOnFail) && answer.image != kNone) {
        *out = &F(fImage + answer.image);
        ++F(fImage + answer.image).refs;
    }
    return answer.ok;
}
// The director framework's slot 3: GetClassObject(class, iid, out).
uint32_t Make(Obj *, uint32_t *a)
{
    auto **out = reinterpret_cast<void **>(a[2]);
    Ev(Norm(P(*out)));
    const uint8_t made = gW.made[gMakes++ % kScript];
    if (made == kNone) return 0;
    *out = &F(fMade + made);
    ++F(fMade + made).refs;
    return 1;
}
// An image's slot 34 (GetScale, a float in st0).
float __fastcall ScaleOf(Obj *self, void *)
{
    Ev(evScale), Ev(self->id);
    float value;
    std::memcpy(&value, &self->value[0], 4);
    return value;
}
void OnDirector() { Ev(evDirector); }

void LogText(const char *text)
{
    const size_t length = std::strlen(text);
    Ev(uint32_t(length));
    for (size_t i = 0; i < length; ++i) Ev(uint8_t(text[i]));
}
bool __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Ev(evParse), Ev(Norm(P(out)));
    Ev(out->value), Ev(out->id), Ev(out->hash24), Ev(out->crc32);
    LogText(key);
    Ev(preset), Ev(Norm(P(ext)));
    const unsigned k = gParses++ % kScript;
    out->value = gW.parseWords[0] ^ k;
    out->id = gW.parseId[k];
    out->hash24 = gW.parseWords[1];
    out->crc32 = gW.parseWords[2] + k;
    return gW.parseResult[k] != 0;
}

// ---- the strategy's recording vtable ----
void *gStratVT[12];
bool Next(unsigned slot)
{
    ++gSlotCalls[slot];
    return gW.answers[gAnswerCalls++ % kScript] != 0;
}
void Head(unsigned slot, const void *self) { Ev(evSlot), Ev(slot), Ev(self == gSelf); }
bool __fastcall S7(void *self, void *, void *image, uint32_t w, uint32_t h)
{
    Head(7, self), Ev(Norm(P(image))), Ev(w), Ev(h);
    return Next(7);
}
bool __fastcall S8(void *self, void *, uint32_t w, uint32_t h, void *layer)
{
    Head(8, self), Ev(w), Ev(h), Ev(Norm(P(layer)));
    return Next(8);
}
bool __fastcall S9(void *self, void *, void *layer, void *mask, uint32_t alpha)
{
    Head(9, self), Ev(Norm(P(layer))), Ev(Norm(P(mask))), Ev(alpha & 0xff);
    return Next(9);
}
bool __fastcall S10(void *self, void *, void *mask)
{
    Head(10, self), Ev(Norm(P(mask)));
    return Next(10);
}
void __fastcall S11(void *self, void *, void *surface)
{
    Head(11, self), Ev(Norm(P(surface)));
    ++gSlotCalls[11];
}
void __fastcall S5(void *self, void *)
{
    Head(5, self);
    ++gSlotCalls[5];
}
void __fastcall SNever(void *, void *) { std::abort(); }
void FillVT()
{
    for (auto &slot : gStratVT) slot = reinterpret_cast<void *>(&SNever);
    gStratVT[5] = reinterpret_cast<void *>(&S5);
    gStratVT[7] = reinterpret_cast<void *>(&S7);
    gStratVT[8] = reinterpret_cast<void *>(&S8);
    gStratVT[9] = reinterpret_cast<void *>(&S9);
    gStratVT[10] = reinterpret_cast<void *>(&S10);
    gStratVT[11] = reinterpret_cast<void *>(&S11);
}

class TestStrategy final : public Self {
public:
    bool InitImage(nGZSceneGraph::cIImageData *, uint32_t, uint32_t) override { std::abort(); }
    bool StartComposite(uint32_t, uint32_t, nGZSceneGraph::cIImageData *) override { std::abort(); }
    bool BlendLayer(nGZSceneGraph::cIImageData *, nGZSceneGraph::cIImageData *, uint8_t) override { std::abort(); }
    bool PostProcess(nGZSceneGraph::cIImageData *) override { std::abort(); }
    void WriteSurface(nGZGraphic4::cILockableSurface *) override { std::abort(); }
};
static_assert(sizeof(TestStrategy) == Self::kSize, "the test class adds nothing");

alignas(8) unsigned char gStore[Self::kSize];

// ---- draws ----
int32_t DrawSize(std::mt19937 &gen, bool covering)
{
    static const int32_t sizes[] = {0, 1, 0x40, 0x100, 0x100, 0x200, -1, -5, INT32_MAX, 0x7fff0000};
    if (covering && gen() % 4 != 0) return gen() % 2 ? 0x200 : INT32_MAX;
    return sizes[gen() % (sizeof(sizes) / sizeof(sizes[0]))];
}
uint32_t DrawScale(std::mt19937 &gen)
{
    static const uint32_t scales[] = {0x7fc00000, 0x7f800000, 0xbf800000, 0, 0x80000000, 0x3727c5ac /* 1e-5 */,
                                      0x38d1b717 /* 1e-4 */, 0x3f000000, 0x40000000, 0x3f800000};
    return scales[gen() % (sizeof(scales) / sizeof(scales[0]))];
}
uint8_t DrawName(std::mt19937 &gen, unsigned emptyOneIn)
{
    if (gen() % emptyOneIn == 0) return 0;
    return uint8_t(1 + gen() % (kNameCount - 1));
}

enum class Mode { kLoad, kUpdate, kImage, kLifetime };

World Draw(std::mt19937 &gen, Mode mode)
{
    World w;
    w.manager = gen() % 12 != 0;
    for (unsigned k = 0; k < kScript; ++k) {
        w.parseId[k] = gen() % 4 == 0 ? Self::kFallbackGroup : gen() % 3 == 0 ? 12u : gen();
        w.parseResult[k] = uint8_t(gen() % 8 != 0);
        const unsigned failOneIn = mode == Mode::kUpdate ? 10 : 4;
        w.load[k].ok = uint8_t(gen() % failOneIn != 0);
        // (a load that succeeds always hands out an image: both sides read it at once)
        w.load[k].image = !w.load[k].ok && gen() % 3 == 0 ? kNone : uint8_t(gen() % kImages);
        w.load[k].writeOnFail = uint8_t(gen() % 6 == 0);
        w.made[k] = gen() % 4 == 0 ? kNone : uint8_t(gen() % kMade);
        w.answers[k] = uint8_t(gen() % (mode == Mode::kUpdate ? 12 : 3) != 0);
    }
    for (auto &word : w.parseWords) word = gen();
    const bool covering = mode == Mode::kUpdate && gen() % 3 != 0;
    for (unsigned k = 0; k < kImages + kMade; ++k) {
        w.w[k] = DrawSize(gen, covering);
        w.h[k] = DrawSize(gen, covering);
        w.scale[k] = DrawScale(gen);
    }
    static const uint32_t surfaces[] = {0x100, 0x100, 0x80, 0x200, 0, 0xffffffff, 1};
    w.surfaceW = surfaces[gen() % 7];
    w.surfaceH = gen() % 3 ? w.surfaceW : surfaces[gen() % 7];

    if (mode == Mode::kUpdate) {
        if (gen() % 5 < 2) { // nothing loaded: the update loads the layers itself
            w.layers = gen() % 4;
            w.masks = w.layers + gen() % 2; // (fewer masks than layers reads past the list: ORIGINAL-BUG)
            for (unsigned i = 0; i < w.layers; ++i) w.layerName[i] = DrawName(gen, 6);
            for (unsigned i = 0; i < w.masks; ++i)
                w.maskName[i] = i < w.layers && gen() % 10 < 7 ? w.layerName[i] : DrawName(gen, 10);
            w.layerSpare = gen() % 3;
            w.maskSpare = gen() % 3;
        } else {
            w.layers = gen() % 3;
            w.masks = gen() % 3;
            for (unsigned i = 0; i < w.layers; ++i) w.layerName[i] = DrawName(gen, 3);
            for (unsigned i = 0; i < w.masks; ++i) w.maskName[i] = DrawName(gen, 3);
            w.layerCells = 1 + gen() % 4;
            w.maskCells = w.layerCells + gen() % 2;
            for (unsigned i = 0; i < w.layerCells; ++i) w.layerCell[i] = gen() % 5 == 0 ? kNone : uint8_t(gen() % kImages);
            for (unsigned i = 0; i < w.maskCells; ++i)
                w.maskCell[i] = gen() % (i == 0 ? 2 : 6) == 0 ? kNone : uint8_t(gen() % kImages);
            w.layerSpare = gen() % 2;
            w.maskSpare = gen() % 2;
        }
    } else {
        w.layers = gen() % 5;
        w.masks = gen() % 6;
        for (unsigned i = 0; i < w.layers; ++i) w.layerName[i] = DrawName(gen, 5);
        for (unsigned i = 0; i < w.masks; ++i)
            w.maskName[i] = i < w.layers && gen() % 2 ? w.layerName[i] : DrawName(gen, 6);
        w.layerCells = gen() % 4 == 0 ? gen() % 3 : 0;
        w.maskCells = gen() % 4 == 0 ? gen() % 3 : 0;
        for (unsigned i = 0; i < w.layerCells; ++i) w.layerCell[i] = gen() % 4 == 0 ? kNone : uint8_t(gen() % kImages);
        for (unsigned i = 0; i < w.maskCells; ++i) w.maskCell[i] = gen() % 4 == 0 ? kNone : uint8_t(gen() % kImages);
        w.layerSpare = gen() % 3;
        w.maskSpare = gen() % 3;
    }
    w.alphas = gen() % (kMaxNames + 2);
    for (auto &a : w.alpha) a = uint8_t(gen());
    w.bigAlphas = mode == Mode::kLifetime && gen() % 4 == 0;
    w.width = int32_t(gen());
    w.height = int32_t(gen());
    w.quality = gen() % 3 ? DrawScale(gen) : gen();
    w.refs = gen() % 4 == 0 ? gen() : gen() % 8;
    w.post = uint8_t(gen() % 2);
    w.face = gen() % 4 == 0 ? gen() : gen() % 6;
    w.first = uint8_t(gen() % 2);
    return w;
}

// ---- a side ----
struct Harness {
    AllocLog allocations;
    Globals globals;
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    Harness()
    {
        globals.Set(0x10c9378, &F(fFramework));
        gFrameworkIndex = fDirector;
        gOnDirectorFramework = &OnDirector;
        FillVT();
        NameText(0); // the pool's own construction, before any side's window
        gEv.reserve(1 << 14);
    }
    ~Harness() { gOnDirectorFramework = nullptr; }
    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;
};

void Prepare(const World &w)
{
    ResetAll();
    gW = w;
    gLoads = gMakes = gParses = gAnswerCalls = 0;
    std::memset(gSlotCalls, 0, sizeof gSlotCalls);
    F(fFramework).Set(5, "ddp", 0, &Query);
    F(fManager).Set(3, "pdpdd", 0, &Load);
    F(fDirector).Set(3, "ddp", 0, &Make);
    F(fSurface).Set(20, 0u, w.surfaceW);
    F(fSurface).Set(21, 0u, w.surfaceH);
    for (unsigned k = 0; k < kImages + kMade; ++k) {
        Obj &image = F(fImage + k);
        image.Set(26, "d", uint32_t(w.w[k]));
        image.Set(27, "d", uint32_t(w.h[k]));
        image.Set(34, 0u);
        image.table[34] = reinterpret_cast<void *>(&ScaleOf);
        image.value[0] = w.scale[k];
    }
}

cRZString MakeName(uint8_t which, uint32_t refs)
{
    cRZString name;
    name.mVTable = cRZString::VTable();
    name.mString = NameText(which);
    name.mRefCount = refs;
    return name;
}

void FillCells(RefPtrVector &cells, const uint8_t *images, unsigned count, unsigned spare)
{
    cells = {};
    if (count + spare == 0) return;
    auto **block = static_cast<void **>(::operator new((count + spare) * sizeof(void *)));
    for (unsigned i = 0; i < count + spare; ++i) block[i] = nullptr;
    for (unsigned i = 0; i < count; ++i) {
        if (images[i] == kNone) continue;
        block[i] = &F(fImage + images[i]);
        ++F(fImage + images[i]).refs;
    }
    cells.mFirst = block;
    cells.mLast = block + count;
    cells.mEnd = block + count + spare;
}

// Builds the drawn object at `where` (inside the side's allocation window), its vtable word the recording table.
Self *Build(const World &w, void *where)
{
    Self *const self = ::new (where) TestStrategy;
    self->mRefs = w.refs;
    self->mLayerNames.reserve(w.layers);
    for (unsigned i = 0; i < w.layers; ++i) self->mLayerNames.push_back(MakeName(w.layerName[i], i));
    self->mMaskNames.reserve(w.masks);
    for (unsigned i = 0; i < w.masks; ++i) self->mMaskNames.push_back(MakeName(w.maskName[i], 7 + i));
    if (w.bigAlphas) self->mAlphas.assign(0x1100, 0x5a);
    else self->mAlphas.assign(w.alpha, w.alpha + w.alphas);
    FillCells(self->mLayerImages, w.layerCell, w.layerCells, w.layerSpare);
    FillCells(self->mMaskImages, w.maskCell, w.maskCells, w.maskSpare);
    self->mWidth = w.width;
    self->mHeight = w.height;
    std::memcpy(&self->mQuality, &w.quality, 4);
    self->mPostProcess = w.post != 0;
    *reinterpret_cast<void **>(self) = gStratVT;
    gSelf = self;
    return self;
}

void DumpCells(Blob &b, const RefPtrVector &cells)
{
    b.push_back(cells.Size());
    b.push_back(uint32_t(cells.mEnd - cells.mFirst));
    for (void **cell = cells.mFirst; cell != cells.mLast; ++cell) FakeOrData(b, P(*cell));
}
void DumpObject(Blob &b, const Self *self)
{
    b.push_back(0xd0d0);
    b.push_back(self->mRefs);
    DumpCells(b, self->mLayerImages);
    DumpCells(b, self->mMaskImages);
    b.push_back(uint32_t(self->mWidth));
    b.push_back(uint32_t(self->mHeight));
    uint32_t quality;
    std::memcpy(&quality, &self->mQuality, 4);
    b.push_back(quality);
    b.push_back(self->mPostProcess);
    b.push_back(uint32_t(self->mLayerNames.size()));
    b.push_back(uint32_t(self->mMaskNames.size()));
    b.push_back(uint32_t(self->mAlphas.size()));
}
void DumpRefs(Blob &b)
{
    b.push_back(0xf0f0);
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(F(i).refs);
}

// The object's end, outside the window (its own destructor: the vtable word is the test's).
void Dispose(Self *self) { self->Self::~Self(); }

// ---- the loader and the description (0xbacff0, 0xbad5b0) ----
void RunLoad(difftest::Context &ctx, bool viaDescribe)
{
    using LoadFn = void(__thiscall *)(void *);
    using DescribeFn = bool(__thiscall *)(void *, uint32_t *, uint32_t *, uint32_t *, float *);
    const auto load = ctx.Original<LoadFn>(0xbacff0);
    const auto describe = ctx.Original<DescribeFn>(0xbad5b0);
    Harness harness;
    // Paths: no manager; a layer that failed (lists cleared); a mask that failed; the fallback retry; a mask shared with
    // its layer; a full load that set the size; a full load with no image (the size stays 0x100).
    unsigned paths[7] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + (viaDescribe ? 0xbad5b0 : 0xbacff0));
        const World w = Draw(gen, Mode::kLoad);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            AddRange(gStore, sizeof gStore, kObjectTag);
            AllocLog::Begin();
            Self *const self = Build(w, gStore);
            uint32_t out[4] = {0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e};
            uint32_t result = 0xee;
            ctx.Mark(side ? "ours" : "original");
            if (viaDescribe) {
                float *const quality = reinterpret_cast<float *>(&out[3]);
                result = side ? self->Describe(&out[0], &out[1], &out[2], quality)
                              : describe(self, &out[0], &out[1], &out[2], quality);
            } else if (side) {
                self->LoadLayers();
            } else {
                load(self);
            }
            AllocLog::End();
            outcome[side] = Take(result & 0xff);
            for (uint32_t word : out) outcome[side].push_back(word);
            DumpObject(outcome[side], self);
            DumpRefs(outcome[side]);
            if (side == 1) {
                const bool emptied = self->mLayerImages.Size() == 0 && self->mMaskImages.Size() == 0;
                paths[0] += !w.manager;
                paths[1] += emptied && w.layers > 0 && w.manager && gLoads > 0;
                paths[2] += emptied && w.masks > 0 && w.manager;
                paths[3] += gLoads > gParses;
                bool shared = false;
                for (unsigned i = 0; i < w.masks && i < w.layers; ++i) shared |= w.maskName[i] && w.maskName[i] == w.layerName[i];
                paths[4] += shared && !emptied;
                paths[5] += !emptied && self->mWidth != int32_t(Self::kDefaultSize);
                paths[6] += w.layers + w.masks > 0 && !emptied && self->mWidth == int32_t(Self::kDefaultSize);
            }
            Dispose(self);
        }
        if (!Same(ctx, outcome[0], outcome[1], viaDescribe ? "describe" : "load layers", seed)) return;
    }
    for (unsigned k = 0; k < 7; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

} // namespace compstrat_test

using namespace compstrat_test;

// SG_CompositedStrategy_LoadLayers (0xbacff0, thiscall): the image lists start empty or holding drawn cells (some with
// spare room, some full: the copying growth), the names drawn from a pool (empty, short, 11 characters and more so the
// "_txtr" name needs the heap, an embedded NUL, masks named as their layer half the time).
DIFF_TEST(SG_CompositedStrategy_LoadLayers, 0xbacff0) { RunLoad(ctx, false); }

// SG_CompositedStrategy_Describe (0xbad5b0, slot 3, thiscall, ret 0x10): the same worlds through the description; its
// four outs (set to a sentinel first) and the result are compared too.
DIFF_TEST(SG_CompositedStrategy_Describe, 0xbad5b0) { RunLoad(ctx, true); }

// SG_CompositedStrategy_LoadLayerImage (0xbad340, __stdcall (name, out), ret 8): a name from the pool into a test cell
// (empty, or holding an image the load writes over: the original leaves the old one alone, so both sides do).
DIFF_TEST(SG_CompositedStrategy_LoadLayerImage, 0xbad340)
{
    using Fn = bool(__stdcall *)(const cRZString *, void **);
    const auto original = ctx.Original<Fn>(0xbad340);
    Harness harness;
    static void *cell;
    // Paths: no manager; the first load succeeded; the fallback retry; the key already in the fallback group and failing.
    unsigned paths[4] = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbad340);
        const World w = Draw(gen, Mode::kImage);
        const uint8_t which = DrawName(gen, 6);
        const uint8_t held = gen() % 3 == 0 ? uint8_t(gen() % kImages) : kNone;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            AddRange(&cell, sizeof cell, kCellTag);
            cell = held == kNone ? nullptr : &F(fImage + held);
            AllocLog::Begin();
            {
                const cRZString name = MakeName(which, 3);
                ctx.Mark(side ? "ours" : "original");
                const bool result = side ? Self::LoadLayerImage(&name, &cell) : original(&name, &cell);
                AllocLog::End();
                outcome[side] = Take(result);
                FakeOrData(outcome[side], P(cell));
                outcome[side].push_back(uint32_t(name.mString.size()));
                outcome[side].push_back(name.mString == NameText(which));
                outcome[side].push_back(name.mRefCount);
                DumpRefs(outcome[side]);
            }
            if (side == 1) {
                paths[0] += !w.manager;
                paths[1] += w.manager && gLoads == 1 && w.load[0].ok;
                paths[2] += gLoads == 2;
                paths[3] += w.manager && gLoads == 1 && !w.load[0].ok;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "load layer image", seed)) return;
    }
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

namespace compstrat_test {

// ---- the update (0xbad630) and Finish (0xbad590) ----
void RunUpdate(difftest::Context &ctx, bool finish)
{
    using UpdateFn = void(__thiscall *)(void *, void *, uint32_t, bool);
    using FinishFn = void(__thiscall *)(void *);
    const auto update = ctx.Original<UpdateFn>(0xbad630);
    const auto release = ctx.Original<FinishFn>(0xbad590);
    Harness harness;
    // Paths: nothing even after loading; loaded by the update; a blank image made (slot 7); a step that failed; the
    // post-process run; the post-process failing; the write reached; a blend (slot 9).
    unsigned paths[8] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + (finish ? 0xbad590 : 0xbad630));
        const World w = Draw(gen, Mode::kUpdate);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            AddRange(gStore, sizeof gStore, kObjectTag);
            AllocLog::Begin();
            Self *const self = Build(w, gStore);
            auto *const surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(&F(fSurface));
            ctx.Mark(side ? "ours" : "original");
            if (finish) {
                if (side) self->ReleaseImages();
                else release(self);
            } else if (side) {
                self->Composite(surface, w.face, w.first != 0);
            } else {
                update(self, surface, w.face, w.first != 0);
            }
            AllocLog::End();
            outcome[side] = Take(0);
            DumpObject(outcome[side], self);
            DumpRefs(outcome[side]);
            if (side == 1 && !finish) {
                const bool loading = w.layerCells == 0;
                paths[0] += loading && gSlotCalls[11] == 0 && gSlotCalls[8] == 0 && gSlotCalls[7] == 0;
                paths[1] += loading && gSlotCalls[8] > 0;
                paths[2] += gSlotCalls[7] > 0;
                paths[3] += gSlotCalls[11] == 0 && gSlotCalls[8] > 0;
                paths[4] += gSlotCalls[10] > 0;
                paths[5] += gSlotCalls[10] > 0 && gSlotCalls[11] == 0;
                paths[6] += gSlotCalls[11] > 0;
                paths[7] += gSlotCalls[9] > 0;
            }
            if (side == 1 && finish) {
                paths[0] += w.layerCells > 0;
                paths[1] += w.maskCells > 1;
            }
            Dispose(self);
        }
        if (!Same(ctx, outcome[0], outcome[1], finish ? "finish" : "update", seed)) return;
    }
    for (unsigned k = 0; k < (finish ? 2u : 8u); ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// ---- construction and destruction (0xbaa4e0, 0xbaa5d0, 0xbaa6b0) ----
enum class Life { kConstruct, kDestruct, kDelete };
void RunLifetime(difftest::Context &ctx, Life life)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    const auto construct = ctx.Original<CtorFn>(0xbaa4e0);
    const auto destruct = ctx.Original<DtorFn>(0xbaa5d0);
    const auto destroy = ctx.Original<DeleteFn>(0xbaa6b0);
    Harness harness;
    unsigned paths[3] = {};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaa4e0 + uint32_t(life));
        const World w = Draw(gen, Mode::kLifetime);
        const uint32_t flags = gen() % 4;
        uint8_t pattern[Self::kSize];
        for (auto &byte : pattern) byte = uint8_t(gen() % 3 ? gen() : 0xcd);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            if (life == Life::kConstruct) {
                std::memcpy(gStore, pattern, sizeof gStore);
                AllocLog::Begin();
                ctx.Mark(side ? "ours" : "original");
                void *const result = side ? static_cast<void *>(Adapters::Construct(reinterpret_cast<Self *>(gStore)))
                                          : construct(gStore);
                AllocLog::End();
                outcome[side] = Take(result == gStore);
                uint32_t words[Self::kSize / 4];
                std::memcpy(words, gStore, sizeof words);
                std::memcpy(&outcome[side].emplace_back(), pattern, 4);
                outcome[side].push_back(words[0] != outcome[side].back() && words[0] != 0); // the vtable word: by role
                for (unsigned i = 1; i < Self::kSize / 4; ++i) outcome[side].push_back(words[i]);
                Self *const self = reinterpret_cast<Self *>(gStore);
                self->Self::~Self(); // empty lists: nothing to free
                continue;
            }
            if (life == Life::kDestruct) AddRange(gStore, sizeof gStore, kObjectTag);
            AllocLog::Begin();
            void *const where = life == Life::kDelete ? ::operator new(Self::kSize) : static_cast<void *>(gStore);
            Self *const self = Build(w, where);
            ctx.Mark(side ? "ours" : "original");
            uint32_t result = 0;
            if (life == Life::kDestruct) {
                if (side) Adapters::Destruct(self);
                else destruct(self);
            } else {
                void *const back = side ? static_cast<void *>(Adapters::DeletingDestruct(self, nullptr, flags))
                                        : destroy(self, flags);
                result = back == where;
            }
            AllocLog::End();
            outcome[side] = Take(result);
            DumpRefs(outcome[side]);
            if (life == Life::kDelete && !(flags & 1)) ::operator delete(where);
            if (side == 1) {
                paths[0] += w.layerCells > 0 && w.maskCells > 0;
                paths[1] += w.bigAlphas;
                paths[2] += w.layers > 0 && w.masks > 0;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "lifetime", seed)) return;
    }
    if (life != Life::kConstruct)
        for (unsigned k = 0; k < 3; ++k)
            if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

} // namespace compstrat_test

// SG_CompositedStrategy_Update (0xbad630, slot 4, thiscall, ret 0xc): the image lists either already loaded (drawn
// cells, null layers and null masks among them, the masks at least as many as the layers) or empty (the update loads
// them: mask names at least as many as layer names, ORIGINAL-BUG otherwise); the strategy's slots 7-10 mostly succeed.
DIFF_TEST(SG_CompositedStrategy_Update, 0xbad630) { RunUpdate(ctx, false); }

// SG_CompositedStrategy_Finish (0xbad590, slot 5, thiscall): the same objects; both lists released, storage kept.
DIFF_TEST(SG_CompositedStrategy_Finish, 0xbad590) { RunUpdate(ctx, true); }

// SG_CompositedStrategy_Construct (0xbaa4e0, thiscall, returns this): over drawn bytes; every word but the vtable's
// compared (that one by role: written, not null).
DIFF_TEST(SG_CompositedStrategy_Construct, 0xbaa4e0) { RunLifetime(ctx, Life::kConstruct); }

// SG_CompositedStrategy_Destruct (0xbaa5d0, thiscall): a drawn object (names on the heap and not, cells holding images,
// a 0x1100-byte alpha list a quarter of the time: the aligned block); the releases and frees in order.
DIFF_TEST(SG_CompositedStrategy_Destruct, 0xbaa5d0) { RunLifetime(ctx, Life::kDestruct); }

// SG_CompositedStrategy_DeletingDestruct (0xbaa6b0, slot 6, thiscall (flags), ret 4): a drawn object on the heap, flags
// 0-3 (bit 0 frees the object; bit 1 means nothing to a scalar deleting destructor).
DIFF_TEST(SG_CompositedStrategy_DeletingDestruct, 0xbaa6b0) { RunLifetime(ctx, Life::kDelete); }
