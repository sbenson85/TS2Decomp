// Differential tests for cTSUIThumbnailFactoryCAS (src/ui/cTSUIThumbnailFactoryCAS.h), the pictures of Create-a-Sim (lane
// 261225zb). Its base classes: ui_thumbnail_factory_scene.cpp and ui_thumbnail_factory.cpp.
//
// Each factory is built on raw memory by its side's constructor and its functions run through copies of its side's vtables,
// in which the base's slots a test names are the test's fake; Create also runs through its hook row. The factory's own
// functions are not stood in for: RenderWithProperties 0x738ef5 runs DressSim 0x739b9d, GetViewerName 0x73969f and PlayPose
// 0x738c23, and DressSim runs FindPetBodyOptions 0xb60780 and the eyebrow filter (0x738da7, its destructor 0x738ab0), which
// a fake catalogue asks about its entries as the real one does. The outside is recording fakes (tests/drawfx_core.h)
// answering from a script seeded with the case. A log holds what the calls asked of the outside, the factory's fields, and
// each fake's reference count after the factory is gone.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, SetNodeTag 0xae78f0, ScaleSkeleton 0xae3cd0,
// AttachAnimation 0xae1f50, ApplyOutfitMorphs 0x3ad940, ParseKey 0xae6e60, HairColorKey 0xb5cce0.
//
// Not compared: how often and in what order the getters of the picture's description, the outfits, the catalogue's entries
// and the body part system's keys are asked (IsGetter). They return a field and change nothing (the outfit's 0x145520,
// 0x169f60, 0xba9f80; the entries' and the description's are of the same folded kind), so no caller can tell; the original
// asks some again where ours keeps the answer. What was answered shows in the calls made with it.
//
// Narrowings (what the callers and the engine's classes guarantee):
// - 0x738ef5 RenderWithProperties: the director makes the transform node (0x73924e reads its table unchecked), there is a
//   lighting manager with settings (0x73901d and 0x739026 likewise), and there is an outfit when a queue is made (0x739266
//   likewise): Init 0x73993a makes it when the thumbnail service takes the factory in.
// - 0x73969f GetViewerName: the name is not null (0x7397f4 reads its table unchecked).
// - 0x738c23 PlayPose: the name is not null (0x738c8d likewise).
// - 0x739b9d DressSim: there is an outfit (0x739be8 likewise), a picture of an outfit has one (0x73a1d3 on likewise), and
//   the first entry the catalogue finds is not null (0x73a09f, 0x73a503, 0x73a7a9 and 0x73aa36 call it unchecked).
//   FindPetBodyOptions 0xb60780 skips null entries, and is given them.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "fuzz_helpers.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "cas/cTSCASSystem.h" // HairColorKey
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIViewerRefNode.h"
#include "ui/cTSUIThumbnailFactoryCAS.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using Cas = cTSUIThumbnailFactoryCAS;
using Picture = Cas::cPicture;
using nGZSceneGraph::cICompositionTreeNode;
using U = uint32_t;

const vtpair::Entry kPairs[] = {
    {"cTSUIThumbnailFactoryCAS", Cas::kVTable, &Cas::OwnVTable},
    {"cTSUIThumbnailFactoryCAS_factory", Cas::kFactoryVTable, &Cas::OwnFactoryVTable},
};
REGISTER_VT_PAIRS(kPairs);

// The factory with the base's fields in reach.
struct Peek : Cas {
    using Cas::mAnimManager;
    using Cas::mAnimTimer;
    using Cas::mChoreoQueue;
    using Cas::mContext;
    using Cas::mDefaultHeight;
    using Cas::mDefaultWidth;
    using Cas::mModel;
    using Cas::mScene;
    using Cas::mTarget;
    using Cas::mTransform;
    using Cas::mViewer;
};
Peek &Fields(void *memory) { return *static_cast<Peek *>(memory); }

// ---- the fakes' interfaces ----

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
};
constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<Used> used, bool unknown)
{
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    if (unknown) {
        out[0] = Slot{2, Ret::Int, true, "QueryInterface", "ua"};
        out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
        out[2] = Slot{0, Ret::Int, true, "Release", ""};
    }
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), Ret::Int, true, u.name, u.kinds};
    return out;
}
#define FAKE_IFACE_OF(id, count, unknown, ...)                                                                       \
    constexpr auto id##Slots = Slots<count>({__VA_ARGS__}, unknown);                                                 \
    constexpr Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}
#define FAKE_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, true, __VA_ARGS__)
// An interface whose cIGZUnknown is a virtual base: its first slots are its own.
#define FAKE_VB_IFACE(id, count, ...) FAKE_IFACE_OF(id, count, false, __VA_ARGS__)

FAKE_IFACE(kPicture, 41, {3, "GetFraming", ""}, {5, "GetSubject", ""}, {7, "GetAge", ""}, {9, "GetGender", ""},
           {11, "GetSpecies", ""}, {13, "GetSkinTone", ""}, {15, "GetHairTone", ""}, {17, "GetOutfit", ""},
           {21, "GetMorphName", ""}, {23, "GetPetBodyOption", ""}, {25, "GetOverlayFamily", ""}, {27, "GetSkin", ""},
           {29, "GetCategory", ""}, {31, "GetParts", ""}, {37, "GetDefaultParts", "u"}, {40, "GetKeepBody", ""});
FAKE_IFACE(kBody, 89, {12, "SaveSnapshot", "u"}, {13, "RestoreSnapshot", "u"}, {16, "ClearStacks", ""},
           {22, "ApplyAll", "uuuuuu"}, {29, "CopyFrom", "abbbbbb"}, {33, "PushKind5", "a"}, {37, "ApplyPartGuid", "W4bb"},
           {42, "ExportModifierTexts", "a"}, {48, "AddMorph", "sfb"}, {54, "StoreBlockB8", "W4"}, {55, "GetBlockB8", ""},
           {58, "StoreKey", "uW4"}, {59, "GetKey", "u"}, {60, "StoreDword108", "u"}, {62, "StoreByte10C", "b"},
           {71, "SetAge", "u"}, {72, "AgeMask", ""}, {74, "StoreBlockC8", "W4"}, {75, "GetBlockC8", ""},
           {81, "ApplyToChildren", "uua"});
constexpr auto kOutfitSlots = [] {
    auto slots = Slots<116>({{13, "CopyAllFrom", "a"}, {21, "GetValidParts", ""}, {22, "GetAges", ""}, {23, "GetGenders", ""},
                             {24, "GetSpecies", ""}, {25, "GetAllowedParts", ""}, {27, "GetStretch", ""},
                             {28, "GetSkinTone", ""}, {29, "GetHairTone", ""}, {40, "GetFitness", ""},
                             {41, "GetActiveCategory", ""}, {44, "HasPartKeys", "uub"}, {50, "SetAges", "u"},
                             {51, "SetGenders", "u"}, {52, "SetSpecies", "u"}, {55, "SetSkinTone", "W4"},
                             {56, "SetHairTone", "W4"}, {57, "SetEyeColor", "W4"}, {58, "SetAltEyeColor", "W4"},
                             {59, "SetPetBodyOption", "uW4"}, {60, "SetCoatFlags", "u"}, {61, "SetCoatLayers", "a"},
                             {62, "SetPsdNames", "a"}, {63, "SetPbdNames", "a"}, {64, "SetPaccNames", "a"},
                             {65, "SetCoatShapeMod", "a"}, {67, "SetFitness", "u"}, {73, "SetPartKey", "uuW4"},
                             {84, "ClearAllPartKeys", ""}, {85, "ResetPetBodyOptions", ""}, {88, "LoadSkeletonModel", "a"},
                             {89, "SelectDefaultSkeleton", ""}, {90, "ApplyParts", "auubb"}, {92, "ApplyDefaultParts", "aa"},
                             {95, "MergeFrom", "a"}, {96, "SelectSkinToneParts", ""}, {111, "SetPartFlags", "ub"}},
                            true);
    slots[27].ret = Ret::Float;
    return slots;
}();
constexpr Iface kOutfit = {"kOutfit", 116, kOutfitSlots.data(), false, drawfx::kTestTable};
FAKE_IFACE(kCatalog, 48, {22, "FindType5", "abbbW4W4W4uu"}, {25, "FindType4", "abbbW4W4W4uu"},
           {26, "FindType4Matching", "aabu"}, {35, "FindType10", "abbbuW4"});
FAKE_IFACE(kSkinEntry, 31, {16, "GetCreator", ""}, {19, "GetAge", ""}, {20, "GetGender", ""}, {21, "GetSpecies", ""},
           {22, "GetParts", ""}, {25, "GetFlags", ""});
FAKE_IFACE(kTextureEntry, 14, {4, "GetSubtype", ""}, {5, "GetFamily", ""}, {8, "GetSkinTone", ""}, {9, "GetHairTone", ""});
FAKE_IFACE(kMeshEntry, 16, {3, "GetSkinEntryBase", ""}, {4, "GetSubtype", ""});
FAKE_IFACE(kOptionEntry, 7, {3, "GetSkinEntryBase", ""}, {4, "GetSubtype", ""}, {6, "GetFamily", ""});
FAKE_IFACE(kNode, 120, {22, "AddExtension", "a"}, {34, "GetParent", ""}, {45, "AddChild", "a"}, {46, "RemoveChild", "a"},
           {53, "GetLocalTransform", "a"});
FAKE_IFACE(kCom, 13, {3, "GetClassObject", "uua"});
FAKE_IFACE(kTextures, 30, {18, "AddRefId", "u"}, {19, "ReleaseId", "u"});
FAKE_IFACE(kSystem, 104, {26, "FindAnimation", "sab"}, {49, "GetLightingManager", ""});
FAKE_IFACE(kMaterials, 38, {18, "FlushPending", ""});
FAKE_IFACE(kResources, 6, {5, "GetPrivateResource", "W4uauu"});
FAKE_IFACE(kLighting, 26, {25, "LightSettings", ""});
FAKE_IFACE(kLightSettings, 10, {9, "Apply", "a"});
FAKE_IFACE(kPlain, 3, {0, "QueryInterface", "ua"});
FAKE_VB_IFACE(kQueue, 85, {0, "Stop", "b"}, {17, "AddHandler", "a"}, {30, "SetSkipFlag", "u"}, {35, "RefreshNodes", ""},
              {40, "CollectIKTargets", "b"});
FAKE_VB_IFACE(kAnimManager, 19, {6, "AddQueue", "a"}, {7, "RemoveQueue", "a"});
FAKE_VB_IFACE(kTimer, 19, {11, "GetTicks", ""});
FAKE_VB_IFACE(kHeldOnly, 1, {0, "none", ""}); // a handler, an animation, an animation's instance
// The factory's own slots a test puts fakes in.
FAKE_IFACE(kSelf, 35, {14, "SetUpScene", ""}, {15, "CleanUpScene", ""}, {16, "RenderFrame", "ua"}, {19, "SetModel", "aa"},
           {24, "LoadViewer", "ass"}, {26, "SetUpAnimation", ""}, {28, "UpdateAnimation", ""});

// The calls whose number and order are not compared (the header).
bool IsGetter(const drawfx::Call &call)
{
    const Iface *const iface = call.iface;
    if (iface == &kPicture || iface == &kSkinEntry || iface == &kTextureEntry || iface == &kMeshEntry || iface == &kOptionEntry)
        return call.slot > 2;
    if (iface == &kBody) return call.slot == 55 || call.slot == 59 || call.slot == 75;
    // The slots 21 to 41 and 44 ask; LoadSkeletonModel notes its call itself, but for the address it is handed.
    if (iface == &kOutfit) return (call.slot >= 21 && call.slot <= 41) || call.slot == 44 || call.slot == 88;
    return false;
}

// ---- the world ----

constexpr uint32_t kTextureManagerCell = 0x10f8f94, kStateServiceCell = 0x10cc458, kMaterialManagerCell = 0x10cc2cc,
                   kFrameworkCell = 0x10c9378, kSgSystemCell = 0x10cc29c, kBodyCell = 0x10faf70, kCatalogCell = 0x10faf74,
                   kResourcesCell = 0x10cc2d8;
constexpr unsigned kEntries = 4, kKeys = 6;

struct Key {
    uint32_t words[4];
};

// An object with a table of its own and up to four virtual bases with one each: a fake for every table.
struct FacesFake {
    static constexpr int32_t kBases[5] = {-4, 8, 12, 16, 20}; // from the base table pointer
    Fake face, base[4];
    struct {
        const void *table;
        const int32_t *bases;
        uint32_t pad;
        const void *baseTable[4];
    } object;

    template <const Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        for (unsigned i = 0; i < 4; ++i) base[i].Reset<kPlain>(id + 1 + i);
        object.bases = kBases;
        object.pad = 0;
        face.Embed(&object.table);
        for (unsigned i = 0; i < 4; ++i) base[i].Embed(&object.baseTable[i]);
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
};

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake self, picture, body, outfit, shown, catalog, com, textures, state, materials, resources, system, lighting, lightSettings;
    Fake context, holder, node, otherParent, viewer, scene, transform, model, simModel, newSimModel, room, newRoom;
    Fake skin[kEntries], texture[kEntries], mesh[kEntries], option[kEntries];
    FacesFake queue, oldQueue, choreoQueue, animManager, timer, handler[2], animation, instance;

    Key key[kKeys], bodyKey[2], skinTone, hairTone, zero;
    float placement[7];
    const char *morph;
    void *out;

    alignas(8) uint8_t object[sizeof(Cas)];
    void *primary[35], *face[10];

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list)[N]) { return list[args() % N]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    const Key *AnyKey() { return Chance(25) ? &zero : &key[Below(kKeys)]; }
    // A byte answer with junk above it.
    uint32_t Truth(uint32_t percent)
    {
        static const uint32_t yes[] = {1, 0x101, 0xab01}, no[] = {0, 0x100, 0xcafe0000};
        const bool answer = script() % 100 < percent;
        const uint32_t junk = script() % 3;
        return answer ? yes[junk] : no[junk];
    }
};
World gW;

template <class T> T *To(Fake *fake) { return reinterpret_cast<T *>(fake); }
template <class T> T *To(FacesFake &fake) { return reinterpret_cast<T *>(&fake.object); }
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }
template <class T> T &Field(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    At<void *>(out) = &fake;
}
void Give(uint32_t out, FacesFake &fake)
{
    ++fake.base[0].refs;
    At<void *>(out) = &fake.object;
}
template <class F> uint32_t GiveIf(uint32_t percent, uint32_t out, F &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if ((answer & 0xff) != 0) Give(out, fake);
    return answer;
}
uint32_t Hash(const char *text)
{
    if (text == nullptr) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h | 1;
}

void NoteLayers(uint32_t address)
{
    for (const nTSCASCore::CoatLayer &layer : At<nTSCASCore::CoatLayerVector>(address))
        Note("layer", {Hash(layer.mTexture.ToChar()), Hash(layer.mMask.ToChar()), layer.mMaskAmount});
}
uint32_t NoteNames(Fake &, const uint32_t *a)
{
    const auto &names = At<nTSCASCore::NameVector>(a[0]);
    Note("names", uint32_t(names.size()));
    for (const cRZString &name : names) Note("name", Hash(name.ToChar()));
    return 0;
}

constexpr uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x20, 0x40, 0x48, 0};
constexpr uint32_t kSpecies[] = {1, 2, 4, 8};
constexpr uint32_t kPetPartSets[] = {0, 0x40, 0x80, 0x100, 0x200, 0x280, 0x3d40, 0x480, 0x1200, 0x2100, 0x3fc0, 0x3fff, 0xa};

void BuildPicture()
{
    static const uint32_t species[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4};
    static const uint32_t subjects[] = {0, 0, 0, 1, 1, 2, 3, 3, 4, 5};
    static const char *const morphs[] = {"a morph", "a morph with a name longer than fifteen", ""};
    Fake &picture = gW.picture;
    picture.Reset<kPicture>(250);
    picture.AddFace(Picture::kIid, picture);
    picture.Returns(3, gW.Chance(95) ? gW.Below(0x1c) : uint32_t(gW.args()));
    picture.Returns(5, gW.Of(subjects));
    picture.Returns(7, gW.Below(8));
    picture.Returns(9, gW.Below(3));
    picture.Returns(11, gW.Of(species));
    picture.Returns(15, gW.AnyKey());
    picture.Returns(17, &gW.shown);
    picture.Returns(21, gW.Of(morphs));
    picture.Returns(23, gW.AnyKey());
    picture.Returns(25, gW.AnyKey());
    picture.Returns(27, gW.AnyKey());
    picture.Returns(29, gW.args()); // 16 bits, and junk
    picture.Returns(31, gW.args());
    picture.value[0] = gW.Below(4);
    picture.On(37, [](Fake &self, const uint32_t *a) { return a[0] == 1 ? self.value[0] : 0xbadu; });
    picture.Returns(40, gW.Truth(50));
}

void BuildOutfit(Fake &outfit, uint32_t id)
{
    static const uint32_t fitness[] = {1, 2, 2, 3};
    outfit.Reset<kOutfit>(id);
    outfit.Returns(21, gW.args());
    outfit.Returns(22, gW.Of(kAges));
    outfit.Returns(23, 1 + gW.Below(3));
    outfit.Returns(24, gW.Of(kSpecies));
    outfit.Returns(25, gW.Of(kPetPartSets));
    outfit.ReturnsFloat(27, float(gW.Below(100)) / 7.0f);
    outfit.Returns(28, gW.AnyKey());
    outfit.Returns(29, gW.AnyKey());
    outfit.Returns(40, gW.Of(fitness));
    outfit.Returns(41, gW.Below(0x2000));
    outfit.value[0] = gW.Truth(50);
    outfit.value[1] = gW.args() & 0x1fff;
    outfit.On(44, [](Fake &self, const uint32_t *a) {
        Note("HasPartKeys", {a[0], a[1], a[2] & 0xff}); // 0xb9a9e0 reads the byte
        return self.value[0];
    });
    outfit.On(61, [](Fake &, const uint32_t *a) { return NoteLayers(a[0]), 0u; });
    for (const unsigned slot : {62u, 63u, 64u}) outfit.On(slot, NoteNames);
    outfit.On(65, [](Fake &, const uint32_t *a) {
        const auto &mod = At<nTSCASCore::CoatShapeMod>(a[0]);
        Note("shape", {Hash(mod.mName.ToChar()), std::bit_cast<uint32_t>(mod.mAmount)});
        return 0u;
    });
    outfit.On(88, [](Fake &, const uint32_t *a) {
        Note("LoadSkeletonModel", At<void *>(a[0]) == nullptr);
        return GiveIf(90, a[0], gW.newSimModel);
    });
}

void BuildBody()
{
    Fake &body = gW.body;
    body.Reset<kBody>(252);
    // What it is told changes what it answers later, as in the real one.
    body.value[0] = gW.Of(kSpecies);
    body.On(71, [](Fake &self, const uint32_t *a) { return self.value[0] = a[0], 0u; });
    body.On(72, [](Fake &self, const uint32_t *) { return self.value[0]; });
    body.On(59, [](Fake &, const uint32_t *a) { return shape::P(&gW.bodyKey[a[0] & 1]); });
    body.On(29, [](Fake &, const uint32_t *) {
        for (Key &key : gW.bodyKey) key.words[0] ^= 0x5a5a;
        return 0u;
    });
    body.On(33, [](Fake &, const uint32_t *a) { return NoteLayers(a[0]), 0u; });
    body.On(42, [](Fake &, const uint32_t *a) {
        static const char *const names[] = {"one", "a second name longer than fifteen", ""};
        for (uint32_t n = gW.script() % 3; n; --n) At<nTSCASCore::NameVector>(a[0]).push_back(cRZString(names[gW.script() % 3]));
        return 0u;
    });
    body.Returns(55, &gW.skinTone);
    body.Returns(75, &gW.hairTone);
}

// Puts up to `most` of `entries` in the vector at `out`; null ones among them when `holes`.
void Find(uint32_t out, Fake (&entries)[kEntries], bool holes = false)
{
    auto &found = At<nTSCASCore::SkinPtrVector>(out);
    if (gW.script() % 100 < 30) return;
    for (uint32_t n = 1 + gW.script() % 4; n; --n) {
        if (holes && gW.script() % 4 == 0) found.push_back(nullptr);
        else found.push_back(&entries[gW.script() % kEntries]);
    }
}

// Offers the filter each entry, as 0xb7e2b0 does, and takes the first it accepts.
uint32_t FindMatching(Fake &, const uint32_t *a)
{
    auto *const filter = reinterpret_cast<nTSCASCore::cITSSkinBaseFilter *>(uintptr_t(a[1]));
    Note("filter", {filter->AddRef(), filter->Release(), filter->AcceptsType(4) ? 1u : 0u});
    void *out = nullptr;
    Note("filter", filter->QueryInterface(nTSCASCore::cITSSkinBaseFilter::kInterfaceId, &out) ? 1u : 0u);
    Note("outfit held", {uint32_t(gW.outfit.refs), uint32_t(gW.body.refs)});
    if (gW.script() % 8 == 0) Note("accepts null", filter->Accept(nullptr));
    bool found = false;
    for (unsigned i = 0; i < kEntries; ++i) {
        const bool accepted = filter->Accept(To<nTSCASCore::cITSSkinEntryBase>(&gW.skin[i]));
        Note("accepts", {i, accepted});
        if (!accepted || found) continue;
        At<nTSCASCore::SkinPtrVector>(a[0]).push_back(&gW.texture[i]);
        found = true;
    }
    return 0;
}

void BuildCatalog()
{
    static const uint32_t textures[] = {0, 1, 1, 10, 10, 0xc, 0xc, 0xb};
    static const uint32_t meshes[] = {0, 1, 0xb, 2, 5, 0xa, 0x100};
    static const uint32_t flags[] = {0, 0, 0, 1, 8, 6};
    gW.catalog.Reset<kCatalog>(253);
    gW.catalog.On(22, [](Fake &, const uint32_t *a) { return Find(a[0], gW.mesh), 0u; });
    gW.catalog.On(25, [](Fake &, const uint32_t *a) { return Find(a[0], gW.texture), 0u; });
    gW.catalog.On(26, FindMatching);
    gW.catalog.On(35, [](Fake &, const uint32_t *a) { return Find(a[0], gW.option, a[5] == 0), 0u; });
    // Tones the filter compares with the body part system's: often the same, often none.
    const auto tone = [](const Key &shown) { return gW.Chance(45) ? &shown : gW.AnyKey(); };
    for (unsigned i = 0; i < kEntries; ++i) {
        gW.skin[i].Reset<kSkinEntry>(260 + i);
        if (gW.Chance(92)) gW.skin[i].AddFace(nTSCASCore::cITSTextureOverlayEntry::kInterfaceId, gW.texture[i]);
        gW.skin[i].Returns(16, gW.Chance(85) ? &gW.zero : &gW.key[0]);
        gW.skin[i].Returns(19, gW.Chance(80) ? 0xffu : gW.Of(kAges));
        gW.skin[i].Returns(20, gW.Chance(80) ? 3u : gW.Below(4));
        gW.skin[i].Returns(21, gW.Chance(80) ? gW.outfit.ret[24] : gW.Of(kSpecies));
        gW.skin[i].Returns(22, gW.Of(kPetPartSets));
        gW.skin[i].Returns(25, gW.Of(flags));
        gW.texture[i].Reset<kTextureEntry>(270 + i);
        gW.texture[i].Returns(4, gW.Of(textures));
        gW.texture[i].Returns(5, gW.AnyKey());
        gW.texture[i].Returns(8, tone(gW.skinTone));
        gW.texture[i].Returns(9, tone(gW.hairTone));
        gW.mesh[i].Reset<kMeshEntry>(280 + i);
        gW.mesh[i].Returns(3, &gW.skin[i]);
        gW.mesh[i].Returns(4, gW.Of(meshes));
        gW.option[i].Reset<kOptionEntry>(290 + i);
        gW.option[i].Returns(3, &gW.skin[i]);
        gW.option[i].Returns(4, gW.Below(2));
        gW.option[i].Returns(6, gW.AnyKey());
    }
}

void BuildCom()
{
    gW.com.Reset<kCom>(200);
    gW.com.On(3, [](Fake &, const uint32_t *a) {
        switch (a[0]) {
        case 0xac598eac: return GiveIf(80, a[2], gW.outfit);
        case 0x65245517: return GiveIf(95, a[2], gW.holder);
        case 0x65246462: return Give(a[2], gW.node), 1u;
        case 0xdaff3bda: return GiveIf(92, a[2], gW.queue);
        case 0xa9de6c9c: return GiveIf(80, a[2], gW.handler[0]);
        case 0x68ece76a: return GiveIf(80, a[2], gW.handler[1]);
        default: return Note("unexpected class", a[0]), 0u;
        }
    });
}

void BuildWorld(uint32_t seed)
{
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.out = nullptr;
    drawfx::AddRange(gW.object, sizeof(gW.object), 0x71000000);
    drawfx::AddRange(&gW.out, sizeof(gW.out), 0x74000000);
    gW.zero = {};
    for (Key &key : gW.key)
        for (uint32_t &word : key.words) word = gW.args();
    gW.key[1] = {{0, 0, 0, 1}}; // nearly zero
    for (Key *key : {&gW.bodyKey[0], &gW.bodyKey[1], &gW.skinTone, &gW.hairTone})
        for (uint32_t &word : key->words) word = gW.args();
    for (float &w : gW.placement) w = float(int32_t(gW.args() % 20001) - 10000) / 1000.0f;

    BuildCom();
    BuildPicture();
    BuildOutfit(gW.outfit, 254);
    BuildOutfit(gW.shown, 255);
    BuildBody();
    BuildCatalog();
    gW.textures.Reset<kTextures>(201);
    gW.context.Reset<kPlain>(202);
    gW.materials.Reset<kMaterials>(203);
    gW.resources.Reset<kResources>(204);
    gW.resources.On(5, [](Fake &, const uint32_t *a) { return GiveIf(85, a[2], gW.newRoom); });
    gW.state.Reset<kSystem>(205);
    gW.state.On(26, [](Fake &, const uint32_t *a) { return GiveIf(85, a[1], gW.animation); });
    gW.system.Reset<kSystem>(206);
    gW.system.Returns(49, &gW.lighting);
    gW.lighting.Reset<kLighting>(207);
    gW.lighting.Returns(25, &gW.lightSettings);
    gW.lightSettings.Reset<kLightSettings>(208);

    uint32_t id = 300;
    for (Fake *node : {&gW.holder, &gW.node, &gW.otherParent, &gW.viewer, &gW.scene, &gW.transform, &gW.model, &gW.simModel,
                       &gW.newSimModel, &gW.room, &gW.newRoom})
        node->Reset<kNode>(id++);
    for (Fake *node : {&gW.simModel, &gW.newSimModel}) {
        node->Returns(34, gW.Or(gW.otherParent, 20));
        node->On(53, [](Fake &, const uint32_t *a) {
            std::memcpy(&At<float>(a[0]), gW.placement, sizeof(gW.placement));
            return a[0];
        });
    }
    gW.queue.Reset<kQueue>(500);
    gW.oldQueue.Reset<kQueue>(510);
    gW.choreoQueue.Reset<kQueue>(520);
    gW.animManager.Reset<kAnimManager>(530);
    gW.timer.Reset<kTimer>(540);
    gW.timer.face.Returns(11, gW.args());
    for (unsigned i = 0; i < 2; ++i) gW.handler[i].Reset<kHeldOnly>(550 + 10 * i);
    gW.animation.Reset<kHeldOnly>(570);
    gW.instance.Reset<kHeldOnly>(580);
}

// ---- stand-ins ----

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
void __cdecl StandTag(void *node, const char *tag) { Note("SetNodeTag", {Ptr(node), Hash(tag)}); }
U __cdecl StandScale(void *skeleton, float scale, uint32_t skipModel)
{
    Note("ScaleSkeleton", {Ptr(skeleton), std::bit_cast<uint32_t>(scale), skipModel});
    return gW.Truth(50);
}
U __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation, int32_t now, int32_t start,
                      uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11, void *blend, uint32_t a13,
                      uint32_t a14, uint32_t a15, uint32_t a16, const uint32_t *a17, void *a18, void *a19, uint32_t a20,
                      uint32_t a21)
{
    Note("AttachAnimation", {Ptr(target), Ptr(scene), Ptr(placement), Ptr(animation), uint32_t(now), uint32_t(start), a7, a8,
                             a9, a10, a11, Ptr(blend), a13, a14, a15, a16, Ptr(a18), Ptr(a19), a20, a21, *out == nullptr});
    Note("placement", {a17[0], a17[1], a17[2], a17[3], a17[4], a17[5], a17[6]});
    const uint32_t made = gW.script() % 8; // the instance and the answer apart
    if (made != 0) Give(shape::P(out), gW.instance);
    return gW.Truth(80);
}
void __cdecl StandMorphs(int32_t age, uint32_t flags, void *queue)
{
    Note("ApplyOutfitMorphs", {uint32_t(age), flags, Ptr(queue)});
}
U __cdecl StandParse(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *ext)
{
    Note("ParseKey", {Hash(key), preset, Hash(ext), out->value, out->id, out->hash24, out->crc32});
    *out = {preset, Hash(key) ^ 1, Hash(key) ^ 2, Hash(key) ^ 3};
    return 1;
}
Key *__cdecl StandHairColor(Key *out, uint32_t ages, uint32_t genders, const Key *tone)
{
    Note("HairColorKey", {ages, genders, tone->words[0], tone->words[1], tone->words[2], tone->words[3]});
    *out = {{ages, genders, tone->words[2], tone->words[3]}};
    return out;
}

// The game's heap is ours, so either side's containers can be freed by the other.
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn tag{0xae78f0, &nGZSceneGraph::SetNodeTag, &StandTag};
    shape::StandIn scale{0xae3cd0, &nGZSceneGraph::ScaleSkeleton, &StandScale};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
    shape::StandIn morphs{0x3ad940, &ApplyOutfitMorphs, &StandMorphs};
    shape::StandIn parse{0xae6e60, &StringKeyParser::ParseKey, &StandParse};
    shape::StandIn hairColor{0xb5cce0, &nTSCASCore::HairColorKey, &StandHairColor};
};

// ---- the factory ----

enum Route { kOriginal, kOurs };

using Construct = void *(__thiscall *)(void *);
using Destruct = void(__thiscall *)(void *);

// A function that is not a slot: the original's, or ours.
template <class Fn, class Ours> Fn Pick(difftest::Context &ctx, Route route, uint32_t rva, Ours ours)
{
    return route == kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(const_cast<void *>(shape::CodeOf(ours)));
}

void BuildObject(difftest::Context &ctx, void *memory, Route route)
{
    std::memset(memory, 0x5e, sizeof(Cas));
    if (route == kOriginal) Note("constructed", ctx.Original<Construct>(0x73899a)(memory) == memory);
    else Note("constructed", static_cast<void *>(::new (memory) Cas) == memory);
}

// Notes every word of a new factory but the two tables' (which are its side's), its lock's block and the head of the
// light nodes' set; of the word at +0x70 only the bool. The base's constructor 0x7cb058 leaves the model's size and the
// picture's place (+0x38 to +0x53) unset: they are compared where the memory held the same pattern on both sides before.
void NoteNewFactory(const void *memory, Route route, bool patterned)
{
    const auto *const words = static_cast<const uint32_t *>(memory);
    const vtpair::Side side = route == kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
    Note("tables", {vtpair::IsTableOf(words[0], side, Cas::kVTable), vtpair::IsTableOf(words[4], side, Cas::kFactoryVTable)});
    for (unsigned i = 1; i < sizeof(Cas) / 4; ++i)
        if (i != 4 && i != 0xc / 4 && i != 0x5c / 4 && (patterned || i < 0x38 / 4 || i >= 0x54 / 4))
            Note("built", {i, i == 0x70 / 4 ? words[i] & 0xff : words[i]});
}

// Gives the factory copies of its tables, with the fake self in `patched`.
void UseTables(void *memory, std::initializer_list<unsigned> patched)
{
    std::memcpy(gW.primary, *static_cast<void **>(memory), sizeof(gW.primary));
    std::memcpy(gW.face, static_cast<void **>(memory)[4], sizeof(gW.face));
    gW.self.Reset<kSelf>(240);
    gW.self.On(14, [](Fake &, const uint32_t *) { return gW.Truth(92); });
    gW.self.On(16, [](Fake &, const uint32_t *) { return gW.Truth(60); });
    gW.self.On(24, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.self.On(26, [](Fake &, const uint32_t *) { return gW.Truth(88); });
    gW.self.On(28, [](Fake &, const uint32_t *) { return gW.Truth(50); });
    gW.self.Embed(memory);
    for (const unsigned slot : patched) gW.primary[slot] = gW.self.etable[slot];
    static_cast<void **>(memory)[0] = gW.primary;
    static_cast<void **>(memory)[4] = gW.face;
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

using NodeRef = cRZAutoRefCount<cICompositionTreeNode>;
using QueueRef = cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue>;
using OutfitRef = cRZAutoRefCount<nTSCASCore::cITSSimOutfitData>;

// Everything the factory can hold, each with a chance of being missing.
void FillObject(void *memory)
{
    Peek &o = Fields(memory);
    o.mContext = To<cITSUIThumbnailFactoryContext>(gW.Or(gW.context, 20));
    o.mTransform = To<nGZSceneGraph::cITransformNode>(gW.Or(gW.transform, 20));
    o.mScene = To<nGZSceneGraph::cISceneNode>(gW.Or(gW.scene, 20));
    o.mModel = To<cICompositionTreeNode>(gW.Or(gW.model, 8));
    o.mViewer = To<nGZSceneGraph::cIViewerRefNode>(gW.Or(gW.viewer, 20));
    o.mAnimManager = To<nGZSceneDBAnim::cIAnimManager>(gW.animManager);
    if (gW.Chance(92)) o.mAnimTimer = To<nGZSceneDBAnim::cIAnimTimer>(gW.timer);
    if (gW.Chance(92)) o.mChoreoQueue = To<nGZSceneDBAnim::cIChoreoQueue>(gW.choreoQueue);
    Field<uint8_t>(memory, 0x70) = uint8_t(gW.Below(2));
    if (gW.Chance(30)) Field<QueueRef>(memory, 0x74) = To<nGZSceneDBAnim::cIChoreoQueue>(gW.oldQueue);
    if (gW.Chance(70)) Field<NodeRef>(memory, 0x78) = To<cICompositionTreeNode>(&gW.simModel);
    if (gW.Chance(60)) Field<NodeRef>(memory, 0x7c) = To<cICompositionTreeNode>(&gW.room);
    if (gW.Chance(70)) Field<OutfitRef>(memory, 0x80) = To<nTSCASCore::cITSSimOutfitData>(&gW.outfit);
}

void NoteObject(void *memory)
{
    Peek &o = Fields(memory);
    Note("object", {o.mRefCount, Ptr(o.mContext.Get()), Ptr(o.mTransform.Get()), Ptr(o.mScene.Get()), Ptr(o.mModel.Get()),
                    Ptr(o.mViewer.Get()), Ptr(o.mAnimManager.Get()), Ptr(o.mAnimTimer.Get()), Ptr(o.mChoreoQueue.Get()),
                    o.mTarget.mId, uint32_t(o.mDefaultWidth), uint32_t(o.mDefaultHeight)});
    Note("own", {Field<uint8_t>(memory, 0x70), Ptr(Field<void *>(memory, 0x74)), Ptr(Field<void *>(memory, 0x78)),
                 Ptr(Field<void *>(memory, 0x7c)), Ptr(Field<void *>(memory, 0x80))});
}

void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}
void NoteResult(uint32_t result) { Note("result", result & 0xff); }

void SetCells(drawfx::Cells &cells)
{
    cells.Set(kTextureManagerCell, &gW.textures);
    cells.Set(kStateServiceCell, &gW.state);
    cells.Set(kMaterialManagerCell, &gW.materials);
    cells.Set(kSgSystemCell, &gW.system);
    cells.Set(kBodyCell, &gW.body);
    cells.Set(kCatalogCell, &gW.catalog);
    cells.Set(kResourcesCell, &gW.resources);
    cells.Set(kFrameworkCell, 0u); // an empty cell is filled from the framework: none here
}

// Something the original must have done in some case: a call of a fake's slot, or a note.
struct Scenario {
    const char *label;
    const Iface *iface;
    unsigned slot;
    const char *note = "";
};

// Runs `side(route, seed)` on both routes; the logs must be the same.
template <class OneSide>
void CompareSides(difftest::Context &ctx, const char *name, uint32_t seeds, std::initializer_list<Scenario> scenarios, OneSide side)
{
    Stands stands;
    std::vector<uint64_t> seen(scenarios.size());
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        const auto original = side(kOriginal, seed);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        size_t i = 0;
        for (const Scenario &s : scenarios) {
            for (const drawfx::Call &call : original.first)
                if (s.iface ? call.iface == s.iface && call.slot == s.slot : !call.iface && std::strcmp(call.note, s.note) == 0)
                    ++seen[i];
            ++i;
        }
        const auto ours = side(kOurs, seed);
        if (!drawfx::Same(ctx, original.first, ours.first, name, seed, ours.second)) return;
    }
    size_t i = 0;
    for (const Scenario &s : scenarios) fuzz::RequireOccurred(ctx, s.label, seen[i++], 5);
}

// `call` makes the call and notes what it answered, on a factory with the fake self in the slots `patched`.
template <class Call>
void Compare(difftest::Context &ctx, const char *name, uint32_t seeds, std::initializer_list<unsigned> patched,
             std::initializer_list<Scenario> scenarios, Call call)
{
    CompareSides(ctx, name, seeds, scenarios, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
                BuildObject(ctx, gW.object, route);
                UseTables(gW.object, patched);
                Fields(gW.object).mRefCount = 5;
                FillObject(gW.object);
                drawfx::gLog.clear();
            },
            [&] {
                call(route);
                NoteObject(gW.object);
                CallSlot(gW.object, 0, 7, 0u); // the destructor
                NoteRefs();
                std::erase_if(drawfx::gLog, IsGetter);
            });
    });
}

void SetOutfit() { Field<OutfitRef>(gW.object, 0x80) = To<nTSCASCore::cITSSimOutfitData>(&gW.outfit); }

using DressSimFn = void(__thiscall *)(void *, void *, void *);
DressSimFn DressSimOf(difftest::Context &ctx, Route route) { return Pick<DressSimFn>(ctx, route, 0x739b9d, &Cas::DressSim); }

} // namespace

// The constructor, the destructor 0x738b00, and the deleting destructor 0x738bdf in slot 7 and through Release.
DIFF_TEST(ThumbnailFactoryCas_Life, 0x73899a)
{
    CompareSides(ctx, "Life", 200, {{"a factory deleted", nullptr, 0, "block"}}, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
            },
            [&] {
                void *const block = ::operator new(sizeof(Cas));
                drawfx::AddRange(block, sizeof(Cas), 0x73000000);
                BuildObject(ctx, block, route);
                NoteNewFactory(block, route, true);
                UseTables(block, {});
                FillObject(block);
                Fields(block).mRefCount = 1;

                const uint32_t flags = gW.Below(4), how = gW.Below(3);
                shape::DeleteRecorder deletes;
                void *returned = nullptr;
                uint32_t released = 0;
                deletes.Begin();
                if (how == 0 && route == kOriginal) ctx.Original<Destruct>(0x738b00)(block);
                else if (how == 0) static_cast<Cas *>(block)->Cas::~Cas();
                else if (how == 1) returned = CallSlot<void *>(block, 0, 7, flags);
                else released = CallSlot(block, 16, 2);
                deletes.End();
                Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
                for (int i = 0; i < deletes.Count(); ++i)
                    Note("block", {deletes.At(i).block == block, uint32_t(deletes.At(i).size)});
                NoteRefs();
                const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
                deletes.Release();
                if (kept) ::operator delete(block);
            });
    });
}

// The director's factory: a new factory by its thumbnail face, with no reference counted. Ours through the hook row.
DIFF_TEST(ThumbnailFactoryCas_Create, 0x739616)
{
    CompareSides(ctx, "Create", 3, {}, [&](Route route, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side(
            [&] {
                BuildWorld(seed);
                SetCells(cells);
            },
            [&] {
                using Fn = void *(__cdecl *)();
                const Fn create = route == kOriginal ? ctx.Original<Fn>(0x739616)
                                                     : reinterpret_cast<Fn>(hookedtable::HookAt(0x739616)->replacement);
                auto *const made = static_cast<uint8_t *>(create());
                NoteNewFactory(made - 16, route, false);
                Note("counted", CallSlot(made, 0, 1));
                Note("counted", CallSlot(made, 0, 2)); // the last: the factory is gone
            });
    });
}

DIFF_TEST(ThumbnailFactoryCas_Init, 0x73993a)
{
    Compare(ctx, "Init", 200, {}, {{"an outfit made", &kCom, 3}, {"an outfit prepared", &kOutfit, 111}},
            [](Route) { NoteResult(CallSlot(gW.object, 16, 4)); });
}

DIFF_TEST(ThumbnailFactoryCas_Shutdown, 0x73ab1b)
{
    Compare(ctx, "Shutdown", 200, {}, {}, [](Route) { NoteResult(CallSlot(gW.object, 16, 5)); });
}

// Slot 12 does nothing (the folded body 0x1474b0, not hooked).
DIFF_TEST(ThumbnailFactoryCas_AddSubject, 0x1474b0)
{
    Compare(ctx, "AddSubject", 3, {}, {}, [](Route) { NoteResult(CallSlot(gW.object, 0, 12, gW.args(), gW.args())); });
}

// Every framing of every kind of Sim.
DIFF_TEST(ThumbnailFactoryCas_GetViewerName, 0x73969f)
{
    using Fn = bool(__thiscall *)(void *, void *, cRZString *);
    Compare(ctx, "GetViewerName", 3, {}, {{"a name", nullptr, 0, "viewer"}}, [&](Route route) {
        const Fn get = Pick<Fn>(ctx, route, 0x73969f, &Cas::GetViewerName);
        cRZString name("untouched");
        NoteResult(get(gW.object, nullptr, &name));
        Note("viewer", Hash(name.ToChar()));
        for (uint32_t species = 0; species < 6; ++species)
            for (uint32_t framing = 0; framing < 0x1d; ++framing)
                for (uint32_t age = 0; age < 5; ++age) {
                    gW.picture.Returns(3, framing);
                    gW.picture.Returns(7, age);
                    gW.picture.Returns(11, species);
                    NoteResult(get(gW.object, &gW.picture, &name));
                    Note("viewer", Hash(name.ToChar()));
                }
    });
}

DIFF_TEST(ThumbnailFactoryCas_PlayPose, 0x738c23)
{
    using Fn = bool(__thiscall *)(void *, const cRZString *, void *);
    Compare(ctx, "PlayPose", 600, {}, {{"a pose attached", nullptr, 0, "AttachAnimation"}}, [&](Route route) {
        const cRZString name(gW.Chance(50) ? "a pose" : "a pose with a name longer than fifteen");
        void *const queue = gW.Chance(10) ? nullptr : static_cast<void *>(&gW.queue.object);
        NoteResult(Pick<Fn>(ctx, route, 0x738c23, &Cas::PlayPose)(gW.object, &name, queue));
    });
}

DIFF_TEST(FindPetBodyOptions, 0xb60780)
{
    using Fn = void(__cdecl *)(uint32_t, uint32_t, Key *);
    Compare(ctx, "FindPetBodyOptions", 1000, {}, {{"the catalogue asked", &kCatalog, 35}}, [&](Route route) {
        Key found[4]; // two, and what must stay as it is
        std::memset(found, 0x5e, sizeof(found));
        const uint32_t species = gW.Of(kSpecies), parts = gW.Chance(80) ? gW.Of(kPetPartSets) : uint32_t(gW.args());
        Pick<Fn>(ctx, route, 0xb60780, &nTSCASCore::FindPetBodyOptions)(species, parts, found + 1);
        for (const Key &key : found) Note("key", {key.words[0], key.words[1], key.words[2], key.words[3]});
    });
}

DIFF_TEST(ThumbnailFactoryCas_DressSim, 0x739b9d)
{
    Compare(ctx, "DressSim", 6000, {},
            {{"an outfit merged", &kOutfit, 95},
             {"a pet's outfit copied", &kOutfit, 13},
             {"a skin worn", &kOutfit, 73},
             {"a pet's shape kept", &kBody, 42},
             {"a pet's ears or tail", &kOutfit, 59},
             {"a pet's mesh overlay", &kCatalog, 22},
             {"a mesh overlay's flag", &kBody, 62},
             {"default parts", &kOutfit, 92},
             {"a pet's default parts", &kBody, 81}},
            [&](Route route) {
                SetOutfit();
                Fake *const parent = gW.Or(gW.node, 2), *const picture = gW.Or(gW.picture, 2);
                DressSimOf(ctx, route)(gW.object, parent, picture);
            });
}

// The eyebrows a picture of a human's shape gets: the filter's slot 3 (cEyeBrowFilter::Accept) on the catalogue's entries,
// and its references to the outfit and the body part system, which its destructor 0x738ab0 lets go.
DIFF_TEST(ThumbnailFactoryCas_EyeBrowFilter, 0x738da7)
{
    uint64_t accepted = 0;
    Compare(ctx, "EyeBrowFilter", 3000, {},
            {{"an entry judged", nullptr, 0, "accepts"}, {"a filter ended", nullptr, 0, "filter"}}, [&](Route route) {
                SetOutfit();
                gW.picture.Returns(5, uint32_t(caspicture::kMorph));
                gW.picture.Returns(11, uint32_t(caspicture::kHuman));
                DressSimOf(ctx, route)(gW.object, &gW.node, &gW.picture);
                Note("outfit held", {uint32_t(gW.outfit.refs), uint32_t(gW.body.refs)});
                for (const drawfx::Call &call : drawfx::gLog)
                    if (!call.iface && std::strcmp(call.note, "accepts") == 0) accepted += call.words[1];
            });
    fuzz::RequireOccurred(ctx, "eyebrows accepted", accepted, 200);
}

DIFF_TEST(ThumbnailFactoryCas_RenderWithProperties, 0x738ef5)
{
    Compare(ctx, "RenderWithProperties", 4000, {14, 15, 16, 19, 24, 26, 28},
            {{"a room loaded", &kResources, 5},
             {"a frame drawn", &kSelf, 16},
             {"a viewer loaded", &kSelf, 24},
             {"a pose attached", nullptr, 0, "AttachAnimation"},
             {"a fat Sim", nullptr, 0, "ApplyOutfitMorphs"},
             {"the body part system put back", &kBody, 13},
             {"a queue taken off", &kAnimManager, 7}},
            [](Route) {
                // Without an outfit there is no queue either (the header).
                if (gW.Chance(90)) SetOutfit();
                else if (!Field<OutfitRef>(gW.object, 0x80)) gW.self.On(26, [](Fake &, const uint32_t *) { return 0x100u; });
                if (gW.Chance(4)) gW.picture.faceCount = 0; // not a picture's description
                const uint32_t flags = gW.args(), instance = gW.args(), resource = gW.args(), iid = gW.args();
                NoteResult(CallSlot(gW.object, 16, 8, flags, gW.Or(gW.picture, 3), instance, resource, iid, &gW.out));
            });
}
