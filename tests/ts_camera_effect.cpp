// cTSCameraEffect (lane 261126i; src/ts/cTSCameraEffect.h): original vs ours.
//
//   CameraEffect_Construct   0xc074f0 the constructor (a random block; every byte after it; the destructor 0xc075a0 then
//                            run through the +4 face's slot 0 with flags 0)
//   CameraEffect_Slots       0xc08b90 Create, then the slots through the object's own vtable (the original's bodies on
//                            one side, ours on the other): Attach 0xc08160, Start 0xc08530, Stop 0xc08a00, AddToScene
//                            0xc07d70 (with Shake 0xc076c0, ApplyCamera 0xc07a10, IsConstantZero 0xc082a0, YawOf
//                            0xc082d0), Update 0xc083b0, HandleEvent 0xc083a0, QueryInterface 0xc08360 on the +0xc
//                            face; ApplyViewerTexture 0xc08050 from Start and Stop; at the end the deleting destructor
//                            0xc07690 through its +4 thunk 0xc07683 (flags 0: the block compared after it; flags 1: freed)
//                            or Release (slot 13) from a count of one, the frees by size.
//
// Fakes (ids): the owners (a cITSEffectsManager: slot 43 GetCamera, slot 44 GetDebugValue) 600 / 601, the viewer 610, the
// textures 620 / 621, the texture manager (the cache 0x10f8f94) 630, the framework (0x10c9378: slot 5 answers the common
// system) 640, the common system (slot 3 the manager or null) 641, the camera controller manager 642, and two camera
// controllers, each a block {face +0, vbptr +4, virtual base +8} (registered ranges 0x0c000000 / 0x0c010000) whose +0 face
// answers as 650 / 651 (GetName) and whose cIAbstractBehavior base as 660 / 661 (counts; OnQuery notes the event's table
// and its values by event id). The image's two shake tables (0x10fd408, 0x10fd414) and ours start empty on each side, so
// the first Attach builds them on both; they are noted after every Attach.
//
// The viewer's script changes before every step: the owners' viewer (or null) and texture id (-1 among them), the viewer's
// entry count (0 and -1 among them), its entry's clips, its target size (0 and above 2^31), its texture state answers;
// the active controller (or none), the one ActivateController switches to; the common system's manager is null only while
// the effect holds no controller (with one, the original's Start holds through null: ORIGINAL-BUG in the source).
//
// Narrowings: the destructor leaves each side's base tables (the game's cTSEffectBase / cRZRefCount, ours
// cITSComponentEffect / cRZRefCount): both are mapped to one "destroyed" code per face (decisions 2026-11-22). Fields the
// constructor leaves uninitialised (+0x1c..+0x6c, +0x71..+0x7f, +0x9c) are filled alike on both sides after Create (the
// game reads them before Update / Start sets them; they are compared, the fill being the same); the fill keeps the
// progress in [0, 1] and the phase finite, as Start leaves them (a list curve read outside [0, 1] reads past its values).
#include "sgfx.h"

#include "free_recorder.h"
#include "shape.h"
#include "test_helpers.h"
#include "ts/EffectsTransform.h"
#include "ts/cTSCameraEffect.h"
#include "ts/cTSCompDescription.h"

#include <array>
#include <bit>
#include <cstring>
#include <new>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

template <unsigned N> struct Slots {
    std::array<Slot, N> s{};
    constexpr Slots()
    {
        for (unsigned i = 0; i < N; ++i) s[i] = {0, Ret::Int, false, "", ""};
        if (N > 2) {
            s[1] = {0, Ret::Int, true, "AddRef", ""};
            s[2] = {0, Ret::Int, true, "Release", ""};
        }
    }
};

constexpr auto ViewerSlots()
{
    Slots<140> r;
    r.s[64] = {1, Ret::Int, true, "SetTranslation", "F3"};
    r.s[65] = {1, Ret::Int, true, "SetRotation", "F4"};
    r.s[92] = {3, Ret::Int, true, "Slot92", "aaf"};
    r.s[93] = {4, Ret::Int, true, "Slot93", "uW4af"};
    r.s[94] = {1, Ret::Int, true, "Slot94", "u"};
    r.s[105] = {0, Ret::Int, true, "GetTextureCount", ""};
    r.s[106] = {1, Ret::Int, true, "GetTexture", "u"};
    r.s[107] = {0, Ret::Int, true, "GetTextureDepthSurface", ""};
    r.s[108] = {0, Ret::Int, true, "Slot108", ""};
    r.s[110] = {1, Ret::Int, true, "GetTargetSize", "a"};
    r.s[113] = {0, Ret::Int, true, "Slot113", ""};
    r.s[123] = {0, Ret::Int, true, "Render", ""};
    r.s[132] = {2, Ret::Int, true, "SetPerspective", "uf"};
    r.s[134] = {3, Ret::Int, true, "SetNearFar", "uff"};
    r.s[135] = {3, Ret::Int, true, "SetOffsets", "uff"};
    r.s[138] = {0, Ret::Int, true, "GetEntryCount", ""};
    r.s[139] = {1, Ret::Int, true, "GetEntry", "u"};
    return r;
}
constexpr auto kViewerSlots = ViewerSlots();
constexpr drawfx::Iface kViewer{"cIViewerRefNode", 140, kViewerSlots.s.data(), false, drawfx::kTestTable};

constexpr auto OwnerSlots()
{
    Slots<45> r;
    r.s[43] = {0, Ret::Int, true, "GetCamera", ""};
    r.s[44] = {0, Ret::Int, true, "GetDebugValue", ""};
    return r;
}
constexpr auto kOwnerSlots = OwnerSlots();
constexpr drawfx::Iface kOwner{"cITSEffectsManager", 45, kOwnerSlots.s.data(), false, drawfx::kTestTable};

constexpr Slot kTexSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""}};
constexpr drawfx::Iface kTex{"Texture", 3, kTexSlots, false, drawfx::kTestTable};

constexpr auto TexManagerSlots()
{
    Slots<24> r;
    r.s[18] = {1, Ret::Int, true, "AddRefId", "u"};
    r.s[19] = {1, Ret::Int, true, "ReleaseId", "u"};
    return r;
}
constexpr auto kTexManagerSlots = TexManagerSlots();
constexpr drawfx::Iface kTexManager{"cITextureManager", 24, kTexManagerSlots.s.data(), false, drawfx::kTestTable};

constexpr auto FrameworkSlots()
{
    Slots<8> r;
    r.s[5] = {3, Ret::Int, true, "GetSystemService", "uua"};
    return r;
}
constexpr auto kFrameworkSlots = FrameworkSlots();
constexpr drawfx::Iface kFramework{"cIGZFrameWork", 8, kFrameworkSlots.s.data(), false, drawfx::kTestTable};

constexpr auto CommonSlots()
{
    Slots<4> r;
    r.s[3] = {0, Ret::Int, true, "GetCameraControllerManager", ""};
    return r;
}
constexpr auto kCommonSlots = CommonSlots();
constexpr drawfx::Iface kCommon{"cITSCommonSystem", 4, kCommonSlots.s.data(), false, drawfx::kTestTable};

constexpr auto ManagerSlots()
{
    Slots<42> r;
    r.s[20] = {1, Ret::Int, true, "ActivateController", "s"};
    r.s[26] = {0, Ret::Int, true, "Hold", ""};
    r.s[27] = {0, Ret::Int, true, "Unhold", ""};
    r.s[37] = {0, Ret::Int, true, "GetActiveController", ""};
    return r;
}
constexpr auto kManagerSlots = ManagerSlots();
constexpr drawfx::Iface kManager{"cITSCameraControllerManager", 42, kManagerSlots.s.data(), false, drawfx::kTestTable};

constexpr auto ControllerSlots()
{
    Slots<19> r;
    r.s[1] = {0, Ret::Int, false, "", ""}; // the face's own slots 1 / 2 are not counts: never called
    r.s[2] = {0, Ret::Int, false, "", ""};
    r.s[12] = {0, Ret::Int, true, "GetName", ""};
    return r;
}
constexpr auto kControllerSlots = ControllerSlots();
constexpr drawfx::Iface kController{"cITSCameraGenericController", 19, kControllerSlots.s.data(), false, drawfx::kTestTable};

constexpr auto BehaviorSlots()
{
    Slots<15> r;
    r.s[4] = {3, Ret::Int, true, "OnQuery", "uua"};
    return r;
}
constexpr auto kBehaviorSlots = BehaviorSlots();
constexpr drawfx::Iface kBehavior{"cIAbstractBehavior", 15, kBehaviorSlots.s.data(), false, drawfx::kTestTable};

// A camera controller as the effect reaches it: its own face, the vbptr, the virtual base (cIAbstractBehavior) at +8.
constexpr int32_t kVbTable[2] = {-4, 4};
struct Controller {
    void *face;
    const int32_t *vbptr;
    void *behavior;
};

constexpr uint32_t kFrameworkCell = 0x10c9378, kTextureManagerCell = 0x10f8f94;
constexpr uint32_t kShakeTables = 0x10fd408; // two std::vectors (first, last, end)
constexpr uint32_t kNone = 0xffffffffu;

enum : unsigned { kDevice, kId, kCount, kTexBase, kTexNull, kRef94, kEntries, kScaleBits }; // the viewer's script words
enum : unsigned { kActive, kNext };                                                          // the manager's

const char *const kNames[2] = {"Live", "A controller name longer than fifteen"};

struct World {
    Fake owners[2], viewer, textures[2], texman, framework, common, manager, names[2], behaviors[2];
    Controller ctrl[2];
    uint32_t size[3];
    uint32_t entry[12];
    cTSCameraDescription desc;
} gw;

Fake *TextureOrNull(uint32_t pick) { return pick < 2 ? &gw.textures[pick] : nullptr; }

template <unsigned W> uint32_t Word(Fake &f, const uint32_t *) { return f.value[W]; }

uint32_t GetTexture(Fake &f, const uint32_t *a)
{
    if ((f.value[kTexNull] >> (a[0] & 7)) & 1) return 0;
    return drawfx::P(&gw.textures[(f.value[kTexBase] + a[0]) % 2]);
}
uint32_t TargetSize(Fake &, const uint32_t *a)
{
    auto *into = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    into[0] = gw.size[0];
    into[1] = gw.size[1];
    into[2] = gw.size[2];
    return a[0];
}
uint32_t GetEntry(Fake &, const uint32_t *) { return drawfx::P(gw.entry); }

uint32_t GetSystemService(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = drawfx::P(&gw.common);
    ++gw.common.refs;
    return 1;
}
uint32_t ActiveController(Fake &f, const uint32_t *) { return f.value[kActive] < 2 ? drawfx::P(&gw.ctrl[f.value[kActive]]) : 0; }
uint32_t ActivateController(Fake &f, const uint32_t *)
{
    f.value[kActive] = f.value[kNext];
    return f.value[kActive] < 2;
}

// Event ids (the controller's OnQuery type) and the float count each event carries after its table.
unsigned EventFloats(uint32_t id)
{
    switch (id) {
    case 0xbb661105: return 3;                    // position
    case 0x2c851df7: case 0xccb772e6: return 4;   // orientation (angles / matrix)
    case 0x6c8fffa9: case 0x8c8ea211: return 1;   // orbit (frame / start)
    default: return 0;                            // rotate, zoom: the null event
    }
}
uint32_t OnQuery(Fake &, const uint32_t *a)
{
    const auto *event = reinterpret_cast<const uint32_t *>(uintptr_t(a[2]));
    drawfx::Note("event table", drawfx::Ptr(event[0]));
    for (unsigned i = 0, n = EventFloats(a[0]); i < n; ++i) drawfx::Note("event value", event[1 + i]);
    return 0;
}

void NoteWords(const char *label, const uint32_t *w, unsigned n)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = label;
    c.words.assign(w, w + n);
    drawfx::gLog.push_back(std::move(c));
}

// ---- the vtables ----

struct Faces3 {
    uint32_t w[3];
    uint32_t operator[](unsigned f) const { return w[f]; }
};
constexpr uint32_t kGameLive[3] = {0xe914fc, 0xe91538, 0xe91550};
constexpr uint32_t kGameDestroyed[3] = {0xe8bd68, 0xda2fa8, 0xe91550}; // cTSEffectBase +0, cRZRefCount's own, +0xc kept

template <class R, class... A> R CallSlot(const void *face, int slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

Faces3 FacesOf(const void *e)
{
    const auto *w = static_cast<const uint32_t *>(e);
    return {{w[0], w[1], w[3]}};
}

struct OurCameraTables {
    Faces3 live, destroyed;
};
const OurCameraTables &OurTables()
{
    static OurCameraTables t = [] {
        static cTSCameraDescription description;
        OurCameraTables v{};
        alignas(8) static uint8_t block[sizeof(cTSCameraEffect)];
        ::new (block) cTSCameraEffect(&description);
        v.live = FacesOf(block);
        CallSlot<void *>(block + 4, 0, uint32_t(0));
        v.destroyed = FacesOf(block);
        return v;
    }();
    return t;
}

uint32_t TableCode(uint32_t word)
{
    const OurCameraTables &ours = OurTables();
    const unsigned live = shape::FaceOf(word, 3, shape::GameTables{kGameLive}, ours.live);
    if (live != ~0u) return shape::kFaceCode | live;
    const unsigned destroyed = shape::FaceOf(word, 3, shape::GameTables{kGameDestroyed}, ours.destroyed);
    if (destroyed != ~0u) return shape::kFaceCode | 0x10 | destroyed;
    return word;
}

// ---- the description and the world ----

void RandomCurve(cTSEffectCurve &c, std::mt19937 &rng)
{
    c.mKind = cTSEffectCurve::kList;
    switch (rng() % 6) {
    case 0: case 1: c.mValues = {0.0f}; break; // the constant zero (IsConstantZero's yes)
    case 2: c.mValues = {-0.0f}; break;        // equal to zero: also yes
    case 3: c.mValues = {testhelp::FewOrUniform(rng, -2.0f, 2.0f)}; break;
    case 4: {
        c.mValues.clear();
        for (unsigned i = 0, n = 2 + rng() % 3; i < n; ++i) c.mValues.push_back(testhelp::FewOrUniform(rng, -2.0f, 2.0f, 4));
        break;
    }
    default:
        c.mKind = cTSEffectCurve::kWave;
        c.mValues = {rng() % 2 ? 1.0f : 0.25f, rng() % 2 ? 6.2831855f : 3.0f, testhelp::FewOrUniform(rng, -1.0f, 1.0f),
                     testhelp::FewOrUniform(rng, -1.0f, 1.0f)};
        break;
    }
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 2654435761u + 7u);
    for (unsigned i = 0; i < 2; ++i) {
        gw.owners[i].Reset<kOwner>(600 + i);
        gw.textures[i].Reset<kTex>(620 + i);
        gw.names[i].Reset<kController>(650 + i);
        gw.behaviors[i].Reset<kBehavior>(660 + i);
        gw.ctrl[i] = {nullptr, kVbTable, nullptr};
        gw.names[i].Embed(&gw.ctrl[i].face);
        gw.behaviors[i].Embed(&gw.ctrl[i].behavior);
        gw.names[i].Returns(12, rng() % 4 ? kNames[i] : "");
        gw.behaviors[i].On(4, &OnQuery);
        drawfx::AddRange(&gw.ctrl[i], sizeof(Controller), 0x0c000000u + (i << 16));
    }
    gw.viewer.Reset<kViewer>(610);
    gw.viewer.On(105, &Word<kCount>);
    gw.viewer.On(106, &GetTexture);
    gw.viewer.On(107, &Word<kRef94>);
    gw.viewer.On(108, &Word<kId>);
    gw.viewer.On(110, &TargetSize);
    gw.viewer.On(113, &Word<kDevice>);
    gw.viewer.On(138, &Word<kEntries>);
    gw.viewer.On(139, &GetEntry);
    gw.texman.Reset<kTexManager>(630);
    gw.framework.Reset<kFramework>(640);
    gw.framework.On(5, &GetSystemService);
    gw.common.Reset<kCommon>(641);
    gw.manager.Reset<kManager>(642);
    gw.manager.On(20, &ActivateController);
    gw.manager.On(37, &ActiveController);
    gw.manager.value[kActive] = rng() % 3;
    gw.common.Returns(3, &gw.manager);
    std::memset(gw.size, 0, sizeof gw.size);
    std::memset(gw.entry, 0, sizeof gw.entry);

    cells.Set(kFrameworkCell, &gw.framework);
    cells.Set(kTextureManagerCell, &gw.texman);
    for (uint32_t i = 0; i < 6; ++i) cells.Set(kShakeTables + 4 * i, 0u);
    std::vector<cTSCameraEffect::ShakePoint>().swap(cTSCameraEffect::sRandomShake);
    std::vector<cTSCameraEffect::ShakePoint>().swap(cTSCameraEffect::sSineShake);

    cTSCameraDescription &d = gw.desc;
    d.mFlags = rng() & 0x3ffff;
    if (rng() % 3 == 0) {
        // Sparse flags, and one of the controller word's bits alone (1, 6..12), so each bit's own test shows.
        static const uint32_t kControllerBits[] = {1, 6, 7, 8, 9, 10, 11, 12};
        d.mFlags = (rng() & rng() & rng() & 0x3ffff & ~0x1fc2u) | (1u << kControllerBits[rng() % 8]);
    }
    static const float kLives[] = {0.0f, -1.0f, 0.25f, 0.5f, 1.0f, 2.0f};
    d.mLife = kLives[rng() % 6];
    RandomCurve(d.mAmplitude, rng);
    RandomCurve(d.mFrequency, rng);
    static const float kAspects[] = {1.0f, 0.5f, 2.0f};
    d.mShakeAspect = kAspects[rng() % 3];
    static const uint32_t kTables[] = {0, 0, 1, 1, 2, 5};
    d.mTable = kTables[rng() % 6];
    for (cTSEffectCurve *c : {&d.mHeading, &d.mPitch, &d.mRoll, &d.mOrbit, &d.mFov, &d.mNearClip, &d.mFarClip}) RandomCurve(*c, rng);
    d.mZoom = uint8_t(int(rng() % 7) - 3);
    d.mRotate = uint8_t(int(rng() % 7) - 3);
    static const char *const kSelects[] = {"", "Live", "A selected controller of more than 15"};
    d.mSelect = kSelects[rng() % 3];
}

// A fresh script for the next step.
void Script(std::mt19937 &rng, const cTSCameraEffect *effect)
{
    static const uint32_t kIds[] = {kNone, kNone, 5, 0x77};
    for (Fake &o : gw.owners) {
        o.Returns(43, rng() % 5 ? &gw.viewer : nullptr);
        o.Returns(44, kIds[rng() % 4]);
    }
    Fake &v = gw.viewer;
    static const uint32_t kDevices[] = {0, 1, 0x100};
    v.value[kDevice] = kDevices[rng() % 3];
    v.value[kId] = kIds[rng() % 4];
    v.value[kCount] = rng() % 5;
    v.value[kTexBase] = rng() % 2;
    v.value[kTexNull] = rng() % 3 ? 0 : rng() & 0x1f;
    v.value[kRef94] = drawfx::P(TextureOrNull(rng() % 3));
    static const uint32_t kEntryCounts[] = {0, 1, 1, 2, kNone};
    v.value[kEntries] = kEntryCounts[rng() % 5];
    static const uint32_t kWidths[] = {640, 1024, 0, 0x80000001u}, kHeights[] = {480, 768, 1, 3};
    gw.size[0] = kWidths[rng() % 4];
    gw.size[1] = kHeights[rng() % 4];
    gw.size[2] = std::bit_cast<uint32_t>(1.0f);
    gw.entry[10] = std::bit_cast<uint32_t>(testhelp::FewOrUniform(rng, 0.1f, 10.0f));
    gw.entry[11] = std::bit_cast<uint32_t>(testhelp::FewOrUniform(rng, 10.0f, 1000.0f));
    if (rng() % 3 == 0) gw.manager.value[kActive] = rng() % 3;
    gw.manager.value[kNext] = rng() % 3;
    // A null manager only while the effect holds no controller (see the header).
    gw.common.Returns(3, effect->mTarget.Get() == nullptr && rng() % 6 == 0 ? nullptr : &gw.manager);
    drawfx::Note("script", {drawfx::Ptr(gw.owners[0].ret[43]), gw.owners[0].ret[44], drawfx::Ptr(gw.owners[1].ret[43]),
                            gw.owners[1].ret[44], v.value[kDevice], v.value[kId], v.value[kCount], v.value[kEntries],
                            gw.size[0], gw.size[1], gw.entry[10], gw.entry[11], gw.manager.value[kActive],
                            gw.manager.value[kNext], drawfx::Ptr(gw.common.ret[3])});
}

void NoteRefs()
{
    drawfx::Note("refs", {uint32_t(gw.owners[0].refs), uint32_t(gw.owners[1].refs), uint32_t(gw.viewer.refs),
                          uint32_t(gw.textures[0].refs), uint32_t(gw.textures[1].refs), uint32_t(gw.common.refs),
                          uint32_t(gw.manager.refs), uint32_t(gw.behaviors[0].refs), uint32_t(gw.behaviors[1].refs)});
}

const char *StringText(const uint8_t *s)
{
    const uint32_t capacity = *reinterpret_cast<const uint32_t *>(s + 0x14);
    return capacity > 15 ? *reinterpret_cast<const char *const *>(s) : reinterpret_cast<const char *>(s);
}

// The effect's fields (by offset, so the original's object reads the same way).
void NoteEffect(const void *e)
{
    const auto *w = static_cast<const uint32_t *>(e);
    const auto *b = static_cast<const uint8_t *>(e);
    drawfx::Note("faces", {TableCode(w[0]), TableCode(w[1]), TableCode(w[3]), w[2]});
    drawfx::Note("description", {uint32_t(w[4] == drawfx::P(&gw.desc)), w[5], drawfx::Ptr(w[6])});
    NoteWords("transform", w + 7, 21);
    drawfx::Note("state", {b[0x70], w[0x74 / 4], w[0x78 / 4], w[0x7c / 4], drawfx::Ptr(w[0x80 / 4]), w[0x9c / 4]});
    drawfx::Note("selected", {w[0x94 / 4], w[0x98 / 4]});
    sgfx::NoteText("selected text", StringText(b + 0x84));
}

void NoteShakeTables(bool isOriginal)
{
    for (unsigned t = 0; t < 2; ++t) {
        const uint32_t *first, *last;
        if (isOriginal) {
            const uint32_t *v = GameAddress<uint32_t>(kShakeTables + 12 * t);
            first = reinterpret_cast<const uint32_t *>(uintptr_t(v[0]));
            last = reinterpret_cast<const uint32_t *>(uintptr_t(v[1]));
        } else {
            const auto &v = t ? cTSCameraEffect::sSineShake : cTSCameraEffect::sRandomShake;
            first = reinterpret_cast<const uint32_t *>(v.data());
            last = first + 2 * v.size();
        }
        NoteWords("shake table", first, unsigned(last - first));
    }
}

void RandomTransform(fx::EffectsTransform &t, std::mt19937 &r)
{
    const auto value = [&r] {
        if (r() % 32 == 0) return std::bit_cast<float>(0x7fc00000u | (r() & 0x3fffffu) | (r() << 31));
        return testhelp::FewOrUniform(r, -2.0f, 2.0f);
    };
    t = fx::EffectsTransform{};
    t.flags = uint8_t(r() & 7);
    for (auto &row : t.m)
        for (float &c : row) c = value();
    t.scale = r() % 3 ? value() : 1.0f;
    t.translation = fx::Vector3{value(), value(), value()};
}

// The fields the constructor leaves alone, filled alike (see the header).
void Fill(void *e, std::mt19937 &rng)
{
    auto *b = static_cast<uint8_t *>(e);
    auto *f = reinterpret_cast<float *>(b + 0x1c);
    for (int i = 0; i < 21; ++i) f[i] = testhelp::FewOrUniform(rng, -2.0f, 2.0f);
    if (rng() % 4 == 0) // NaNs of either sign and any payload (Atan2's exits read the rotation's first column)
        for (int i = 0; i < 21; ++i)
            if (rng() % 3 == 0) f[i] = std::bit_cast<float>(0x7fc00000u | (rng() & 0x3fffffu) | (rng() << 31));
    for (int i = 0x71; i < 0x74; ++i) b[i] = uint8_t(rng());
    static const float kRates[] = {0.0f, 0.5f, 1.0f, 4.0f}, kProgress[] = {0.0f, 0.5f, 0.99f, 1.0f};
    *reinterpret_cast<float *>(b + 0x74) = kRates[rng() % 4];
    *reinterpret_cast<float *>(b + 0x78) = kProgress[rng() % 4];
    // The phase, with plants on whole tables (64 points): an odd count is the rounding fixup's case.
    static const float kPhases[] = {64.0f, 192.0f, 128.0f, 63.5f, 191.5f};
    // With no rate and no progress the shake adds frequency * 0, so the phase stays on the plant.
    if (rng() % 3 == 0) {
        *reinterpret_cast<float *>(b + 0x7c) = kPhases[rng() % 5];
        if (rng() % 2) *reinterpret_cast<float *>(b + 0x74) = *reinterpret_cast<float *>(b + 0x78) = 0.0f;
    } else {
        *reinterpret_cast<float *>(b + 0x7c) = std::uniform_real_distribution<float>(0.0f, 50.0f)(rng);
    }
    *reinterpret_cast<uint32_t *>(b + 0x9c) = uint32_t(rng());
}

using CreateFn = void *(__cdecl *)(const void *);
using ConstructFn = void *(__thiscall *)(void *, const void *);

} // namespace

DIFF_TEST(CameraEffect_Construct, 0xc074f0)
{
    const ConstructFn original = ctx.Original<ConstructFn>(0xc074f0);
    sgfx::CheckSides(ctx, "CameraEffect_Construct", 40, &Build, [&](bool isOriginal, std::mt19937 &rng) {
        alignas(8) uint8_t block[sizeof(cTSCameraEffect)];
        for (uint8_t &x : block) x = uint8_t(rng());
        void *e = isOriginal ? original(block, &gw.desc) : static_cast<void *>(::new (block) cTSCameraEffect(&gw.desc));
        drawfx::Note("result", uint32_t(e == block));
        auto *w = reinterpret_cast<uint32_t *>(block);
        drawfx::Note("faces", {TableCode(w[0]), TableCode(w[1]), TableCode(w[3])});
        drawfx::Note("description", uint32_t(w[4] == drawfx::P(&gw.desc)));
        NoteWords("words", w + 5, sizeof(block) / 4 - 5);
        CallSlot<void *>(block + 4, 0, uint32_t(0));
        drawfx::Note("destroyed faces", {TableCode(w[0]), TableCode(w[1]), TableCode(w[3])});
    });
}

DIFF_TEST(CameraEffect_Slots, 0xc08b90)
{
    const CreateFn original = ctx.Original<CreateFn>(0xc08b90);
    sgfx::CheckSides(ctx, "CameraEffect_Slots", 400, &Build, [&](bool isOriginal, std::mt19937 &rng) {
        void *e = isOriginal ? original(&gw.desc) : static_cast<void *>(cTSCameraEffect::Create(&gw.desc));
        auto *effect = static_cast<cTSCameraEffect *>(static_cast<cITSComponentEffect *>(e));
        auto *bytes = static_cast<uint8_t *>(e);
        Fill(e, rng);
        CallSlot<uint32_t>(e, 12); // AddRef: the count at one
        NoteEffect(e);
        static const float kSteps[] = {0.0f, 0.25f, 0.5f, 0.1f, 1e-3f, 2.0f, 0.25f, -0.05f};
        for (uint32_t step = 0; step < 24; ++step) {
            char mark[48];
            std::snprintf(mark, sizeof mark, "step %u", step);
            sgfx::MarkStep(ctx, mark);
            Script(rng, effect);
            const unsigned op = step == 0 ? 0 : rng() % 12;
            drawfx::Note("op", op);
            switch (op) {
            case 0: // Attach, with an owner (a null one would be dereferenced by the next Start / AddToScene)
                CallSlot<void>(e, 0, static_cast<void *>(&gw.owners[rng() % 2]));
                NoteShakeTables(isOriginal);
                break;
            case 1: case 2: CallSlot<void>(e, 2, uint32_t(rng())); break; // Start
            case 3: CallSlot<void>(e, 3, uint32_t(rng())); break;         // Stop
            case 4: case 5: case 6: case 7: {                             // AddToScene
                float dt = kSteps[rng() % 8];
                if (dt < 0.0f && !(effect->mProgress >= 0.5f)) dt = 0.25f; // keeps the progress in [0, 1]
                CallSlot<void>(e, 5, std::bit_cast<uint32_t>(dt), uint32_t(rng()));
                break;
            }
            case 8: { // Update
                fx::EffectsTransform local, parent;
                RandomTransform(local, rng);
                RandomTransform(parent, rng);
                CallSlot<void>(e, 6, static_cast<const void *>(&local), static_cast<const void *>(&parent));
                break;
            }
            case 9: { // HandleEvent
                static const uint32_t kKinds[] = {0xc, 0xb, 0xd, 0, 0x10c};
                drawfx::Note("handled", CallSlot<uint32_t>(e, 7, kKinds[rng() % 5], uint32_t(rng()), uint32_t(rng())) & 0xff);
                break;
            }
            default: { // QueryInterface on the message target face
                static const uint32_t kIids[] = {1, 0x452294aa, 0x452294ab, 0, 0x8c2fc5f2};
                void *out = reinterpret_cast<void *>(uintptr_t(0x5eed));
                const uint32_t r = CallSlot<uint32_t>(bytes + 0xc, 0, kIids[rng() % 5], static_cast<void **>(&out)) & 0xff;
                drawfx::Note("query", {r, out == bytes + 0xc ? 1u : drawfx::P(out)});
                break;
            }
            }
            NoteEffect(e);
            NoteRefs();
        }
        // The end: the deleting destructor through the count's face (flags 0 keeps the block), or Release from one.
        sgfx::MarkStep(ctx, "end");
        const bool free = rng() % 2 != 0;
        alignas(8) uint8_t after[sizeof(cTSCameraEffect)];
        difftest::FreeRecorder rec;
        uint32_t result;
        if (free) {
            result = CallSlot<uint32_t>(e, 13);
        } else {
            result = uint32_t(CallSlot<void *>(bytes + 4, 0, uint32_t(0)) == e);
            std::memcpy(after, e, sizeof(after));
        }
        rec.Stop();
        size_t sizes[4] = {};
        const size_t freed = rec.SortedSizes(sizes, 4);
        drawfx::Note("end", {uint32_t(free), result, uint32_t(freed), uint32_t(rec.Freed(e)), uint32_t(sizes[0]),
                             uint32_t(sizes[1]), uint32_t(sizes[2]), uint32_t(sizes[3])});
        if (!free) {
            const auto *w = reinterpret_cast<const uint32_t *>(after);
            drawfx::Note("destroyed faces", {TableCode(w[0]), TableCode(w[1]), TableCode(w[3]), w[2]});
            drawfx::Note("destroyed", {uint32_t(w[4] == drawfx::P(&gw.desc)), w[5], drawfx::Ptr(w[6]), after[0x70],
                                       drawfx::Ptr(w[0x80 / 4]), after[0x84], w[0x88 / 4], w[0x8c / 4], w[0x90 / 4],
                                       w[0x94 / 4], w[0x98 / 4]});
            ::operator delete(e);
        }
        NoteRefs();
    });
}
