// Differential tests for nTSCASCore::cTSSimOutfitData and a Sim's model: SelectDefaultSkeleton 0xb94cf0, LoadSkeletonModel
// 0xb94aa0, VisitSkeletonNodes 0xba3280, ApplyFitnessMorphs 0xba6f90, AttachSkin 0xba9da0 (the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Nodes, shapes and services are svcfx fakes, the extensions our real ones (both sides call them through their vtables). The
// scene graph's free functions are stood in for on both sides (they have tests of their own).
//
// Narrowed:
// - VisitSkeletonNodes gets models with at least as many nodes as the skeleton: with fewer the original reads past the end of
//   the model's list (the loop 0xba3380-0xba33b1 counts the skeleton's nodes only; ORIGINAL-BUG in the source).
// - LoadSkeletonModel: the shared model's Clone and the copy's QueryInterface always answer. The original uses both unchecked
//   (0xb94b64-0xb94b72, 0xb94b7d).
// - AttachSkin: the class objects are always made. The original uses the skin unchecked (0xba9e38-0xba9e4a).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc;

template <class T> T *Node(unsigned fake) { return reinterpret_cast<T *>(&F(fake)); }
uint32_t Norm(const void *p) { return svcfx::Norm(Word(p)); }

// The skeleton's key: what slot 39 answers, given by slot 89 when it was zero.
void RecordSkeleton(Outfit &outfit, Rng &rng)
{
    if (rng() % 2) outfit->mSkeletonKey = Key{};
    else outfit->mSkeletonKey = Key{0, 0, 0, 0}, (&outfit->mSkeletonKey.type)[rng() % 4] = 1 + rng() % 9;
    outfit.Record(39, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { return Word(&self->mSkeletonKey); });
    outfit.Record(89, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { return self->mSkeletonKey = Key{5, 6, 7, 8}, 0; });
}

// The persist system: GetResource(key, iid, out, 0, 0) answers fake 2, or no.
bool gFound;
void RecordPersist(Rng &rng)
{
    gFound = rng() % 5 != 0;
    F(1).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
        LogKey(Pointer<const Key>(args[0]));
        Ev(*Pointer<uint32_t>(args[2]));
        if (!gFound) return 0;
        Give(args[2], &F(2));
        ++F(2).refs;
        return 1;
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SelectDefaultSkeleton, 0xb94cf0)
{
    Check<void(__thiscall *)(void *)>(ctx, "SelectDefaultSkeleton", 0xb94cf0, Body(&Obj::SelectDefaultSkeleton), 2000, [](Rng &rng, auto call) {
        static const uint32_t kAges[] = {0, 1, 2, 3, 4, 5, 8, 0x10, 0x20, 0x40, 0x80, 0x24};
        static const uint32_t kSpecies[] = {0, 1, 2, 3, 4, 5, 8, 9, 0x10};
        Outfit outfit(1, rng);
        outfit->mAges = kAges[rng() % 12];
        outfit->mSpecies = kSpecies[rng() % 9];
        outfit.Record(54, "d");
        outfit.Record(66, "k");
        call(outfit);
        outfit.Capture();
    });
}

namespace {

cISkinExtension *gSkin;
void LogSkin(cISkinExtension *skin)
{
    if (skin != gSkin) return Ev(0xbad);
    Ev(skin != nullptr);
    if (!skin) return;
    Ev(skin->AddRef());
    skin->Release();
}
cISkinExtension *__cdecl StandAddSkinExtension(cICompositionTreeNode *node, const char *name, uint32_t word, int32_t filter)
{
    Ev(0xadd5);
    Ev(Norm(node));
    LogText(name);
    Ev(word);
    Ev(uint32_t(filter));
    return gSkin;
}
void __cdecl StandUndoSkin(cISkinExtension *skin)
{
    Ev(0x0d05);
    LogSkin(skin);
}
uint32_t gArms; // bit 0: the left arm is there, bit 1: the right
cITransformNode *__cdecl StandFindNodeByName(const char *name, cICompositionTreeNode *node, int32_t skipFlag)
{
    Ev(0xf19d);
    LogText(name);
    Ev(Norm(node));
    Ev(uint32_t(skipFlag));
    const uint32_t side = name[0] == 'r';
    return gArms >> side & 1 ? Node<cITransformNode>(5 + side) : nullptr;
}
cIBoneDataExtension *gBones[2]; // an arm without one: null

} // namespace

DIFF_TEST(cTSSimOutfitData_LoadSkeletonModel, 0xb94aa0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(1));
    shape::StandIn addSkin{0xae9da0, &AddSkinExtension, &StandAddSkinExtension};
    shape::StandIn undoSkin{0xaea360, &UndoSkin, &StandUndoSkin};
    shape::StandIn findNode{0xae7490, &FindNodeByName, &StandFindNodeByName};
    Check<void(__thiscall *)(void *, void **)>(ctx, "LoadSkeletonModel", 0xb94aa0, Body(&Obj::LoadSkeletonModel), 2000, [](Rng &rng, auto call) {
        cRZAutoRefCount<cISkinExtension> skin(rng() % 6 ? static_cast<cISkinExtension *>(new cSkinExtension) : nullptr);
        gSkin = skin.Get();
        gArms = rng();
        cRZAutoRefCount<cIBoneDataExtension> bones[2];
        for (unsigned i = 0; i < 2; ++i) {
            bones[i] = static_cast<cIBoneDataExtension *>(new cBoneDataExtension);
            bones[i]->SetAxisS(7);
            gBones[i] = rng() % 4 ? bones[i].Get() : nullptr;
        }
        RecordPersist(rng);
        F(2).Set(15, "ddxp", 0, [](Fake *, uint32_t *args) -> uint32_t {
            Ev(*Pointer<uint32_t>(args[2]));
            Give(args[2], &F(3));
            return ++F(3).refs;
        });
        F(3).Set(0, "dx", 0, [](Fake *, uint32_t *args) -> uint32_t { return Give(args[1], &F(4)), ++F(4).refs, 1; });
        for (unsigned i = 0; i < 2; ++i) {
            F(5 + i).Set(24, "dxp", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                Ev(*Pointer<uint32_t>(args[1]));
                cIBoneDataExtension *const bone = gBones[self->id - 205];
                if (!bone) return 0;
                bone->AddRef();
                Give(args[1], bone);
                return 1;
            });
        }

        Outfit outfit(1, rng);
        RecordSkeleton(outfit, rng);
        outfit.Record(22, "", rng() % 4 ? 4 : 1u << rng() % 7);
        outfit.Record(24, "", rng() % 4 ? 1 : 1u << rng() % 4);
        void *out = &F(9);
        call(outfit, &out);
        Ev(Norm(out));
        LogSkin(gSkin);
        for (auto &bone : bones) Ev(uint32_t(bone->GetAxisS())), Ev(bone->AddRef()), bone->Release();
        outfit.Capture();
    });
}

namespace {

constexpr unsigned kNodes = 8, kNodeCount = 6;
uint32_t gNodeCounts[2]; // of the model, of the skeleton
void __cdecl StandCollectNodes(cICompositionTreeNode *node, std::vector<cICompositionTreeNode *> &out)
{
    Ev(0xc011);
    Ev(Norm(node));
    Ev(uint32_t(out.size()));
    const bool skeleton = node == Node<cICompositionTreeNode>(2);
    // The skeleton's own nodes answer nothing: they are never asked.
    for (uint32_t i = 0; i < gNodeCounts[skeleton]; ++i)
        out.push_back(Node<cICompositionTreeNode>(skeleton ? kNodes + kNodeCount + i : kNodes + i));
}

} // namespace

DIFF_TEST(cTSSimOutfitData_VisitSkeletonNodes, 0xba3280)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(1));
    shape::StandIn collect{0xaea980, &CollectNodes, &StandCollectNodes};
    Check<void(__thiscall *)(void *, void *)>(ctx, "VisitSkeletonNodes", 0xba3280, Body(&Obj::VisitSkeletonNodes), 1000, [](Rng &rng, auto call) {
        RecordPersist(rng);
        gNodeCounts[0] = rng() % (kNodeCount + 1);
        gNodeCounts[1] = rng() % (gNodeCounts[0] + 1);
        for (unsigned i = 0; i < kNodeCount; ++i) {
            F(kNodes + i).Set(0, "dx", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                Ev(*Pointer<uint32_t>(args[1]));
                if (self->id & 1) return 0;
                Give(args[1], self);
                return ++self->refs, 1;
            });
        }
        Outfit outfit(1, rng);
        RecordSkeleton(outfit, rng);
        call(outfit, &F(3));
        for (unsigned i = 0; i < kNodeCount; ++i) Ev(uint32_t(F(kNodes + i).refs));
        outfit.Capture();
    });
}

namespace {

// The animation queue: its counting is its virtual base's (fake 4).
struct Queue {
    const void *vtable[33] = {};
    const void *const *face = vtable;
    const int32_t *vbtable = offsets;
    int32_t offsets[2] = {0, int32_t(Word(&F(4)) - Word(&vbtable))};
    Queue() { vtable[32] = reinterpret_cast<const void *>(&SetMorphWeight); }
    static void __fastcall SetMorphWeight(void *, void *, const char *name, uint32_t weight, uint32_t applyToIKObjects)
    {
        Ev(0x309f);
        LogText(name);
        Ev(weight);
        Ev(applyToIKObjects & 0xff);
    }
};
Queue *gQueue;

bool gMakesTraversal;
bool __cdecl StandApplyNamedPairs(cICompositionTreeNode *root, uint32_t filter, uint32_t mode, const char *first,
                                  const char *second, const nGZEvent::cAttributeValue *value, cIGZUnknown **cell)
{
    Ev(0xa991);
    Ev(Norm(root));
    Ev(filter);
    Ev(mode);
    LogText(first);
    LogText(second);
    Ev(Bits(value->mValues[0]));
    Ev(Norm(*cell));
    if (!*cell && gMakesTraversal) *cell = Node<cIGZUnknown>(5);
    return true;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ApplyFitnessMorphs, 0xba6f90)
{
    shape::StandIn apply{0xaeab90, &ApplyNamedPairs, &StandApplyNamedPairs};
    Check<void(__thiscall *)(void *, void *)>(ctx, "ApplyFitnessMorphs", 0xba6f90, Body(&Obj::ApplyFitnessMorphs), 500, [](Rng &rng, auto call) {
        Queue queue;
        gQueue = rng() % 5 ? &queue : nullptr;
        gMakesTraversal = rng() % 4 != 0;
        F(2).Set(24, "dxp", 0, [](Fake *, uint32_t *args) -> uint32_t {
            Ev(*Pointer<uint32_t>(args[1]));
            if (!gQueue) return 0;
            Give(args[1], &gQueue->face);
            return ++F(4).refs, 1;
        });
        Outfit outfit(1, rng);
        outfit.Record(40, "", rng() % 5);
        call(outfit, rng() % 8 ? &F(2) : nullptr);
        outfit.Capture();
    });
}

namespace {

// A shape node: cIShapeRefNode's slots end past the svcfx fakes'. Counted by fake 6.
struct ShapeRef {
    const void *vtable[100] = {};
    const void *const *face = vtable;
    bool hasShape = false;
    ShapeRef()
    {
        vtable[1] = reinterpret_cast<const void *>(&AddRef);
        vtable[2] = reinterpret_cast<const void *>(&Release);
        vtable[94] = reinterpret_cast<const void *>(&AddShape);
        vtable[99] = reinterpret_cast<const void *>(&HasShape);
    }
    cIShapeRefNode *Get() { return reinterpret_cast<cIShapeRefNode *>(&face); }
    static uint32_t __fastcall AddRef(void *, void *) { return Ev(0x5a01), uint32_t(++F(6).refs); }
    static uint32_t __fastcall Release(void *, void *) { return Ev(0x5a02), uint32_t(--F(6).refs); }
    static void __fastcall AddShape(void *, void *, void *shape) { Ev(0x5a94), Ev(Norm(shape)); }
    static uint32_t __fastcall HasShape(void *self, void *, void *shape);
};
ShapeRef *gShapeRef;
bool gHasShapeNode; // the mesh has a shape node already
uint32_t __fastcall ShapeRef::HasShape(void *, void *, void *shape) { return Ev(0x5a99), Ev(Norm(shape)), gShapeRef->hasShape; }

cIGZCOM *__cdecl StandGZCOM() { return Node<cIGZCOM>(1); }
uint32_t GetClassObject(Fake *, uint32_t *args)
{
    Ev(*Pointer<uint32_t>(args[2]));
    if (args[0] == cSkinExtension::kClassId) return gSkin->AddRef(), Give(args[2], gSkin), 1;
    return gShapeRef->Get()->AddRef(), Give(args[2], gShapeRef->Get()), 1;
}
void __cdecl StandUndoSkinsWithWord(cIObjectGraphNode *node, uint32_t word)
{
    Ev(0x0d06);
    Ev(Norm(node));
    Ev(word);
}
cIGZUnknown *__cdecl StandShapeRef(cICompositionTreeNode *node)
{
    Ev(0x5a9e);
    Ev(Norm(node));
    return gHasShapeNode ? gShapeRef->Get() : nullptr;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_AttachSkin, 0xba9da0)
{
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn undoSkins{0xaea4b0, &UndoSkinsWithWord, &StandUndoSkinsWithWord};
    shape::StandIn findShapeRef{0xaeba70, &ShapeRefOfNodeOrSubtree, &StandShapeRef};
    using Fn = void(__thiscall *)(void *, void *, void *, void *, uint32_t, const char *, uint32_t);
    Check<Fn>(ctx, "AttachSkin", 0xba9da0, Body(&Obj::AttachSkin), 2000, [](Rng &rng, auto call) {
        ShapeRef shapeRef;
        shapeRef.hasShape = rng() % 3 == 0;
        gShapeRef = &shapeRef;
        gHasShapeNode = rng() % 2;
        cRZAutoRefCount<cISkinExtension> skin(static_cast<cISkinExtension *>(new cSkinExtension));
        gSkin = skin.Get();

        F(1).Set(3, "ddx", 0, &GetClassObject);
        F(2).Set(22, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // the model's AddExtension
            return Ev(args[0] == Word(static_cast<cIExtension *>(gSkin))), 0;
        });
        static bool hasChild;
        hasChild = rng() % 3 != 0;
        F(3).Set(42, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // the mesh's GetChildren
            auto *const child = hasChild ? Node<cICompositionTreeNode>(4) : nullptr;
            *Pointer<cChildRange>(args[0]) = {child, child, nullptr};
            return args[0];
        });
        F(4).Set(45, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return Ev(args[0] == Word(gShapeRef->Get())), 0; });

        Outfit outfit(1, rng);
        static const uint32_t kFlags[] = {0, 1, 0x100, 1};
        const std::string name = RandomText(rng);
        call(outfit, &F(2), &F(3), rng() % 5 ? &F(5) : nullptr, rng(), name.c_str(), kFlags[rng() % 4]);

        LogText(skin->GetName());
        Ev(skin->GetWord());
        Ev(skin->GetPairCount());
        if (skin->GetPairCount()) {
            Ev(Word(skin->GetPairFirstConst(0)) == Word(shapeRef.Get()));
            Ev(Norm(skin->GetPairSecondConst(0)));
        }
        LogSkin(gSkin);
        Ev(uint32_t(F(6).refs));
        outfit.Capture();
    });
}
