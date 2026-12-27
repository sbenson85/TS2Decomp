// Differential tests for nTSSG::cTSSGSystem's shader options, lights and inside-object option
// (src/sg/cTSSGSystemShaders.cpp): ReadShaderOptions 0x24ebd0, SetUpLights 0x24c980 and
// SetInsideObjectOnlyOnSelectedSimLevel 0x254490 (hook shape: the original runs on the same object image as ours).
//
// The world (tests/ts_services_fixture.h, tests/sg_tssg_wide.h): recording fakes behind the director's framework (slot 3,
// GetClassObject by class id, as the framework gives the scene's helpers, light nodes, styles and ambient lights), the
// service object 0x10c9378 (slot 5 GetSystemService: an unused object and the property set, each null where the seed
// says; slot 21 the command line, a fake whose slot 9, cRZCmdLine's IsSwitchPresent, answers the seed's noShaders), the
// app singleton 0x10cc288 (slot 31 debug mode, slot 22 the render target whose slot 19 takes the overlay group), the world
// database 0x10cc298 (slots 88 / 89, the lot size), the scene (mScene: slot 11 its settings, slot 10 its option parser),
// the scene manager (slot 6 the size, slots 17 / 18 its two groups, slot 45 adds a node), the animation system, and the
// scene graph of 0x20df26 (slot 3 a node range; each node's slot 44 a child range by filter; each child's slot 0
// QueryInterface for the inside-object option, slot 15 of which takes the flag). Ranges are three counted iterators
// (cursor, begin, end) whose slots 4 / 5 / 6 are AtEnd / Get / Next.
//
// Stood in on both sides: cRZFile::PathExists 0x1c1242 (a name exists unless it starts with 'x'), cTSAppCommonImpl slot 5
// 0x1d0c60 (gives the seed's names for the option), cRZFileName's constructor 0x1c7ef4 and destructor 0x1c0eb2 (log;
// the constructor keeps the path's last part, which the name-part getter 0x1c8674, stood in over the image, gives: the
// real ones normalise through the current directory). Stood in over the image (both sides call the image's): the material
// settings init 0xb3bbd0 (cdecl, logs its argument), cPackedResourceParserSource's constructor 0xb3a7c0 (gives a fake
// source whose slot 4, HasResource, answers the seed per name), cTSConfigMaterialSettings' constructor 0xb39920 and ours
// (give a fake) and its Init 0xb39d50 and ours (log `this`), cUserLight's constructor 0x3a42f0 and ours (gives one of three fakes in turn;
// slots 13 / 14 set the kind and the blend state), the scene getter 0x20df26 and the game's operator new / delete. GetColor (slot 78)
// is the image's 0x24ad30 through the image's vtable on both sides (it reads mColors, which the seed fills).
//
// Compared after each run: the event log (every fake call with its arguments; C strings by text, cRZStrings and
// GZServiceStrings by hash, the blend state's bytes, the colours' words), the object's 0x3b8 bytes and every fake's
// reference count and value words.
// Not compared: allocations (strings, list nodes and the blocks the stood-in constructors take, which free them), and
// byte 5 of the alpha-blend state (padding the original never writes: an output it does not determine).
#include "code_patch.h"
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/StaticGetters2.h"
#include "sg/cTSConfigMaterialSettings.h"
#include "sg/cUserLight.h"
#include "rz/cRZString.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h"
#include "ts/cTSCatalog.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace svcfx;
using nTSSG::cTSSGSystem;
using sgwide::W;
using sgwide::Wide;

constexpr uint32_t kObjectSize = 0x3b8;
constexpr uint32_t kObjectTag = 0x5e000000;
constexpr uint32_t kWorldCell = 0x10cc298;
enum : uint32_t { evExists = 0x70, evList, evOriginal, evText, evValue, evBlend, evColor, evFilter };

// svcfx fakes.
enum : unsigned { fFramework = 0, fService, fApp, fUnused, fMaterial, fOldMaterial, fWorld, fOld358 };
// Wide fakes.
enum : unsigned {
    wScene = 0,
    wSettings,
    wSettingsBase,
    wParser,
    wSource,
    wCmdLine,
    wProperties,
    wManager,
    wTarget,
    wMain,
    wOverlay,
    wAC,
    wACBase,
    wB0,
    wB0Base,
    wOldAC,
    wOldACBase,
    wOldB0,
    wOldB0Base,
    wAnim,
    wNode,
    wStyle,
    wUser,   // 22..24
    wAmbient = wUser + 3,
    wGraph,
    wCursor, // 27..29 the node range
    wChildCursor = wCursor + 3, // 30..32 the child range
    wNodes = wChildCursor + 3,  // 33..35
    wChildren = wNodes + 3,     // 36..39
    wOption = wChildren + 4,
    wOptionBase,
    wB0Counted, // mAnimTimer's virtual base 1 (its counted face; base 2, wB0Base, is the face the light link uses)
};
constexpr unsigned kNodes = 3, kChildren = 4;

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}
const char *RZText(uint32_t pointer) { return reinterpret_cast<const cRZString *>(uintptr_t(pointer))->mString.c_str(); }
const char *ServiceText(uint32_t pointer) { return reinterpret_cast<const GZServiceString *>(uintptr_t(pointer))->c_str(); }

// ---- the world a seed draws ----
struct World {
    std::vector<std::string> files;
    uint8_t has[8];         // the source's HasResource answers, per call
    bool unusedNull;
    bool propertiesNull;    // (only without noShaders: the original sets the property untested)
    uint8_t noShaders;
    uint8_t parserFlag;     // the parser's slot 10
    uint8_t debug;
    uint32_t width, height;
    unsigned oldAC, oldB0;  // 0 null, 1 an old fake, 2 the fake the framework gives
    bool graphNull;
    unsigned nodes;
    unsigned children[kNodes];
    uint8_t answer[16];     // each child's QueryInterface answer, per call
    unsigned write[16];     // 0 nothing, 1 the option, 2 null
};
World gWorld;
unsigned gHasCall, gUserCall, gChildCall;

// ---- fake slots ----
uint32_t ClassObject(uint32_t clsid)
{
    switch (clsid) {
    case 0x5afeef66: return P(&W(wAC));
    case 0xea675064: return P(&W(wB0));
    case 0x253d2018: return P(&W(wNode));
    case 0xac06a676: return P(&W(wStyle));
    case 0xc9c81b9b: return P(&W(wAmbient));
    }
    return 0;
}
// Framework slot 3 (clsid, iid, out).
uint32_t GetClassObject(Obj *, uint32_t *args)
{
    const uint32_t object = ClassObject(args[0]);
    sgwide::Out(args, 2, object);
    return object ? 1 : 0;
}
// Service slot 5 (clsid, iid, out): the unused object, the property set.
uint32_t GetSystemService(Obj *, uint32_t *args)
{
    uint32_t object = 0;
    if (args[0] == 0x056b906e && !gWorld.unusedNull) object = P(&F(fUnused));
    if (args[0] == 0x0ac1887e && !gWorld.propertiesNull) object = P(&W(wProperties));
    sgwide::Out(args, 2, object);
    return object ? 1 : 0;
}
// The command line's slot 9 (a cIGZString switch name).
uint32_t SwitchPresent(Wide *, uint32_t *args)
{
    Ev(evText);
    Ev(TextHash(RZText(args[0])));
    return gWorld.noShaders;
}
// The property set's slot 3 (name, value).
uint32_t SetProperty(Wide *, uint32_t *args)
{
    Ev(evText);
    Ev(TextHash(ServiceText(args[0])));
    const auto *value = reinterpret_cast<const uint32_t *>(uintptr_t(args[1]));
    Ev(evValue);
    Ev(value[0]);
    Ev(vtpair::IsTable(value[0], gzany::kBooleanVTable) ? value[1] & 0xff : value[1]);
    return 1;
}
// The source's slot 4 (a name: logged as text by the slot's text bit).
uint32_t HasResource(Wide *, uint32_t *) { return gWorld.has[gHasCall++ % 8]; }
// A user light's slot 14 (the blend state): its bytes, but byte 5.
uint32_t SetBlend(Wide *, uint32_t *args)
{
    const auto *b = reinterpret_cast<const uint8_t *>(uintptr_t(args[0]));
    Ev(evBlend);
    uint32_t vt;
    std::memcpy(&vt, b, 4);
    Ev(vt);
    for (int i : {4, 6, 7, 8, 9, 10, 11}) Ev(b[i]);
    return 1;
}
// An ambient light's slot 41 (three floats, by their bits).
uint32_t SetColor(Wide *, uint32_t *args)
{
    Ev(evColor);
    const auto *c = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    for (int i = 0; i < 3; ++i) Ev(c[i]);
    return 1;
}
// mAnimTimer's AddCallback (slot 7): the callback as which one it is, 1 for the light link callback (the image's 0x255780
// or ours), its address otherwise.
uint32_t AddTimerCallback(Wide *, uint32_t *args)
{
    const uint32_t cb = args[0];
    const bool lightLink = cb == P(GameAddress<void>(0x255780)) ||
                           cb == P(reinterpret_cast<const void *>(&cTSSGSystem::LightLinkCallback));
    Ev(lightLink ? 1u : cb);
    return 0;
}
// A range's cursor: value[0] the position, value[1] the count, value[2] the first fake of the range's items.
uint32_t AtEnd(Wide *self, uint32_t *) { return self->value[0] >= self->value[1] ? 1 : 0; }
uint32_t Get(Wide *self, uint32_t *) { return P(&W(self->value[2] + self->value[0] % (self->value[3] ? self->value[3] : 1))); }
uint32_t Next(Wide *self, uint32_t *)
{
    ++self->value[0];
    return 0;
}
void FillRange(uint32_t out, unsigned cursor, uint32_t count, uint32_t first, uint32_t span)
{
    auto *words = reinterpret_cast<uint32_t *>(uintptr_t(out));
    W(cursor).value[0] = 0;
    W(cursor).value[1] = count;
    W(cursor).value[2] = first;
    W(cursor).value[3] = span;
    words[0] = P(&W(cursor));
    words[1] = P(&W(cursor + 1));
    words[2] = P(&W(cursor + 2));
}
// The scene graph's slot 3 (the node range).
uint32_t Nodes(Wide *, uint32_t *args)
{
    FillRange(args[0], wCursor, gWorld.nodes, wNodes, kNodes);
    return args[0];
}
// A node's slot 44 (the child range, 0, the filter): the filter's words.
uint32_t Children(Wide *self, uint32_t *args)
{
    const auto *filter = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    Ev(evFilter);
    Ev(filter[0]);
    Ev(filter[1]);
    const unsigned node = unsigned(self - &W(wNodes));
    // Every node's children are drawn from the same four child fakes (the item stays inside them).
    FillRange(args[0], wChildCursor, gWorld.children[node], wChildren, kChildren);
    return args[0];
}
// A child's slot 0 (QueryInterface: iid, out). One that answers yes gives the option (the original calls it untested); one
// that answers no leaves the out pointer, clears it or gives the option anyway.
uint32_t QueryOption(Wide *, uint32_t *args)
{
    const unsigned call = gChildCall++ % 16;
    if (gWorld.write[call] == 1 || gWorld.answer[call]) sgwide::Out(args, 1, P(&W(wOption)));
    if (gWorld.write[call] == 2 && !gWorld.answer[call]) sgwide::Out(args, 1, 0);
    return gWorld.answer[call];
}

// ---- stand-ins ----
bool __cdecl StandPathExists(const cIGZString &path)
{
    const std::string &s = reinterpret_cast<const cRZString &>(path).mString;
    Ev(evExists);
    Ev(TextHash(s.c_str()));
    return !s.empty() && s[0] != 'x';
}
uint32_t __cdecl StandCommonImpl5(uint32_t option, uint32_t list, uint32_t c, uint32_t d, uint32_t e)
{
    Ev(evList);
    Ev(option);
    Ev(c);
    Ev(d);
    Ev(e);
    auto *files = reinterpret_cast<GZStringList *>(uintptr_t(list));
    files->clear();
    for (const auto &name : gWorld.files) files->push_back(GZString(name.c_str()));
    return 1;
}
void __cdecl StandB3bbd0(void *settings)
{
    Ev(evOriginal);
    Ev(0xb3bbd0);
    Ev(Norm(P(settings)));
}
void *__fastcall StandSourceCtor(void *memory, void *, uint32_t type)
{
    Ev(evOriginal);
    Ev(0xb3a7c0);
    Ev(memory != nullptr);
    Ev(type);
    ::operator delete(memory);
    return &W(wSource);
}
void *__fastcall StandMaterialCtor(void *memory, void *)
{
    Ev(evOriginal);
    Ev(0xb39920);
    Ev(memory != nullptr);
    ::operator delete(memory);
    return &F(fMaterial);
}
void __fastcall StandMaterialInit(void *self, void *)
{
    Ev(evOriginal);
    Ev(0xb39d50);
    Ev(Norm(P(self)));
}
void *__fastcall StandUserLightCtor(void *memory, void *, uint32_t flag)
{
    Ev(evOriginal);
    Ev(0x3a42f0);
    Ev(memory != nullptr);
    Ev(flag);
    ::operator delete(memory);
    return &W(wUser + gUserCall++ % 3);
}
// cRZFileName (0x1c7ef4 the constructor from a path, 0x1c8674 the name part, 0x1c0eb2 the destructor): the name part a
// cRZString the stand-ins keep (the path's text after its last separator, marked so the test sees it is the part).
struct NamePart {
    cRZString s;
    NamePart() { s.Construct(); }
    ~NamePart() { s.Destruct(); }
} gNamePart;
cRZFileName *__fastcall StandFileName(cRZFileName *self, void *, const cRZString *path)
{
    const std::string &text = path->mString;
    Ev(evOriginal);
    Ev(0x1c7ef4);
    Ev(TextHash(text.c_str()));
    const size_t cut = text.find_last_of("\\/");
    gNamePart.s.mString = "N_" + (cut == std::string::npos ? text : text.substr(cut + 1));
    return self;
}
cRZString *__fastcall StandNamePart(cRZFileName *, void *)
{
    Ev(evOriginal);
    Ev(0x1c8674);
    return &gNamePart.s;
}
void __fastcall StandFileNameDestruct(cRZFileName *, void *)
{
    Ev(evOriginal);
    Ev(0x1c0eb2);
}
nGZSceneGraph::cISceneGraphSystem *__cdecl StandGraph()
{
    return gWorld.graphNull ? nullptr : reinterpret_cast<nGZSceneGraph::cISceneGraphSystem *>(&W(wGraph));
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---- the fixture ----
struct Fixture {
    AllocatorScope allocator;
    Globals globals;
    std::vector<std::unique_ptr<shape::CodePatch>> image;
    std::vector<std::unique_ptr<shape::StandIn>> both;

    template <class Stand> void Image(uint32_t rva, Stand stand)
    {
        image.emplace_back(new shape::CodePatch(GameAddress<void>(rva), shape::CodeOf(stand)));
    }
    Fixture()
    {
        Image(0x824632, &GameNew);
        Image(0x824624, &GameDelete);
        both.emplace_back(new shape::StandIn(0xb3bbd0, &nTSSG::RegisterMaterialSettingsProperties, &StandB3bbd0));
        both.emplace_back(new shape::StandIn(0xb3a7c0, const_cast<uint8_t *>(&cPackedResourceParserSource_Constructor),
                                             &StandSourceCtor));
        // cTSConfigMaterialSettings is ours (src/sg/cTSConfigMaterialSettings.cpp; ours calls its constructor by its hook
        // name and its Init): the same stand-ins over the image's and ours.
        Image(0xb39920, &StandMaterialCtor);
        image.emplace_back(new shape::CodePatch(const_cast<uint8_t *>(&cTSConfigMaterialSettings_Constructor),
                                                shape::CodeOf(&StandMaterialCtor)));
        both.emplace_back(new shape::StandIn(0xb39d50, &cTSConfigMaterialSettings::Init, &StandMaterialInit));
        Image(0x3a42f0, &StandUserLightCtor);
        // Ours calls our cUserLight constructor by its hook name (src/sg/cUserLight.cpp): the same stand-in over it.
        image.emplace_back(new shape::CodePatch(const_cast<uint8_t *>(&cUserLight_Constructor),
                                                shape::CodeOf(&StandUserLightCtor)));
        both.emplace_back(new shape::StandIn(0x20df26, &GetCachedSceneGraphSystem, &StandGraph));
        both.emplace_back(new shape::StandIn(0x1c8674, &cRZFileName::GetNameSplit, &StandNamePart));
        both.emplace_back(new shape::StandIn(0x1c7ef4, const_cast<uint8_t *>(&cRZFileName_ConstructorPath), &StandFileName));
        both.emplace_back(new shape::StandIn(0x1c0eb2, const_cast<uint8_t *>(&cRZFileName_Destructor), &StandFileNameDestruct));
        both.emplace_back(new shape::StandIn(0x1c1242, &cRZFile::PathExists, &StandPathExists));
        both.emplace_back(new shape::StandIn(0x1d0c60, &appinit::GetAppOptionList, &StandCommonImpl5));
        globals.Set(0x10c9378, &F(fService));
        globals.SetWord(kAppCell, 0);
        globals.SetWord(kWorldCell, 0);
        gFrameworkIndex = fFramework;
    }
};

void DrawWorld(std::mt19937 &gen)
{
    World &w = gWorld;
    w.files.clear();
    const unsigned count = gen() % 4;
    for (unsigned i = 0; i < count; ++i) {
        std::string name = gen() % 2 ? "x" : "f";
        name += gen() % 3 ? "Shaders" : "dir\\sub/Options";
        name += std::to_string(gen() % 1000) + (gen() % 3 ? ".txt" : "");
        w.files.push_back(name);
    }
    for (uint8_t &h : w.has) h = gen() % 3 == 0 ? uint8_t(1 + gen() % 255) : 0;
    w.unusedNull = gen() % 3 == 0;
    w.noShaders = gen() % 3 == 0 ? uint8_t(1 + gen() % 255) : 0;
    w.propertiesNull = !w.noShaders && gen() % 3 == 0;
    w.parserFlag = gen() % 2 ? uint8_t(1 + gen() % 255) : 0;
    w.debug = gen() % 3 == 0 ? 0 : uint8_t(1 + gen() % 255);
    w.width = gen() % 300;
    w.height = gen();
    w.oldAC = gen() % 3;
    w.oldB0 = gen() % 3;
    w.graphNull = gen() % 8 == 0;
    w.nodes = gen() % 4;
    for (unsigned &c : w.children) c = gen() % 5;
    for (uint8_t &a : w.answer) a = gen() % 3 ? uint8_t(1 + gen() % 255) : 0;
    for (unsigned &x : w.write) x = gen() % 3;
}

// The fakes' slots (after ResetAll and ResetWide).
void Wire()
{
    F(fFramework).Set(3, "ddp", 0u, &GetClassObject);
    F(fService).Set(5, "ddp", 0u, &GetSystemService);
    F(fService).Set(21, 0, &W(wCmdLine));
    F(fApp).Set(31, 0, gWorld.debug);
    F(fApp).Set(22, 0, &W(wTarget));
    F(fWorld).Set(88, 0, gWorld.width);
    F(fWorld).Set(89, 0, gWorld.height);

    W(wScene).Set(11, 0, &W(wSettings));
    W(wScene).Set(10, 0, &W(wParser));
    W(wSettings).Base(2, &W(wSettingsBase));
    W(wSettings).Set(0, "dpp");
    W(wSettings).text[0] = 6;
    W(wSettingsBase).Set(26, "p");
    W(wParser).Set(6, "pd", 1u);
    W(wParser).text[6] = 1;
    W(wParser).Set(10, 0, gWorld.parserFlag);
    W(wParser).Set(7, 0, 1u);
    W(wSource).Set(4, "p", 0u, &HasResource);
    W(wSource).text[4] = 1;
    W(wCmdLine).Set(9, "p", 0u, &SwitchPresent);
    W(wProperties).Set(3, "pp", 1u, &SetProperty);

    W(wManager).Set(6, "dd");
    W(wManager).Set(17, 0, &W(wMain));
    W(wManager).Set(18, 0, &W(wOverlay));
    W(wTarget).Set(19, "p");
    W(wMain).Set(22, "p");
    W(wMain).Set(45, "p");
    W(wOverlay).Set(45, "p");
    W(wAC).Base(1, &W(wACBase));
    W(wAC).Set(0, "p");
    W(wB0).Base(1, &W(wB0Counted));
    W(wB0).Base(2, &W(wB0Base));
    W(wB0Base).Set(7, "x", 0u, &AddTimerCallback);
    W(wOldAC).Base(1, &W(wOldACBase));
    W(wOldB0).Base(1, &W(wOldB0Base));
    W(wAnim).Set(10, "p");
    W(wAnim).Set(5, "p");
    W(wNode).Set(93, "p");
    W(wNode).Set(80, "d");
    W(wNode).Set(77, "p");
    W(wNode).text[77] = 1;
    W(wNode).Set(91, "d");
    W(wStyle).Set(41, "d");
    for (unsigned i = 0; i < 3; ++i) {
        W(wUser + i).Set(13, "d");
        W(wUser + i).Set(14, "p", 0u, &SetBlend);
    }
    // arg 0 is a const float[3] (compared by its three float words in SetColor).
    W(wAmbient).Set(41, "x", 0u, &SetColor);
    W(wAmbient).Set(42, "d");

    W(wGraph).Set(3, "p", 0u, &Nodes);
    for (unsigned range : {unsigned(wCursor), unsigned(wChildCursor)}) {
        W(range).Set(4, "p", 0u, &AtEnd);
        W(range).Set(5, 0, 0u, &Get);
        W(range).Set(6, 0, 0u, &Next);
        W(range).Values("dddd");
    }
    for (unsigned i = 0; i < kNodes; ++i) W(wNodes + i).Set(44, "pdp", 0u, &Children);
    for (unsigned i = 0; i < kChildren; ++i) W(wChildren + i).Set(0, "dp", 0u, &QueryOption);
    W(wOption).Base(1, &W(wOptionBase));
    W(wOption).Set(15, "d");
    gHasCall = gUserCall = gChildCall = 0;
}

// The object a seed starts from: random bytes (mColors among them), the image's vtable, the references the members read.
void DrawObject(std::mt19937 &gen, uint8_t *object)
{
    for (uint32_t i = 0; i < kObjectSize; ++i) object[i] = uint8_t(gen());
    auto *sys = reinterpret_cast<cTSSGSystem *>(object);
    const void *const table = GameAddress<const void>(0xdae264); // the game's primary table, on both sides
    std::memcpy(sys, &table, sizeof table);
    sys->mScene.mObject = &W(wScene);
    sys->mSceneManager.mObject = &W(wManager);
    sys->mAnimSystem.mObject = &W(wAnim);
    const unsigned material = gen() % 3;
    sys->mMaterialSettings.mObject = material == 0   ? nullptr
                                     : material == 1 ? static_cast<void *>(&F(fOldMaterial))
                                                     : &F(fMaterial);
    sys->mAnimManager.mObject = gWorld.oldAC == 0   ? nullptr
                                : gWorld.oldAC == 1 ? static_cast<void *>(&W(wOldAC))
                                                    : &W(wAC);
    sys->mAnimTimer.mObject = gWorld.oldB0 == 0   ? nullptr
                              : gWorld.oldB0 == 1 ? static_cast<void *>(&W(wOldB0))
                                                  : &W(wB0);
    const unsigned old358 = gen() % 3;
    sys->mPulseLight.mObject = old358 == 0 ? nullptr : old358 == 1 ? static_cast<void *>(&F(fOld358)) : &W(wAmbient);
}

alignas(16) uint8_t gObject[kObjectSize];

Blob Outcome()
{
    Blob b = gEv;
    b.push_back(0xeeee);
    for (uint32_t i = 0; i < kObjectSize; i += 4) {
        uint32_t word;
        std::memcpy(&word, gObject + i, 4);
        b.push_back(word);
    }
    CaptureFakes(b);
    sgwide::CaptureWide(b);
    return b;
}

template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, const uint8_t *start, Run run)
{
    Blob outcome[2];
    for (int side = 0; side < 2; ++side) {
        ResetAll();
        sgwide::ResetWide();
        Wire();
        std::memset(gObject, 0, kObjectSize);
        std::memcpy(gObject, start, kObjectSize);
        AddRange(gObject, kObjectSize, kObjectTag);
        *GameAddress<void *>(kAppCell) = &F(fApp);
        *GameAddress<void *>(kWorldCell) = &F(fWorld);
        ctx.Mark(side ? "ours" : "original");
        run(side == 0);
        outcome[side] = Outcome();
    }
    Same(ctx, outcome[0], outcome[1], what, seed);
}

} // namespace

// 0x24ebd0 ReadShaderOptions: the option files (found on disk, in a packed source or not at all), the noShaders switch,
// the material settings and the debug-mode setting.
DIFF_TEST(sg_tssg_system_read_shader_options, 0x24ebd0)
{
    Fixture fixture;
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x24ebd0);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x24ebd0u);
        DrawWorld(gen);
        uint8_t start[kObjectSize];
        DrawObject(gen, start);
        Compare(ctx, "read_shader_options", seed, start, [&](bool useOriginal) {
            if (useOriginal) original(gObject);
            else reinterpret_cast<cTSSGSystem *>(gObject)->cTSSGSystem::ReadShaderOptions();
        });
    }
}

// 0x24c980 SetUpLights: the lot size, the scene's light helpers (old ones null, others or the same), the eight light
// nodes, the hover and fence colours from mColors and the hover light kept in mPulseLight.
DIFF_TEST(sg_tssg_system_set_up_lights, 0x24c980)
{
    Fixture fixture;
    auto original = ctx.Original<void(__thiscall *)(void *)>(0x24c980);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 gen(seed * 104729u + 0x24c980u);
        DrawWorld(gen);
        uint8_t start[kObjectSize];
        DrawObject(gen, start);
        Compare(ctx, "set_up_lights", seed, start, [&](bool useOriginal) {
            if (useOriginal) original(gObject);
            else reinterpret_cast<cTSSGSystem *>(gObject)->cTSSGSystem::SetUpLights();
        });
    }
}

// 0x254490 SetInsideObjectOnlyOnSelectedSimLevel(on): every node's filtered children, the option each answers (or not),
// with flags 0, 1 and full words.
DIFF_TEST(sg_tssg_system_set_inside_object_only, 0x254490)
{
    Fixture fixture;
    auto original = ctx.Original<void(__stdcall *)(uint32_t)>(0x254490);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 gen(seed * 31u + 0x254490u);
        DrawWorld(gen);
        uint8_t start[kObjectSize];
        DrawObject(gen, start);
        const uint32_t on = seed % 3 == 0 ? 0u : seed % 3 == 1 ? 1u : uint32_t(gen());
        Compare(ctx, "set_inside_object_only", seed, start, [&](bool useOriginal) {
            if (useOriginal) original(on);
            else cTSSGSystem::SetInsideObjectOnlyOnSelectedSimLevel(on);
        });
    }
}
