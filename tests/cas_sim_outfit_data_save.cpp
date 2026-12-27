// Differential tests for nTSCASCore::cTSSimOutfitData making and storing the models of a Sim's own face: BuildPartModels
// 0xb9c8c0, SaveFaceSkins 0xba3e40, AddShapeTo 0xb92ec0, RemoveSkinNamed 0xba30b0; and the free functions FindShapeWithSubset
// 0xb98120, RemoveExtensionsOfKind 0xc76be0, RemoveExtensionsOfKindInTree 0xc76c30 (the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Services, nodes, shapes and resources are fakes; the skin extensions, the "bone_adjust" lists and the stored skin entries
// are real ones (an entry is the image's on one side and ours on the other: its values are compared through its interfaces).
// Callees with tests of their own are stood in for on both sides.
//
// Narrowed:
// - How often nodes, shapes and resources are counted up and down while held is not compared, only what is left at the end.
// - BuildPartModels: the skeleton's model loads as a resource node with a child, class objects are always made, the undressed
//   model can always be copied and a human always has a face: the original uses each unchecked (0xb9c93a and 0xb9c950 the
//   model, 0xb9c9d7 with no child, 0xb9c9cb the new shape node, 0xb9cbd1 the copy, 0xb9cbb9 the face).
// - SaveFaceSkins: the archetype's class object is always made and every model has its resource, both used unchecked
//   (0xba417a, 0xba4d33-0xba4d4c).
// - The bool results are compared by al, the part of eax the originals set (0xba30b0, 0xba3e40).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cDataListExtension.h"
#include "sg/cDataListItem.h"
#include "sg/cSkinExtension.h"
#include "simantics/ServiceRefVector.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::IdVector;
using nTSCASCore::OutfitModelVector;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

uint32_t Norm(const void *p) { return svcfx::Norm(Word(p)); }
float RandomFloat() { return float(int32_t(gRng() % 20001) - 10000) / 1000.0f; }

ShapeNode *gNode; // what the shape node lookup finds, or null
cIGZUnknown *__cdecl StandShapeRef(cICompositionTreeNode *node)
{
    Ev(0x5a9e);
    Ev(Norm(node));
    return gNode ? gNode->Get() : nullptr;
}

} // namespace

// ---- the scene graph's helpers ----

DIFF_TEST(cTSSimOutfitData_AddShapeTo, 0xb92ec0)
{
    shape::StandIn findShapeRef{0xaeba70, &ShapeRefOfNodeOrSubtree, &StandShapeRef};
    using Fn = void(__thiscall *)(void *, void *, void *);
    Check<Fn>(ctx, "AddShapeTo", 0xb92ec0, Body(&Obj::AddShapeTo), 500, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        ShapeNode node;
        gNode = rng() % 4 ? &node : nullptr;
        F(1).Set(0, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            Ev(*Pointer<uint32_t>(args[1]));
            return OneIn(4) ? Al(false) : (GiveFake(args[1], 2), Al(true));
        });
        Outfit outfit(1, rng);
        call(outfit, rng() % 8 ? &F(1) : nullptr, rng() % 8 ? &F(3) : nullptr);
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
    });
}

namespace {

std::vector<cRZAutoRefCount<cIExtension>> gChain; // a node's extensions, in the order of its list
uint32_t ChainIndex(uint32_t extension)
{
    for (uint32_t i = 0; i < gChain.size(); ++i)
        if (Word(gChain[i].Get()) == extension) return i;
    return 0xbad;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_RemoveSkinNamed, 0xba30b0)
{
    using Fn = bool(__thiscall *)(void *, void *, const cRZString *);
    Check<Fn>(ctx, "RemoveSkinNamed", 0xba30b0, Body(&Obj::RemoveSkinNamed), 2000, [](Rng &rng, auto call) {
        static const char *const kNames[] = {"face", "Face", "FACE", "body", "", "faces", "a skin of quite another name"};
        gChain.clear();
        for (uint32_t n = rng() % 6; n != 0; --n) {
            if (rng() % 6 == 0) {
                gChain.emplace_back(static_cast<cIExtension *>(new cBoneDataExtension));
            } else {
                auto *const skin = new cSkinExtension;
                skin->SetName(kNames[rng() % 7]);
                gChain.emplace_back(static_cast<cIExtension *>(skin));
            }
            if (gChain.size() > 1) gChain[gChain.size() - 2]->SetNext(gChain.back().Get());
        }
        F(1).Set(24, "dxp", 0, [](Fake *, uint32_t *args) -> uint32_t { // FindExtension: the first skin
            Ev(*Pointer<uint32_t>(args[1]));
            for (auto &extension : gChain)
                if (extension->QueryInterface(cISkinExtension::kIid, Pointer<void *>(args[1]))) return 1;
            return 0;
        });
        F(1).Set(23, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return Ev(ChainIndex(args[0])), 0; });
        Outfit outfit(1, rng);
        const cRZString name(kNames[rng() % 4]);
        Ev(call(outfit, &F(1), &name));
        LogText(name.ToChar());
        for (auto &extension : gChain) extension->SetNext(nullptr);
        for (auto &extension : gChain) Ev(extension->AddRef()), extension->Release();
        gChain.clear();
        outfit.Capture();
    });
}

namespace {

// Runs a free function on both sides: `act` as Check's, with the function in place of the call on an outfit.
template <class Fn, class Act>
void CheckFree(difftest::Context &ctx, const char *name, uint32_t rva, Fn ours, uint32_t trials, Act act)
{
    for (uint32_t seed = 0; seed < trials && ctx.failures.size() < 5; ++seed) {
        svcfx::Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            Rng rng(seed * 7919 + rva);
            gRng.seed(rng());
            QuietRefs();
            act(rng, side == 0 ? ctx.Original<Fn>(rva) : ours);
            LogRefs();
            logs[side] = svcfx::gEv;
        }
        svcfx::Same(ctx, logs[0], logs[1], name, seed);
    }
}

} // namespace

DIFF_TEST(cTSSimOutfitData_FindShapeWithSubset, 0xb98120)
{
    static constexpr unsigned kShapes = 1, kMeshes = 4, kIterators = 7, kCount = 3;
    CheckFree(ctx, "FindShapeWithSubset", 0xb98120, &nTSCASCore::FindShapeWithSubset, 2000, [](Rng &rng, auto find) {
        static const char *const kNames[] = {"face", "Face", "eyes", "teeth", "", "faces"};
        ShapeNode node;
        node.Fill(kShapes, rng() % (kCount + 1));
        for (unsigned i = 0; i < kCount; ++i) {
            F(kShapes + i).Set(49, "", rng() % 5 ? &F(kMeshes + i) : nullptr);
            std::vector<const char *> names;
            for (uint32_t n = rng() % 4; n != 0; --n) names.push_back(kNames[rng() % 6]);
            SetSubsets(kMeshes + i, kIterators, std::move(names));
        }
        auto *shape = reinterpret_cast<cIShape *>(&F(20));
        auto *mesh = reinterpret_cast<cIGeometryNode *>(&F(21));
        find(node.Get(), kNames[rng() % 3], &shape, &mesh);
        Ev(Norm(shape)), Ev(Norm(mesh));
        Ev(node.refs);
    });
}

DIFF_TEST(cTSSimOutfitData_RemoveExtensionsOfKind, 0xc76be0)
{
    static constexpr unsigned kExtensions = 2, kCount = 5;
    CheckFree(ctx, "RemoveExtensionsOfKind", 0xc76be0, &nTSCASCore::RemoveExtensionsOfKind, 500, [](Rng &rng, auto remove) {
        const uint32_t count = rng() % (kCount + 1);
        F(1).Set(21, "", count ? &F(kExtensions) : nullptr);
        F(1).Set(23, "p");
        for (unsigned i = 0; i < count; ++i) {
            F(kExtensions + i).Set(20, "", i + 1 < count ? &F(kExtensions + i + 1) : nullptr);
            F(kExtensions + i).Set(23, "d", 0, [](Fake *, uint32_t *) -> uint32_t { return Al(OneIn(2)); });
        }
        remove(rng(), reinterpret_cast<cIObjectGraphNode *>(&F(1)));
    });
}

namespace {

void __cdecl StandRemoveExtensions(uint32_t iid, cIObjectGraphNode *node) { Ev(0xc76b), Ev(iid), Ev(Norm(node)); }

} // namespace

DIFF_TEST(cTSSimOutfitData_RemoveExtensionsOfKindInTree, 0xc76c30)
{
    shape::StandIn removeHere{0xc76be0, &nTSCASCore::RemoveExtensionsOfKind, &StandRemoveExtensions};
    CheckFree(ctx, "RemoveExtensionsOfKindInTree", 0xc76c30, &nTSCASCore::RemoveExtensionsOfKindInTree, 300, [](Rng &rng, auto remove) {
        F(4).value[0] = rng() % 6; // how many nodes
        F(1).Set(44, "xdp", 0, [](Fake *, uint32_t *args) -> uint32_t {
            const auto iterator = [](unsigned i) { return ++F(i).refs, reinterpret_cast<cICompositionTreeNodeIterator *>(&F(i)); };
            *Pointer<cCompositionTreeNodeRange>(args[0]) = {iterator(2), iterator(3), iterator(4)};
            return args[0];
        });
        F(2).Set(4, "p", 0, [](Fake *self, uint32_t *args) -> uint32_t {
            return Al(self->value[0] == Pointer<Fake>(args[0])->value[0]);
        });
        F(2).Set(5, "", 0, [](Fake *self, uint32_t *) -> uint32_t { return Word(&F(5 + self->value[0])); });
        F(2).Set(6, "", 0, [](Fake *self, uint32_t *) -> uint32_t { return ++self->value[0], 0; });
        remove(rng(), reinterpret_cast<cICompositionTreeNode *>(&F(1)));
    });
}

// ---- the models ----

namespace build {

using namespace outfitfx;

constexpr uint32_t kBodyPartCell = 0x10faf70, kPersistCell = 0x10faf6c;

constexpr unsigned kBodyParts = 1, kLoaded = 2, kUndressed = 3, kChild = 4, kCom = 5, kBone = 6, kParent = 7, kPersist = 8;
constexpr unsigned kOverlays = 9, kOverlayCount = 2, kModels = 11, kModelCount = 3, kParts = 14, kPartCount = 2;
constexpr unsigned kCopies = 16, kCopyCount = 3, kLinked = 19, kLinkedCount = 3;

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&F(kCom)); }

std::vector<cRZAutoRefCount<cIDataListExtension>> gLists; // the "bone_adjust" lists made
uint32_t GetClassObject(Fake *, uint32_t *args)
{
    Ev(*Pointer<uint32_t>(args[2]));
    if (args[0] == cDataListExtension::kClassId) {
        const difftest::NotCounted bookkeeping;
        gLists.emplace_back(static_cast<cIDataListExtension *>(new cDataListExtension));
        gLists.back()->AddRef();
        return Give(args[2], gLists.back().Get()), 1;
    }
    if (args[0] == cDataListItem::kClassId) { // the lists make their items through the COM too
        cRZAutoRefCount<cIGZUnknown> item(cDataListItem::Create());
        return item->QueryInterface(args[1], Pointer<void *>(args[2]));
    }
    ++gNode->refs;
    return Give(args[2], gNode), 1;
}
void LogFloats(const float *values, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) Ev(Bits(values[i]));
}
uint32_t AddExtension(Fake *, uint32_t *args)
{
    for (auto &list : gLists) {
        if (Word(static_cast<cIExtension *>(list.Get())) != args[0]) continue;
        LogText(list->GetListName());
        Ev(list->GetCount());
        for (uint32_t i = 0; i < list->GetCount(); ++i) {
            const char *const name = list->GetItemName(int32_t(i));
            LogText(name);
            Ev(list->GetItemType(int32_t(i)));
            float values[4] = {};
            cRZString text;
            if (list->GetString(name, text.AsInterface())) LogText(text.ToChar());
            if (list->GetVector3(name, values)) LogFloats(values, 3);
            if (list->GetQuaternion(name, values)) LogFloats(values, 4);
        }
        return 0;
    }
    return Ev(0xbad), 0;
}
uint32_t GiveTransform(Fake *, uint32_t *args)
{
    for (float &value : Pointer<cRigidTransform>(args[0])->mValues) value = RandomFloat();
    return args[0];
}

void __fastcall StandAddShapeTo(Outfit *self, void *, void *model, void *shape)
{
    Ev(0x2ec0), Ev(self->id), Ev(Norm(model)), Ev(Norm(shape));
}
uint32_t __fastcall StandRemoveSkinNamed(Outfit *self, void *, void *model, const cRZString *name)
{
    Ev(0x30b0), Ev(self->id), Ev(Norm(model));
    LogText(name->ToChar());
    return Al(OneIn(2));
}
void __cdecl StandRemoveInTree(uint32_t iid, cICompositionTreeNode *node) { Ev(0x6c30), Ev(iid), Ev(Norm(node)); }
cITransformNode *__cdecl StandFindNodeByName(const char *name, cICompositionTreeNode *node, int32_t skipFlag)
{
    Ev(0xf19d);
    LogText(name);
    Ev(Norm(node)), Ev(uint32_t(skipFlag));
    return OneIn(5) ? nullptr : reinterpret_cast<cITransformNode *>(&F(kBone));
}

IdVector gIds; // of the pet's body parts
Key gFamilies[2];

void SetBodyParts()
{
    F(kBodyParts).Set(52, "ddd", 0, [](Fake *, uint32_t *args) -> uint32_t { // GetPart: a human's is always there
        return args[2] != 0 && OneIn(4) ? 0 : Word(&F(kParts + gRng() % kPartCount));
    });
    F(kBodyParts).Set(53, "dddxxx", 0, [](Fake *, uint32_t *args) -> uint32_t { // CollectLinkedParts
        auto &objects = *Pointer<ServiceRefVector>(args[3]);
        auto &categories = *Pointer<IdVector>(args[4]);
        auto *const families = Pointer<nTSCASCore::GuidVector>(args[5]);
        Ev(objects.Size()), Ev(uint32_t(categories.size())), Ev(families ? uint32_t(families->size()) : 0xffffffff);
        for (uint32_t n = gRng() % 4; n != 0; --n) {
            objects.PushBack(&F(kLinked + gRng() % kLinkedCount));
            categories.push_back(gRng());
            if (!families) continue;
            const Key family = OneIn(2) ? Key{} : gFamilies[gRng() % 2];
            families->push_back({{family.type, family.group, family.instance, family.resource}});
        }
        return 0;
    });
    F(kBodyParts).Set(73, "", 0, [](Fake *, uint32_t *) -> uint32_t { return Word(&gIds); });
    F(kBodyParts).Set(80, "dddxx", 0, [](Fake *, uint32_t *args) -> uint32_t { // AverageWeightedOffset
        LogText(Pointer<const char>(args[3]));
        for (uint32_t i = 0; i < 3; ++i) Pointer<float>(args[4])[i] = RandomFloat();
        return Al(!OneIn(5));
    });
    F(kBodyParts).Set(82, "dddp"); // ApplyBoneAdjusts
    F(kBodyParts).Set(83, "ddxxx", 0, [](Fake *, uint32_t *args) -> uint32_t { // GetNodeTransform: written, or left alone
        LogText(Pointer<const char>(args[2]));
        LogFloats(Pointer<float>(args[3]), 3), LogFloats(Pointer<float>(args[4]), 4);
        if (OneIn(3)) return Al(false);
        for (uint32_t i = 0; i < 3; ++i) Pointer<float>(args[3])[i] = RandomFloat();
        for (uint32_t i = 0; i < 4; ++i) Pointer<float>(args[4])[i] = RandomFloat();
        return Al(true);
    });
}

void SetNodes()
{
    F(kLoaded).Set(0, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return Ev(*Pointer<uint32_t>(args[1])), GiveFake(args[1], kUndressed);
    });
    F(kUndressed).Set(42, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // GetChildren
        auto *const child = reinterpret_cast<cICompositionTreeNode *>(&F(kChild));
        *Pointer<cChildRange>(args[0]) = {child, child, nullptr};
        return args[0];
    });
    F(kUndressed).Set(15, "ddxp", 0, [](Fake *, uint32_t *args) -> uint32_t { // Clone
        return Ev(*Pointer<uint32_t>(args[2])), GiveFake(args[2], kModels + gRng() % kModelCount);
    });
    F(kChild).Set(0, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        Ev(*Pointer<uint32_t>(args[1]));
        if (OneIn(3)) return Al(false);
        return ++gNode->refs, Give(args[1], gNode), Al(true);
    });
    F(kChild).Set(45, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return Ev(args[0] == Word(gNode)), 0; }); // AddChild
    for (unsigned i = 0; i < kModelCount; ++i) {
        F(kModels + i).Set(63, "d");
        F(kModels + i).Set(22, "x", 0, &AddExtension);
    }
    for (unsigned i = kParts; i < kLinked + kLinkedCount; ++i) {
        F(i).Set(15, "ddxp", 0, [](Fake *, uint32_t *args) -> uint32_t { // a shape's Clone
            Ev(*Pointer<uint32_t>(args[2]));
            return OneIn(8) ? 0 : GiveFake(args[2], kCopies + gRng() % kCopyCount);
        });
    }
    F(kBone).Set(53, "x", 0, &GiveTransform);
    F(kBone).Set(34, "", &F(kParent));
    F(kParent).Set(54, "x", 0, &GiveTransform);
}

} // namespace build

DIFF_TEST(cTSSimOutfitData_BuildPartModels, 0xb9c8c0)
{
    using namespace build;
    svcfx::Globals globals;
    globals.Set(kBodyPartCell, &F(kBodyParts));
    globals.Set(kPersistCell, &F(kPersist));
    globals.SetWord(0x10d9f64, uint32_t(INT32_MIN)); // the zero id's guard: built
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn addShape{0xb92ec0, &Obj::AddShapeTo, &StandAddShapeTo};
    shape::StandIn removeSkin{0xba30b0, &Obj::RemoveSkinNamed, &StandRemoveSkinNamed};
    shape::StandIn removeInTree{0xc76c30, &nTSCASCore::RemoveExtensionsOfKindInTree, &StandRemoveInTree};
    shape::StandIn findNode{0xae7490, &FindNodeByName, &StandFindNodeByName};
    using Fn = void(__thiscall *)(void *, uint32_t, uint32_t, OutfitModelVector *, std::vector<uint32_t> *);
    Check<Fn>(ctx, "BuildPartModels", 0xb9c8c0, Body(&Obj::BuildPartModels), 2500, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        ShapeNode node;
        node.Fill(kParts, rng() % 4);
        gNode = &node;
        gLists.clear();
        F(kCom).Set(3, "ddx", 0, &GetClassObject);
        SetBodyParts();
        SetNodes();
        for (Key &family : gFamilies) family = SomeKey(1 + rng() % 3);
        F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            Ev(*Pointer<uint32_t>(args[2]));
            return OneIn(4) ? Al(false) : (GiveFake(args[2], kOverlays + gRng() % kOverlayCount), Al(true));
        });
        for (unsigned i = 0; i < kOverlayCount; ++i) {
            F(kOverlays + i).Set(4, "", rng() % 4 ? 8 : rng() % 10);
            F(kOverlays + i).Set(5, "", 0, [](Fake *, uint32_t *) -> uint32_t { return Word(&gFamilies[gRng() % 2]); });
        }
        for (uint32_t n = rng() % 6; n != 0; --n) gIds.push_back(rng() % 6);

        Outfit outfit(1, rng);
        outfit.Record(24, "", rng() % 2 ? 1 : 1u << rng() % 4);
        outfit.Record(88, "x", 0, [](Outfit &, const uint32_t *args) -> uint32_t {
            return Ev(*Pointer<uint32_t>(args[0])), GiveFake(args[0], kLoaded);
        });
        static ResourceKeyVector accessories;
        accessories = RandomKeys(rng, 3);
        outfit.Record(42, "dd", 0, [](Outfit &, const uint32_t *) -> uint32_t { return OneIn(3) ? Word(&accessories) : 0; });
        OutfitModelVector models;
        std::vector<uint32_t> categories;
        if (rng() % 4 == 0) models.emplace_back(reinterpret_cast<cICompositionTreeNode *>(&F(kModels))), categories.push_back(77);
        call(outfit, rng() % 8, rng() % 2, &models, &categories);

        Ev(uint32_t(models.size()));
        for (const auto &model : models) Ev(Norm(model.Get()));
        Ev(uint32_t(categories.size()));
        for (uint32_t category : categories) Ev(category);
        models.clear();
        for (auto &list : gLists) Ev(list->AddRef()), list->Release();
        gLists.clear();
        LogRefs();
        Ev(node.refs), Ev(uint32_t(node.shapes.size()));
        ResourceKeyVector().swap(accessories);
        IdVector().swap(gIds);
        outfit.Capture();
    });
}

// ---- storing them ----

namespace save {

using namespace outfitfx;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kBodyPartCell = 0x10faf70;

constexpr unsigned kPersist = 1, kCatalog = 2, kBodyParts = 3, kSegment = 4, kCom = 5, kArchetype = 6, kSkin = 7, kModel = 8,
                   kShape = 9, kMesh = 10, kTones = 11, kToneCount = 3, kModels = 14, kModelCount = 3, kResource = 17,
                   kPersistResource = 18;

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&F(kCom)); }

uint32_t gMissing; // one resource in so many is missing

uint32_t LogKeyArg(Fake *, uint32_t *args) { return LogKey(Pointer<const Key>(args[0])), 0; }
uint32_t LogTextArg(Fake *, uint32_t *args) { return LogText(Pointer<const char>(args[0])), 0; }
uint32_t GiveKey(Fake *, uint32_t *args)
{
    *Pointer<Key>(args[0]) = RandomKey(gRng);
    return args[0];
}
// One of the outfit's own lists of names, by its place in the outfit.
uint32_t LogNames(Fake *, uint32_t *args) { return Ev(args[0] - Word(gOutfits.back()->bytes)), 0; }

void __cdecl StandFindShape(cIShapeRefNode *shapes, const char *name, cIShape **outShape, cIGeometryNode **outMesh)
{
    Ev(0x8120);
    Ev(Word(shapes) == Word(gNode));
    LogText(name);
    *outShape = OneIn(6) ? nullptr : reinterpret_cast<cIShape *>(&F(kShape));
    *outMesh = OneIn(6) ? nullptr : reinterpret_cast<cIGeometryNode *>(&F(kMesh));
}

// What a stored skin says of itself.
void LogEntry(nTSCASCore::cITSSkinEntryBase *base)
{
    const Key key = base->GetKey();
    LogKey(&key);
    for (uint32_t word : {base->GetSkinType(), base->GetVersion(), base->GetAge(), base->GetGender(), base->GetSpecies(),
                          base->GetParts(), base->GetFlags(), Bits(base->GetGenetic()), uint32_t(uint16_t(base->GetPriority()))})
        Ev(word);
    LogText(base->GetName());
    LogKey(base->GetCreator());
    LogKey(base->GetFamily());
    cRZAutoRefCount<nTSCASCore::cITSSkinEntry> skin;
    if (!base->QueryInterface(nTSCASCore::cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) return Ev(0xbad);
    LogKey(skin->GetSkinTone());
    LogKey(skin->GetHairTone());
    Ev(skin->GetCategory()), Ev(skin->GetShoe()), Ev(skin->GetFitness());
    const Key model = skin->GetResourceKey();
    LogKey(&model);
}

void __fastcall FindType1(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, const Key *skinTone,
                          const Key *hairTone, uint32_t species, uint32_t parts, uint32_t category, const Key *creator)
{
    Ev(0xf17d);
    for (uint32_t word : {uint32_t(out->size()), ages & 0xff, genders & 0xff, species & 0xff, parts, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, creator}) LogKey(key);
    if (OneIn(2)) out->push_back(&F(kSkin));
}
uint32_t FindType3(Fake *, uint32_t *args)
{
    auto &out = *Pointer<SkinPtrVector>(args[0]);
    Ev(uint32_t(out.size()));
    for (uint32_t i = 1; i < 4; ++i) Ev(args[i] & 0xff); // bytes
    for (uint32_t n = gRng() % 4; n != 0; --n) out.push_back(&F(kTones + gRng() % kToneCount));
    return 0;
}

void SetBodyParts()
{
    Fake &bodyParts = F(kBodyParts);
    bodyParts.Set(5, "px", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[1])), 0; });
    bodyParts.Set(6, "x", 0, &LogTextArg);
    bodyParts.Set(16, "");
    bodyParts.Set(22, "dddddd");
    bodyParts.Set(28, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogText(Pointer<const char>(args[0])), Ev(args[1] & 0xff), 0;
    });
    bodyParts.Set(29, "xxxxxxx", 0, [](Fake *, uint32_t *args) -> uint32_t { // CopyFrom: the outfit and six bools
        Ev(OutfitId(args[0]));
        for (uint32_t i = 1; i < 7; ++i) Ev(args[i] & 0xff);
        return 0;
    });
    bodyParts.Set(30, "p", 0, [](Fake *, uint32_t *) -> uint32_t { return Al(!OneIn(3)); });
    for (unsigned slot : {42u, 44u, 46u}) bodyParts.Set(slot, "x", 0, &LogNames);
    bodyParts.Set(48, "xdx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogText(Pointer<const char>(args[0])), Ev(args[2] & 0xff), 0;
    });
    bodyParts.Set(54, "x", 0, &LogKeyArg);
    bodyParts.Set(71, "d");
    bodyParts.Set(74, "x", 0, &LogKeyArg);
}

void SetPersist()
{
    F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
        LogKey(Pointer<const Key>(args[0]));
        Ev(*Pointer<uint32_t>(args[2]));
        if (OneIn(gMissing)) return Al(false);
        unsigned fake = kArchetype;
        if (args[1] == nTSCASCore::cITSSkinEntry::kInterfaceId) fake = kSkin;
        else if (args[1] == cIResourceNode::kIid) fake = kModel;
        return GiveFake(args[2], fake), Al(true);
    });
    F(kPersist).Set(16, "xp", 0, [](Fake *, uint32_t *args) -> uint32_t { // SaveResource: the archetype or a skin
        if (args[0] == Word(&F(kArchetype))) Ev(0xa9c4);
        else LogEntry(Pointer<nTSCASCore::cITSSkinEntryBase>(args[0]));
        return Al(!OneIn(20));
    });
    F(kPersist).Set(17, "x", 0, &LogKeyArg);
    F(kSegment).Set(10, "");
    F(kSegment).Set(20, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogKey(Pointer<const Key>(args[0])), Al(OneIn(4));
    });
    F(kCom).Set(3, "ddx", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return Ev(*Pointer<uint32_t>(args[2])), GiveFake(args[2], kArchetype);
    });
    F(kArchetype).Set(4, "x", 0, &LogKeyArg);
}

} // namespace save

DIFF_TEST(cTSSimOutfitData_SaveFaceSkins, 0xba3e40)
{
    using namespace save;
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kBodyPartCell, &F(kBodyParts));
    globals.SetWord(0x10d9f64, uint32_t(INT32_MIN)); // the zero id's guard: built
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn findShapeRef{0xaeba70, &ShapeRefOfNodeOrSubtree, &StandShapeRef};
    shape::StandIn findShape{0xb98120, &nTSCASCore::FindShapeWithSubset, &StandFindShape};
    using Fn = bool(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, const Key *, const Key *, uint32_t);
    Check<Fn>(ctx, "SaveFaceSkins", 0xba3e40, Body(&Obj::SaveFaceSkins), 5000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gMissing = rng() % 2 ? 3 : 1000;
        ShapeNode node;
        gNode = rng() % 8 ? &node : nullptr;
        SetPersist();
        SetBodyParts();
        F(kCatalog).table[11] = reinterpret_cast<void *>(&FindType1);
        F(kCatalog).Set(17, "xxxxdd", 0, &FindType3);
        static Key tones[kToneCount];
        for (unsigned i = 0; i < kToneCount; ++i) {
            tones[i] = RandomKey(rng);
            F(kTones + i).Set(4, "", &tones[i]);
        }
        F(kSkin).Set(10, "x", 0, &GiveKey);
        F(kShape).Set(53, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
            return LogText(Pointer<const char>(args[0])), OneIn(4) ? 0 : Word("a material");
        });
        for (unsigned i = 0; i < kModelCount; ++i) {
            F(kModels + i).Set(62, "", &F(kResource));
            F(kModels + i).Set(64, "", 0, [](Fake *, uint32_t *) -> uint32_t {
                static const uint32_t kWords[] = {3, 9, 14, 15, 4, 0};
                return kWords[gRng() % 6];
            });
        }
        F(kResource).Set(8, "", &F(kPersistResource));
        F(kPersistResource).Set(3, "x", 0, &GiveKey);

        Outfit outfit(1, rng);
        static const uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x20, 0x40, 0x20, 0x40, 0, 0x48, 0x80};
        outfit->mAges = kAges[rng() % 12];
        outfit->mGenders = 1 + rng() % 3;
        if (rng() % 3) outfit->mSpecies = rng() % 2;
        outfit->mAllowedParts = rng() % 2 ? 0x3fff : rng();
        if (rng() % 4) outfit->mPartKeys[OutfitPartMapKey(2, 1)] = RandomKeys(rng, 4);
        outfit.Record(89, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t {
            return Ev(self->mAges), self->mSkeletonKey = SomeKey(9), self->mStretch = 0.5f, 0;
        });
        outfit.Record(93, "ddxx", 0, [](Outfit &self, const uint32_t *args) -> uint32_t {
            if (OneIn(2)) self->mHairTone = SomeKey(10); // whatever happens here, the outfit gets its own back
            auto &models = *Pointer<OutfitModelVector>(args[2]);
            auto &categories = *Pointer<std::vector<uint32_t>>(args[3]);
            Ev(uint32_t(models.size())), Ev(uint32_t(categories.size()));
            for (uint32_t n = gRng() % 4; n != 0; --n) {
                models.emplace_back(reinterpret_cast<cICompositionTreeNode *>(&F(kModels + gRng() % kModelCount)));
                categories.push_back(gRng());
            }
            return 0;
        });
        outfit.Record(94, "xpxd", 0, [](Outfit &, const uint32_t *args) -> uint32_t {
            const auto &models = *Pointer<const OutfitModelVector>(args[0]);
            for (const auto &model : models) Ev(Norm(model.Get()));
            return LogText(Pointer<const char>(args[2])), 0;
        });
        outfit.Record(115, "d", 0, [](Outfit &, const uint32_t *) -> uint32_t { return Al(OneIn(2)); });

        static const uint32_t kFlags[] = {0, 1, 0x100, 1}; // bools with the bytes above them left over
        const Key hair = RandomKey(rng), skin = RandomKey(rng);
        Ev(call(outfit, &F(kSegment), rng(), kFlags[rng() % 4], kFlags[rng() % 4], rng() % 2 ? &hair : nullptr,
                rng() % 2 ? &skin : nullptr, rng() % 2 ? 1 + rng() % 5 : 0));
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
    });
}
