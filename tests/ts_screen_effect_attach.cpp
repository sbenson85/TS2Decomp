// cTSScreenEffect::Attach (slot 0, 0xc09820; src/ts/cTSScreenEffect.cpp), lane 261204an: original vs ours. The rest of
// the class is tests/ts_screen_effect.cpp.
//
// Each seed draws a description (every mode, the texture empty or named), builds the effect with the original Create
// 0xc09ee0 or ours, and calls Attach through the effect's own vtable with an owner fake. Attach builds a real
// shape-reference node (the original's cScreenShapeRef on the original side, ours on ours), so the node world is the
// shared one (tests/sg_shape_ref_fx.h): the shapes the COM fake hands out are its shape fakes, the material manager in
// cell 0x10f8fcc its manager, with these slots settled here: 19 FindOrLoad (an index or -1), 20 / 21 the index counts,
// 23 AddMaterial (an index), 31 IsLoaded, 33 GetInfo (a definition fake at +4 for the copy's source, the fixture's
// material fake at +8 for the bound material's attributes). The material fakes answer 12 FindAttribute (present or not,
// in the event's width or another). After Attach: the effect's fields, the node (words, vectors, block), the
// description's texture (the camera view overwrites it); then the effect released, the node and the frees, every count.
//
// Stand-ins (leaf getters / a verified leaf builder, neither handed our objects): GZCOM 0x1ae18d (a COM fake whose slot
// 3 GetClassObject logs the class and interface and hands out a shape fake) and MakePlainQuadMesh 0xaf1eb0 (logs the
// centre, size and flag; a mesh fake). The texture manager (cell 0x10f8f94) is a fake whose slot 24 names a view.
//
// Not covered: a mode past 5 (the ORIGINAL-BUG read past the table) and a null Clone (the ORIGINAL-BUG unchecked copy).
#include "sg_shape_ref_fx.h"

#include "code_patch.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"
#include "ts/cTSCompDescription.h"
#include "ts/cTSScreenEffect.h"

#include <string>

namespace {

constexpr uint32_t kCreate = 0xc09ee0;
constexpr uint32_t kTextureCell = 0x10f8f94;
using CreateFn = cITSComponentEffect *(__cdecl *)(const cTSScreenDescription *);

// The owner (cITSEffectsManager): 44 GetDebugValue, the camera view's texture id or -1.
constexpr std::array<Slot, 45> MakeOwnerSlots()
{
    auto a = BaseSlots<45>();
    a[44] = {0, Ret::Int, true, "GetDebugValue", ""};
    return a;
}
constexpr auto kOwnerSlots = MakeOwnerSlots();
constexpr drawfx::Iface kOwner{"EffectsManager", 45, kOwnerSlots.data(), false, drawfx::kTestTable};

// The texture manager: 24 GetInfo(out, id) writes {name, references} and returns out.
constexpr std::array<Slot, 25> MakeTextureSlots()
{
    auto a = BaseSlots<25>();
    a[24] = {2, Ret::Int, true, "GetInfo", "au"};
    return a;
}
constexpr auto kTextureSlots = MakeTextureSlots();
constexpr drawfx::Iface kTextures{"TextureManager", 25, kTextureSlots.data(), false, drawfx::kTestTable};

// cIGZCOM: 3 GetClassObject(classId, iid, out).
constexpr std::array<Slot, 4> MakeComSlots()
{
    auto a = BaseSlots<4>();
    a[3] = {3, Ret::Int, true, "GetClassObject", "uua"};
    return a;
}
constexpr auto kComSlots = MakeComSlots();
constexpr drawfx::Iface kCom{"GZCOM", 4, kComSlots.data(), false, drawfx::kTestTable};

// A material definition: 7 Clone (uncounted), 10 SetMaterialName, 13 SetProperty(name, value).
constexpr std::array<Slot, 14> MakeDefinitionSlots()
{
    auto a = BaseSlots<14>();
    a[7] = {0, Ret::Int, true, "Clone", ""};
    a[10] = {1, Ret::Int, true, "SetMaterialName", "s"};
    a[13] = {2, Ret::Int, true, "SetProperty", "ss"};
    return a;
}
constexpr auto kDefinitionSlots = MakeDefinitionSlots();
constexpr drawfx::Iface kDefinition{"MaterialDefinition", 14, kDefinitionSlots.data(), false, drawfx::kTestTable};

constexpr auto kMeshSlots = BaseSlots<3>();
constexpr drawfx::Iface kMesh{"Mesh", 3, kMeshSlots.data(), false, drawfx::kTestTable};

// The view names the texture manager answers (short: the description's string keeps them in place), the empty one too.
constexpr const char *kViewNames[4] = {"", "mirror", "skyView", "cam3"};
constexpr const char *kTextureNames[4] = {"", "grain", "dust", "filmScratch"};

struct AttachWorld {
    Fake owner, textures, com, mesh;
    Fake sources[3], clones[3]; // the definitions GetInfo hands out at +4, and their copies
    cTSScreenDescription desc;
    std::mt19937 rng; // the handlers' draws (both sides alike while their calls agree)
    int32_t view;     // GetDebugValue's answer
    int32_t findIndex; // FindOrLoad's answer
    bool original;
};
AttachWorld aw;

// What the seeds reached (ours only), checked at the end.
struct Coverage {
    unsigned modes[6], viewNone, viewSome, textureEmpty, textureSome, loaded, notLoaded, baseNone, baseSome, color, alpha;
};
Coverage gCover;

uint32_t OwnerView(Fake &, const uint32_t *)
{
    if (!aw.original) ++(aw.view == -1 ? gCover.viewNone : gCover.viewSome);
    return uint32_t(aw.view);
}
uint32_t TextureInfoOf(Fake &, const uint32_t *a)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = P(kViewNames[a[1] % 4]);
    out[1] = 7;
    return a[0];
}
uint32_t ComClassObject(Fake &, const uint32_t *a)
{
    Fake &s = w.shapes[aw.rng() % 3];
    ++s.refs;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&s);
    return 1;
}
cIGZCOM *__cdecl StandCom() { return reinterpret_cast<cIGZCOM *>(&aw.com); }
cIGeometryNode **__cdecl StandQuad(cIGeometryNode **out, const float *center, const float *size, bool normal)
{
    drawfx::Note("quad", {std::bit_cast<uint32_t>(center[0]), std::bit_cast<uint32_t>(center[1]),
                          std::bit_cast<uint32_t>(center[2]), std::bit_cast<uint32_t>(size[0]),
                          std::bit_cast<uint32_t>(size[1]), uint32_t(normal)});
    ++aw.mesh.refs;
    *out = reinterpret_cast<cIGeometryNode *>(&aw.mesh);
    return out;
}

uint32_t ManagerFind(Fake &, const uint32_t *)
{
    if (!aw.original) ++(aw.findIndex == -1 ? gCover.baseNone : gCover.baseSome);
    return uint32_t(aw.findIndex);
}
uint32_t ManagerLoaded(Fake &, const uint32_t *)
{
    const bool loaded = aw.rng() % 3 == 0;
    if (!aw.original) ++(loaded ? gCover.loaded : gCover.notLoaded);
    return loaded;
}
uint32_t ManagerAdd(Fake &, const uint32_t *) { return aw.rng() % 6; }
// GetInfo(out, index): the definition (by the index) at +4, the material fake the fixture's table maps it to at +8.
uint32_t ManagerInfo(Fake &, const uint32_t *a)
{
    const uint32_t index = a[1];
    const int m = index < 6 ? gMaterialOf[index] : -1;
    const uint32_t info[5] = {index, P(&aw.sources[index % 3]), m < 0 ? 0u : P(&sw.materials[m]), 0x2203, 0x2204};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof(info));
    return a[0];
}
uint32_t DefinitionClone(Fake &self, const uint32_t *) { return P(&aw.clones[self.value[0]]); }

// FindAttribute(out, name, key): {name or null, index, width, place}; the width the event's, or another.
uint32_t MaterialFind(Fake &, const uint32_t *a)
{
    uint32_t *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    const char *name = reinterpret_cast<const char *>(uintptr_t(a[1]));
    const bool present = aw.rng() % 4 != 0;
    const uint32_t widths[4] = {12, 4, 8, 16};
    const uint32_t width = widths[aw.rng() % 4];
    out[0] = present ? P(name) : 0;
    out[1] = aw.rng() % 9;
    out[2] = width;
    out[3] = 4 * (aw.rng() % 8);
    if (!aw.original && present) {
        if (width == 12 && name[0] == 'c') ++gCover.color;
        if (width == 4 && name[0] == 'a') ++gCover.alpha;
    }
    return a[0];
}

void BuildAttach(uint32_t seed, drawfx::Cells &cells)
{
    BuildShapes(seed, cells);
    aw.rng.seed(seed ^ 0xa77ac4u);
    std::mt19937 &r = aw.rng;
    for (unsigned i = 0; i < 3; ++i) {
        w.shapes[i].Settle<34, 2>("ss"); // BindMaterial(material, subset)
        w.shapes[i].Settle<41, 2>("au"); // AddPart(object, lod)
    }
    sw.manager.Settle<19, 1>("s");
    sw.manager.On(19, &ManagerFind);
    sw.manager.Settle<20, 1>("u");
    sw.manager.Settle<21, 1>("u");
    sw.manager.Settle<23, 2>("au");
    sw.manager.On(23, &ManagerAdd);
    sw.manager.Settle<31, 1>("s");
    sw.manager.On(31, &ManagerLoaded);
    sw.manager.On(33, &ManagerInfo);
    for (Fake &m : sw.materials) {
        m.Settle<12, 3>("asu");
        m.On(12, &MaterialFind);
    }
    aw.owner.Reset<kOwner>(850);
    aw.owner.On(44, &OwnerView);
    aw.textures.Reset<kTextures>(851);
    aw.textures.On(24, &TextureInfoOf);
    aw.com.Reset<kCom>(852);
    aw.com.On(3, &ComClassObject);
    aw.mesh.Reset<kMesh>(853);
    for (unsigned i = 0; i < 3; ++i) {
        aw.sources[i].Reset<kDefinition>(860 + i);
        aw.sources[i].value[0] = i;
        aw.sources[i].On(7, &DefinitionClone);
        aw.clones[i].Reset<kDefinition>(870 + i);
    }
    cells.Set(kTextureCell, &aw.textures);

    // The description: every mode about equally (the camera view one in three), the texture empty one time in two.
    cTSScreenDescription &d = aw.desc;
    d.mMode = seed % 3 == 0 ? cTSScreenEffect::kCameraView : r() % 6;
    d.mFlags = r() % 4;
    d.mTexture = r() % 2 ? kTextureNames[1 + r() % 3] : "";
    aw.view = r() % 3 == 0 ? -1 : int32_t(r() % 4);
    aw.findIndex = r() % 4 == 0 ? -1 : int32_t(r() % 6);
    drawfx::Note("description", {d.mMode, d.mFlags, uint32_t(aw.view), uint32_t(aw.findIndex)});
}

// The effect's words from the owner on: the owner and shape as fakes, the node as the registered node, the bytes alone.
void NoteEffect(const char *label, const void *effect)
{
    const auto *e = static_cast<const uint32_t *>(effect);
    drawfx::Note(label, {drawfx::Norm(e[4]), e[5] & 0xff, e[6], e[7], e[12] & 0xff, e[13], e[14], e[15] & 0xff,
                         drawfx::Norm(e[16]), drawfx::Norm(e[17])});
}

void RunAttach(difftest::Context &ctx, bool original)
{
    aw.original = original;
    cITSComponentEffect *const effect =
        original ? ctx.Original<CreateFn>(kCreate)(&aw.desc) : cTSScreenEffect::Create(&aw.desc);
    effect->AddRef();
    sgfx::MarkStep(ctx, "attach");
    gDeferBodies = true; // the node's events carry it before it is registered
    effect->Attach(reinterpret_cast<cIGZUnknown *>(&aw.owner));
    if (!original) {
        const cTSScreenDescription &d = aw.desc;
        if (d.mMode < 6) ++gCover.modes[d.mMode];
        ++(d.mTexture.empty() ? gCover.textureEmpty : gCover.textureSome);
    }
    const uint32_t node = reinterpret_cast<const uint32_t *>(effect)[16];
    if (node) Hold(reinterpret_cast<cICompositionTreeNode *>(uintptr_t(node)));
    FlushDeferredBodies();
    NoteEffect("attached", effect);
    sgfx::NoteText("texture", aw.desc.mTexture.c_str());
    NoteShapeNodes("node");
    // The shape flags (the Impl's half-word, among the words the node notes skip): kEverywhere set.
    if (node)
        drawfx::Note("shape flags",
                     {reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(uintptr_t(node))->GetShapeFlags()});

    sgfx::MarkStep(ctx, "release");
    effect->Release();
    ReleaseShapes();
    drawfx::Note("refs", {uint32_t(aw.owner.refs), uint32_t(aw.mesh.refs), uint32_t(aw.com.refs)});
    for (unsigned i = 0; i < 3; ++i) drawfx::Note("definition refs", {uint32_t(aw.sources[i].refs), uint32_t(aw.clones[i].refs)});
}

} // namespace

DIFF_TEST(ScreenEffect_Attach, 0xc09820)
{
    Scopes scopes;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::StandIn quad{0xaf1eb0, &nGZSceneGraph::MakePlainQuadMesh, &StandQuad};
    WarmOurStatics();
    gCover = {};
    sgfx::CheckSides(ctx, "attach", 192, BuildAttach, [&](bool original, std::mt19937 &) { RunAttach(ctx, original); });
    w.manager.Drop();

    const Coverage &c = gCover;
    for (unsigned m = 0; m < 6; ++m)
        if (!c.modes[m]) ctx.Fail("mode %u never attached", m);
    const unsigned *const reached[] = {&c.viewNone, &c.viewSome, &c.textureEmpty, &c.textureSome, &c.loaded,
                                       &c.notLoaded, &c.baseNone, &c.baseSome, &c.color,       &c.alpha};
    const char *const names[] = {"camera view -1", "camera view",  "empty texture", "texture",       "copy loaded",
                                 "copy not loaded", "base missing", "base found",    "colour index", "alpha index"};
    for (unsigned k = 0; k < 10; ++k)
        if (!*reached[k]) ctx.Fail("never reached: %s", names[k]);
}
