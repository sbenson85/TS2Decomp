// Differential tests for nTSCASCore::cTSSimOutfitData storing the models of a Sim's own face with all they are made of:
// SavePartModels 0xba6520 and SavePartModel 0xba53d0 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Services, the model, its shapes, meshes and materials are fakes, each its own resource. Collecting the model's shapes and
// making a name's text have tests of their own and are stood in for on both sides.
//
// Narrowed:
// - How often nodes, meshes and resources are counted up and down while held, and how often an unchanging property is asked
//   for (a mesh's resource face among them), is not compared, only what is left of the counts at the end: no caller sees more
//   (0xba540b, 0xba5731, 0xba575d-0xba5766).
// - SavePartModel: the scene graph is there, the model is a tree node, every shape has a mesh, every mesh is a resource with
//   vertices and can be copied: the original uses each unchecked (0xba5457 the scene graph, 0xba54ef the mesh, 0xba5769 the
//   mesh's resource, 0xba57c1 the vertices, 0xba57cf the copy). The models come from BuildPartModels, which made them of
//   loaded resources.
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "gz/cIGZFrameWork.h"
#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"
#include "sg/cTextureManager.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::OutfitModelVector;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kBinPersistCell = 0x10faf6c, kBodyPartCell = 0x10faf70, kMaterialManagerCell = 0x10f8fcc;

constexpr unsigned kBodyParts = 0, kPersist = 1, kManager = 2, kBinPersist = 3, kBinManager = 4, kFramework = 5, kSceneGraph = 6,
                   kMaterials = 7, kDefinition = 8, kModel = 9, kNode = 10, kShapes = 11, kShapeCount = 2, kMeshes = 13,
                   kMeshCount = 2, kIterators = 15, kVertices = 18, kOwnVertices = 19, kCopy = 20, kSegment = 21, kTextures = 22;

cIGZFrameWork *gFramework;
cIGZFrameWork *StandRZFramework() { return gFramework; }

void __cdecl StandCollectShapes(cICompositionTreeNode *node, std::vector<cIShape *> &out)
{
    Ev(0xc095);
    Ev(svcfx::Norm(Word(node)));
    Ev(uint32_t(out.size()));
    for (uint32_t n = gRng() % (kShapeCount + 1), i = 0; i < n; ++i) out.push_back(reinterpret_cast<cIShape *>(&F(kShapes + i)));
}
bool __cdecl StandResolveName(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    Ev(0x7340), Ev(uint32_t(out->Strlen())), LogText(text), Ev(group), LogText(groupName);
    out->FromChar((std::string("resolved ") + text).c_str());
    return true;
}

uint32_t LogTextArg(Fake *, uint32_t *args) { return LogText(Pointer<const char>(args[0])), 0; }

// The fake is a resource of its own: AssignAndSubmit, SetFlag, SubmitKeyToService and the key it is cached under.
void SetResource(unsigned fake)
{
    F(fake).Set(12, "xp", 0, &LogTextArg);
    F(fake).Set(16, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return Ev(args[0] & 0xff), 0; });
    F(fake).Set(10, "");
    Answer<8>(fake, &F(fake));
    AnswerKey<3>(fake, SomeKey(20 + fake));
}
uint32_t __fastcall BeResource(Fake *self, void *, uint32_t iid, uint32_t out)
{
    if (iid != cISGResource::kIid) return Ev(0xbad), 0;
    return GiveFake(out, self->id - 200);
}
const char *SomeMaterial()
{
    static const char *const kNames[] = {"", "a face's material", "hair", nullptr};
    return kNames[gRng() % 4];
}

void SetServices()
{
    F(kFramework).Set(5, "ddx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return Ev(*Pointer<uint32_t>(args[2])), GiveFake(args[2], kSceneGraph);
    });
    Answer<5>(kSceneGraph, &F(kMaterials));
    Answer<6>(kSceneGraph, &F(kTextures));
    Answer<3>(kPersist, &F(kManager));
    Answer<3>(kBinPersist, &F(kBinManager));
    for (unsigned manager : {kManager, kBinManager})
        F(manager).Set(10, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogKey(Pointer<const Key>(args[0])), Al(OneIn(2)); });
    F(kManager).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t { // GetPrivateResource
        LogKey(Pointer<const Key>(args[0])), Ev(*Pointer<uint32_t>(args[2]));
        return GiveFake(args[2], kCopy), Al(true);
    });
    F(kMaterials).Set(19, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogText(Pointer<const char>(args[0])), gRng() % 100;
    });
    F(kMaterials).Set(20, "d");
    F(kMaterials).Set(21, "d");
    F(kMaterials).Set(33, "xd", 0, [](Fake *, uint32_t *args) -> uint32_t {
        *Pointer<MaterialInfo>(args[0]) = {"", OneIn(8) ? nullptr : &F(kDefinition), nullptr, 1, 0};
        return args[0];
    });
    F(kDefinition).Set(20, "", 0, [](Fake *, uint32_t *) -> uint32_t { return OneIn(8) ? 0 : Word("SimSkin"); });
    F(kBodyParts).Set(26, "xpxdx", 0, [](Fake *, uint32_t *args) -> uint32_t { // CreateSkinMaterial
        LogText(Pointer<const char>(args[0])), LogText(Pointer<const char>(args[2])), Ev(args[4] & 0xff);
        return Word(SomeMaterial());
    });
    F(kSegment).Set(10, "");
}

uint32_t __fastcall CreateHair(Fake *, void *, const char *material, uint32_t segment, const char *name, uint32_t group,
                               uint32_t age, uint32_t gender, uint32_t species, uint32_t hair)
{
    Ev(0xc27);
    LogText(material), Ev(svcfx::Norm(segment)), LogText(name);
    for (uint32_t word : {group, age, gender, species, hair & 0xff}) Ev(word);
    return Word(SomeMaterial());
}

void SetModel(Rng &rng)
{
    F(kBodyParts).table[27] = reinterpret_cast<void *>(&CreateHair);
    F(kModel).Set(0, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return Ev(*Pointer<uint32_t>(args[1])), GiveFake(args[1], kNode), Al(true);
    });
    Answer<62>(kModel, &F(kModel));
    SetResource(kModel);

    static const char *const kSubsets[] = {"face", "body", "eye_l", "eye_r", "tail", "hair", "FACE", ""};
    for (unsigned i = 0; i < kMeshCount; ++i) {
        std::vector<const char *> names;
        for (uint32_t n = rng() % 4; n != 0; --n) names.push_back(kSubsets[rng() % 8]);
        SetSubsets(kMeshes + i, kIterators, std::move(names));
        F(kMeshes + i).table[0] = reinterpret_cast<void *>(&BeResource);
        F(kMeshes + i).Set(22, "x", 0, [](Fake *self, uint32_t *args) -> uint32_t { // CopyKeyTo
            return *Pointer<Key>(args[0]) = SomeKey(self->id), args[0];
        });
        F(kMeshes + i).Set(39, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
            return Ev(*Pointer<uint32_t>(args[0])), GiveFake(args[0], kVertices), Al(true);
        });
    }
    F(kVertices).Set(56, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return Ev(*Pointer<uint32_t>(args[1])), GiveFake(args[1], kOwnVertices), Al(true);
    });
    F(kCopy).table[0] = reinterpret_cast<void *>(&BeResource);
    F(kCopy).Set(38, "p");
    SetResource(kCopy);
    for (unsigned i = 0; i < kShapeCount; ++i) {
        Fake &shape = F(kShapes + i);
        SetResource(kShapes + i);
        Answer<33>(kShapes + i, &shape);
        Answer<50>(kShapes + i, &F(kMeshes + rng() % kMeshCount));
        shape.Set(34, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            return LogText(Pointer<const char>(args[0])), LogText(Pointer<const char>(args[1])), 0;
        });
        shape.Set(41, "pd");
        shape.Set(48, "d", 0, [](Fake *, uint32_t *args) -> uint32_t { return Word(&F(kMeshes + args[0] % kMeshCount)); });
        shape.Set(53, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
            return LogText(Pointer<const char>(args[0])), Word(SomeMaterial());
        });
        shape.Set(56, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
            auto &lods = *Pointer<ShapeLodVector>(args[0]);
            Ev(uint32_t(lods.size()));
            static const int32_t kLods[] = {0, 0, 1, 2, 10};
            for (uint32_t n = gRng() % 4; n != 0; --n) lods.push_back(kLods[gRng() % 5]);
            return Al(true);
        });
    }
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SavePartModel, 0xba53d0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kBinPersistCell, &F(kBinPersist));
    globals.Set(kBodyPartCell, &F(kBodyParts));
    globals.Set(kMaterialManagerCell, &F(kMaterials));
    shape::StandIn framework{0x1427b5, &RZFramework, &StandRZFramework};
    shape::StandIn collectShapes{0xaea9f0, &CollectShapes, &StandCollectShapes};
    shape::StandIn resolveName{0xae7340, &ResolveResourceName, &StandResolveName};
    using Fn = void(__thiscall *)(void *, void *, void *, const char *, uint32_t);
    Check<Fn>(ctx, "SavePartModel", 0xba53d0, Body(&Obj::SavePartModel), 3000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gFramework = reinterpret_cast<cIGZFrameWork *>(&F(kFramework));
        SetServices();
        SetModel(rng);
        Outfit outfit(1, rng);
        call(outfit, &F(kModel), &F(kSegment), RandomText(rng).c_str(), rng());
        LogRefs();
        outfit.Capture();
    });
}

namespace {

void __fastcall StandSavePartModel(Outfit *self, void *, void *model, void *segment, const char *name, uint32_t group)
{
    Ev(0x53d0), Ev(self->id), Ev(svcfx::Norm(Word(model))), Ev(svcfx::Norm(Word(segment))), LogText(name), Ev(group);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SavePartModels, 0xba6520)
{
    shape::StandIn saveOne{0xba53d0, &Obj::SavePartModel, &StandSavePartModel};
    using Fn = void(__thiscall *)(void *, void *, void *, const char *, uint32_t);
    Check<Fn>(ctx, "SavePartModels", 0xba6520, Body(&Obj::SavePartModels), 300, [](Rng &rng, auto call) {
        QuietRefs();
        F(kSegment).Set(10, "");
        Outfit outfit(1, rng);
        OutfitModelVector models;
        for (uint32_t n = rng() % 4; n != 0; --n)
            models.emplace_back(reinterpret_cast<cICompositionTreeNode *>(&F(kModel + rng() % 5)));
        call(outfit, &models, &F(kSegment), RandomText(rng).c_str(), rng());
        models.clear();
        LogRefs();
        outfit.Capture();
    });
}
