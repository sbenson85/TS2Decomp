#pragma once
// Fixture of tests/ts_object_asset_collector_*.cpp: the scene graph, packages, records and services a cTSObjectAssetCollector
// reaches, as recording fakes drawn from the seed, and a collector of each side per case.
//
// Each side's collector is built by its own constructor (the game's 0x37f430, and ours) on test memory and filled alike by our
// containers (the same MSVC 14.40 library); operator new and delete of the image are patched to the test's, so either side can free the
// other's nodes. Every case ends by destroying its collector with its side's destructor, so counts and freed blocks are
// compared each time. Strings, keys and records are logged by content (argument kind 'x' and the handler's own logging).
//
// Stood in for on both sides: cRZFileName's path constructor (the real one completes a relative path with
// GetCurrentDirectoryW, a trapped import; this one only splits).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "cas/cTSMaterialCatalog.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cRZAutoRefCount.h"
#include "hook/hooks.h"
#include "rz/GameAllocator.h"
#include "rz/cRZFileName.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "ts/cTSObjectAssetCollector.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace oac_test {

using namespace object_assets;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Collector = cTSObjectAssetCollector;

constexpr unsigned kNodes = 9, kRefNodes = 3, kLights = 4, kShapes = 4, kSegments = 3, kDefinitions = 2, kEntries = 4,
                   kMaterialDefs = 3, kSelectors = 3, kKeyLists = 2, kEventKeys = 5, kResourceNodes = 3, kAnimations = 3, kScenes = 2;
enum : unsigned {
    mPersist = 0, mManager, mCatalog, mMaterialManager, mUi, mThumbnails, mCustomContent, mPool, mPicture, mTranslation,
    mKeyTranslation, mTarget, mTargetFile, mTargetDb, mRecord, mStream, mWriter, mFileRef, mCursor, mBegin, mEnd, mObjectModule,
    mDefinitionTable, mSceneSystem, mWatcher,
    mSegment0, mFile0 = mSegment0 + kSegments, mResource0 = mFile0 + kSegments, mDefinition0 = mResource0 + kDefinitions,
    mSelector0 = mDefinition0 + kDefinitions, mNode0 = mSelector0 + kSelectors, mLightNode0 = mNode0 + kNodes,
    mShapeNode0 = mLightNode0 + kRefNodes, mLight0 = mShapeNode0 + kRefNodes, mShape0 = mLight0 + kLights,
    mMaterial0 = mShape0 + kShapes, mEntry0 = mMaterial0 + kMaterialDefs, mEntryBase0 = mEntry0 + kEntries,
    mKeyList0 = mEntryBase0 + kEntries, mEventKey0 = mKeyList0 + kKeyLists, mResourceNode0 = mEventKey0 + kEventKeys,
    kFakes = mResourceNode0 + kResourceNodes,
};
inline Obj gMore[kFakes];
inline Obj &M(unsigned i) { return gMore[i]; }
template <class T> T *As(Obj &fake) { return static_cast<T *>(static_cast<void *>(&fake)); }
inline unsigned IndexOf(const Obj *self, unsigned first) { return unsigned(self - &gMore[first]); }

inline std::mt19937 gRng;
inline uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
inline uint32_t Bool(uint32_t inverseOdds = 2) { return fuzz::DirtyBool(Draw(inverseOdds) != 0); }
template <class T = void> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

inline void LogChars(const char *text)
{
    Ev(uint32_t(std::strlen(text)));
    for (; *text; ++text) Ev(uint8_t(*text));
}
inline void LogText(uint32_t at) { LogChars(At<const char>(at)); }
inline void LogString(uint32_t at) { LogChars(At<const cRZString>(at)->mString.c_str()); }
inline void LogKey(uint32_t at)
{
    for (int i = 0; i < 4; ++i) Ev(At<const uint32_t>(at)[i]);
}
inline void WriteText(uint32_t string, const char *text) { At<cRZString>(string)->mString.assign(text); }

// An out pointer: whether it was null when the call was made; filled with `obj`, counted.
inline void Fill(uint32_t out, Obj &obj)
{
    Ev(*At<uint32_t>(out) != 0);
    ++obj.refs;
    *At<Obj *>(out) = &obj;
}
// An out pointer with the answer: true fills it, false fills it one time in three.
inline uint32_t Answer(uint32_t out, Obj &obj, uint32_t inverseOdds = 5)
{
    const uint32_t answer = Bool(inverseOdds);
    if ((answer & 1) || Draw(3) == 0) Fill(out, obj);
    return answer;
}

inline const char *const kNames[] = {"", "chair", "Chair", "a_material_name_longer_than_fifteen", "table-1", "x", "zzz_lamp_cres"};
constexpr uint32_t kNameCount = 7;
inline const char *const kPaths[] = {"C:\\Game\\Objects\\chair.package", "D:\\Downloads\\some.long.package.name.package", "plain",
                                     "C:\\Game\\.package", "a.b", "C:\\No\\Extension", ""};
inline const char *const kLists[] = {"", "walk", "walk,run", " walk , run ,,\tsit", ",", "a_long_animation_name_here,b", " \t ", "x,"};
template <size_t N> const char *Pick(const char *const (&list)[N]) { return list[Draw(uint32_t(N))]; }

// ---- the world for a seed ----

struct World {
    int firstChild[kNodes], next[kNodes], end[kNodes]; // the tree (0 the root; -1 none); where a node's range of children ends
    int lightNode[kNodes], shapeNode[kNodes];
    int light[kRefNodes];
    unsigned shapeCount[kRefNodes];
    nGZSceneGraph::cIShape *shapes[kRefNodes][3];
    unsigned bindings, position; // the walk over a shape's subset bindings
    unsigned segments;           // what GetSegmentsForGroup hands out
    unsigned entries;            // the catalogue's
    std::vector<uint32_t> words; // the reference list record being read
    size_t word;
    bool noUi, noThumbnails, noCustomContent, badMarkers;
};
inline World gWorld;

// ---- animations and scenes: their counted base is a virtual one ----

// The game's layout: the table, the virtual base table's word, and the base where that table says.
struct BasedFake {
    void **table;
    const int32_t *bases;
    void *slots[24];
    int32_t offsets[2];
    Obj base;
    unsigned id;
    int keyList;    // an animation's: which key list, or -1
    uint32_t takes; // a scene's
    const char *name;
    std::vector<const char *> lists;

    void Reset(unsigned number)
    {
        id = number;
        table = slots;
        bases = offsets;
        for (void *&slot : slots) slot = reinterpret_cast<void *>(&Unexpected);
        offsets[0] = -4;
        offsets[1] = int32_t(P(&base) - P(&bases));
        base.Reset(700 + number);
    }
    static void __fastcall Unexpected(BasedFake *self, void *) { Ev(0xbad00000 | self->id); }
};
inline BasedFake gAnimations[kAnimations], gScenes[kScenes];

inline void *__fastcall AnimationKeys(BasedFake *self, void *)
{
    Ev(0xa0170000 | self->id);
    return self->keyList < 0 ? nullptr : &M(mKeyList0 + self->keyList);
}
inline uint32_t __fastcall SceneTakes(BasedFake *self, void *) { return Ev(0xc0060000 | self->id), self->takes; }
inline const char *__fastcall SceneName(BasedFake *self, void *) { return Ev(0xc0070000 | self->id), self->name; }
inline const char *__fastcall SceneList(BasedFake *self, void *, uint32_t index)
{
    Ev(0xc0150000 | self->id);
    Ev(index);
    return self->lists[index];
}
inline int32_t __fastcall SceneCount(BasedFake *self, void *) { return Ev(0xc0160000 | self->id), int32_t(self->lists.size()); }

inline nGZSceneDBAnim::cICinematicScene *Scene(unsigned i)
{
    return static_cast<nGZSceneDBAnim::cICinematicScene *>(static_cast<void *>(&gScenes[i]));
}
inline nGZSceneDBAnim::cIAnimResource *Animation(unsigned i)
{
    return static_cast<nGZSceneDBAnim::cIAnimResource *>(static_cast<void *>(&gAnimations[i]));
}

// ---- handlers ----

inline uint32_t GetSystemService(Obj *, uint32_t *a)
{
    if (a[0] == 0xac59cfaf && a[1] == 0xec59ab01 && !gWorld.noCustomContent) return Fill(a[2], M(mCustomContent)), 1;
    if (a[0] == 0x0bd09b0b && a[1] == 0xebd09b07 && !gWorld.noUi) return Fill(a[2], M(mUi)), 1;
    return 0;
}
inline uint32_t GetClassObject(Obj *, uint32_t *a)
{
    if (a[0] != 0xedbf32a7 || a[1] != 0x0dbf32ca) return Ev(0xbad), 0;
    return Answer(a[2], M(mTranslation));
}
inline uint32_t GetSegments(Obj *, uint32_t *a)
{
    using SegmentRef = cRZAutoRefCount<cIGZPersistDBSegment>;
    auto &out = *At<std::vector<SegmentRef, GZServiceAllocator<SegmentRef>>>(a[1]);
    Ev(uint32_t(out.size()));
    for (unsigned i = 0; i < gWorld.segments; ++i) out.push_back(SegmentRef(As<cIGZPersistDBSegment>(M(mSegment0 + i))));
    return 0;
}
constexpr uint32_t kTypes[] = {0xac506764, 0x4f424a44, 0x42484156, 0x4e524546};
inline uint32_t GetKeys(Obj *, uint32_t *a)
{
    auto &out = *At<cIGZPersistResourceKeyList>(a[0]);
    Ev(uint32_t(out.size()));
    const uint32_t count = Draw(5);
    for (uint32_t i = 0; i < count; ++i) {
        cGZPersistResourceKey key;
        key.type = kTypes[Draw(4)];
        key.group = Draw(3) ? 0x7f000000 + Draw(3) : 0xffffffff;
        key.instance = Draw(0x10000);
        key.resource = Draw(3) ? Draw(9) : 0xffffffff;
        out.push_back(key);
    }
    return count;
}
// A record to read, drawn when it is opened: a marker, a version, a count and the keys.
inline void DrawReferenceList()
{
    const uint32_t marker = gWorld.badMarkers && Draw(4) == 0 ? Draw(2) : 0xdeadbeef;
    const uint32_t version = Draw(5) - 1, count = Draw(5);
    gWorld.words = {marker, version, count};
    for (uint32_t i = 0; i < count * 4; ++i) gWorld.words.push_back(Draw(4) ? gRng() : 0xffffffff);
    gWorld.word = 0;
}
inline uint32_t ReadWord(Obj *, uint32_t *a)
{
    *At<uint32_t>(a[0]) = gWorld.word < gWorld.words.size() ? gWorld.words[gWorld.word++] : 0xeeeeeeee;
    return Bool();
}
inline uint32_t QueryNode(Obj *self, uint32_t *a)
{
    const unsigned node = IndexOf(self, mNode0);
    if (a[0] == 0x053d200a && gWorld.lightNode[node] >= 0) return Fill(a[1], M(mLightNode0 + gWorld.lightNode[node])), 0xab01;
    if (a[0] == 0xa516cd10 && gWorld.shapeNode[node] >= 0) return Fill(a[1], M(mShapeNode0 + gWorld.shapeNode[node])), 0xab01;
    return 0xab00;
}
inline Obj *NodeAt(int index) { return index < 0 ? nullptr : &M(mNode0 + index); }

inline void BuildScene(std::mt19937 &rng)
{
    World &w = gWorld;
    for (unsigned i = 0; i < kNodes; ++i) w.firstChild[i] = w.next[i] = w.end[i] = -1;
    for (unsigned i = kNodes - 1; i > 0; --i) {
        const unsigned parent = rng() % i;
        w.next[i] = w.firstChild[parent];
        w.firstChild[parent] = int(i);
    }
    for (unsigned i = 0; i < kNodes; ++i) {
        w.lightNode[i] = int(rng() % (kRefNodes + 2)) - 2;
        w.shapeNode[i] = int(rng() % (kRefNodes + 2)) - 2;
        if (rng() % 5 == 0 && w.firstChild[i] >= 0) w.end[i] = w.next[w.firstChild[i]]; // a range over one child

        Obj &node = M(mNode0 + i);
        node.Set(0, "dx", 0, &QueryNode); // the out pointer: whether it was null
        node.Set(38, "", 0, [](Obj *self, uint32_t *) { return P(NodeAt(gWorld.next[IndexOf(self, mNode0)])); });
        node.Set(42, "x", 0, [](Obj *self, uint32_t *a) {
            const unsigned at = IndexOf(self, mNode0);
            Obj **range = At<Obj *>(a[0]);
            range[0] = NodeAt(gWorld.firstChild[at]);
            range[1] = nullptr; // where the range began: not read
            range[2] = NodeAt(gWorld.end[at]);
            return a[0];
        });
    }
    for (unsigned i = 0; i < kRefNodes; ++i) {
        w.light[i] = int(rng() % (kLights + 1)) - 1;
        w.shapeCount[i] = rng() % 4;
        for (auto &shape : w.shapes[i]) shape = As<nGZSceneGraph::cIShape>(M(mShape0 + rng() % kShapes));
        M(mLightNode0 + i).Set(95, "", 0, [](Obj *self, uint32_t *) {
            const int light = gWorld.light[IndexOf(self, mLightNode0)];
            return light < 0 ? 0u : P(&M(mLight0 + light));
        });
        M(mShapeNode0 + i).Set(93, "x", 0, [](Obj *self, uint32_t *a) {
            const unsigned at = IndexOf(self, mShapeNode0);
            auto *const range = At<nGZSceneGraph::cShapeRange>(a[0]);
            range->mFirst = gWorld.shapes[at];
            range->mCurrent = nullptr; // not read
            range->mEnd = gWorld.shapes[at] + gWorld.shapeCount[at];
            return a[0];
        });
    }
    for (unsigned i = 0; i < kShapes; ++i) {
        M(mShape0 + i).Set(43, "", 0xab00);
        M(mShape0 + i).Set(54, "xd", 0, [](Obj *, uint32_t *a) {
            gWorld.position = 0;
            gWorld.bindings = Draw(4);
            for (unsigned k = 0; k < 3; ++k) {
                At<Obj *>(a[0])[k] = &M(mCursor + k);
                ++M(mCursor + k).refs;
            }
            return a[0];
        });
    }
    M(mCursor).Set(4, "p", 0, [](Obj *, uint32_t *) { return fuzz::DirtyBool(gWorld.position >= gWorld.bindings); });
    M(mCursor).Set(5, "x", 0, [](Obj *, uint32_t *a) {
        *At<nGZSceneGraph::cSubsetBinding>(a[0]) = {"a subset", Draw(12), 0x11111111, 0x22222222};
        return a[0];
    });
    M(mCursor).Set(6, "", 0, [](Obj *, uint32_t *) { return ++gWorld.position, 0u; });
}

inline void BuildPackages()
{
    for (unsigned i = 0; i < kSegments; ++i) {
        Obj &segment = M(mSegment0 + i);
        segment.Set(0, "dx", 0, [](Obj *self, uint32_t *a) {
            if (a[0] != cIGZDBSegmentPackedFile::kIid) return Ev(0xbad), 0u;
            return Answer(a[1], M(mFile0 + IndexOf(self, mSegment0)), 6);
        });
        segment.Set(9, "", 0xab01);
        segment.Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), WriteText(a[0], Pick(kPaths)), 0u; });
        segment.Set(19, "xd", 0, &GetKeys);
        segment.Set(21, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), uint32_t(gRng()); });
        segment.Set(22, "xxd", 0, [](Obj *, uint32_t *a) {
            LogKey(a[0]);
            DrawReferenceList();
            return Answer(a[1], M(mRecord), 12);
        });
        Obj &file = M(mFile0 + i);
        file.Set(27, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Draw(40); });
        file.Set(28, "xxx", 0, [](Obj *, uint32_t *a) { // the stored bytes; now and then fewer than announced
            LogKey(a[0]);
            uint32_t &size = *At<uint32_t>(a[2]);
            Ev(size);
            for (uint32_t k = 0; k < size; ++k) At<uint8_t>(a[1])[k] = uint8_t(gRng());
            if (size && Draw(5) == 0) --size;
            return Bool();
        });
        file.Set(41, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Bool(); });
    }
    M(mTarget).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Answer(a[1], M(mTargetFile), 10); });
    M(mTarget).Set(3, "", &M(mTargetDb));
    M(mTarget).Set(4, "", 0x7f004321);
    M(mTargetFile).Set(29, "xxd", 0, [](Obj *, uint32_t *a) {
        LogKey(a[0]);
        for (uint32_t k = 0; k < a[2]; ++k) Ev(At<const uint8_t>(a[1])[k]);
        return Bool();
    });
    M(mTargetFile).Set(42, "xxd", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Ev(a[1] & 0xff), 0u; }); // a1: a bool
    // The record's query is not checked by the original: it always gives the stream, whatever it answers.
    M(mRecord).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Fill(a[1], M(mStream)), Bool(); });
    M(mRecord).Set(6, "", 0xab01);
    M(mStream).Set(13, "x", 0, &ReadWord); // where it goes: the record written shows it
    M(mStream).Set(15, "x", 0, &ReadWord);
    M(mTranslation).Set(3, "", &M(mKeyTranslation));
    M(mTranslation).Set(4, "dd");
}

inline void BuildServices()
{
    Obj &framework = svcfx::F(0);
    framework.Set(3, "ddx", 0, &GetClassObject); // the out pointers: whether they were null
    framework.Set(5, "ddx", 0, &GetSystemService);

    Obj &persist = M(mPersist);
    persist.Set(3, "", &M(mManager));
    persist.Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Draw(8) ? 0x7f000000 + Draw(100) : 0xffffffff; });
    persist.Set(38, "pppd", 0xab01);
    persist.Set(48, "dx", 0, &GetSegments);

    M(mManager).Set(5, "xdxdd", 0, [](Obj *, uint32_t *a) {
        return LogKey(a[0]), Answer(a[2], M(mResource0 + Draw(kDefinitions)), 4);
    });
    M(mManager).Set(13, "xp", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Bool(); });
    for (unsigned i = 0; i < kDefinitions; ++i) {
        M(mResource0 + i).Set(0, "dx", 0, [](Obj *self, uint32_t *a) {
            return Answer(a[1], M(mDefinition0 + IndexOf(self, mResource0)), 4);
        });
        Obj &definition = M(mDefinition0 + i);
        definition.Set(3, "d", 0, [](Obj *, uint32_t *) { return uint32_t(gRng()); });
        definition.Set(4, "dx", 0, [](Obj *, uint32_t *a) {
            const uint32_t answer = Bool(4);
            if (answer & 1) *At<uint32_t>(a[1]) = Draw(2) ? uint32_t(gRng()) : Draw(3) - 1;
            return answer;
        });
        definition.Set(8, "", 0, [](Obj *, uint32_t *) { return Bool(); });
        definition.Set(9, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    }

    M(mCatalog).Set(9, "xdddd", 0, [](Obj *, uint32_t *a) {
        auto &out = *At<MaterialList>(a[0]);
        Ev(out.mFirst != nullptr || out.mLast != nullptr);
        for (unsigned i = 0; i < gWorld.entries; ++i) out.PushBack(&M(mEntry0 + Draw(kEntries)));
        return 0u;
    });
    for (unsigned i = 0; i < kEntries; ++i) {
        M(mEntry0 + i).Set(0, "dx", 0, [](Obj *self, uint32_t *a) {
            return Answer(a[1], M(mEntryBase0 + IndexOf(self, mEntry0)), 4);
        });
        M(mEntry0 + i).Set(3, "", &M(mEntryBase0 + i));
        M(mEntryBase0 + i).Set(3, "x", 0, [](Obj *, uint32_t *a) {
            for (int k = 0; k < 4; ++k) At<uint32_t>(a[0])[k] = gRng();
            return a[0];
        });
        M(mEntryBase0 + i).Set(13, "", 0, [](Obj *, uint32_t *) { return P(Pick(kNames)); });
    }

    Obj &materials = M(mMaterialManager);
    materials.Set(19, "x", 0, [](Obj *, uint32_t *a) { return LogText(a[0]), Draw(12); });
    materials.Set(20, "d");
    materials.Set(21, "d");
    materials.Set(33, "xd", 0, [](Obj *, uint32_t *a) {
        *At<nGZSceneGraph::MaterialInfo>(a[0]) = {kNames[a[1] % kNameCount], &M(mMaterial0 + a[1] % kMaterialDefs), nullptr, 1, 2};
        return a[0];
    });
    for (unsigned i = 0; i < kMaterialDefs; ++i) {
        M(mMaterial0 + i).Set(25, "", 0, [](Obj *, uint32_t *) { return Draw(5); });
        M(mMaterial0 + i).Set(26, "d", 0, [](Obj *, uint32_t *) { return P(Pick(kNames)); });
    }

    M(mUi).Set(4, "", 0, [](Obj *, uint32_t *) { return gWorld.noThumbnails ? 0u : P(&M(mThumbnails)); });
    M(mThumbnails).Set(38, "pdddddx", 0, [](Obj *, uint32_t *a) { return Answer(a[6], M(mPicture), 4); });
    M(mCustomContent).Set(28, "px", 0, [](Obj *, uint32_t *a) { return LogString(a[1]), Bool(); });

    M(mPool).Set(5, "xx", 0, [](Obj *, uint32_t *a) { // the second a bool
        LogText(a[0]);
        Ev(a[1] & 0xff);
        return 0x1000 + uint32_t(std::strlen(At<const char>(a[0])));
    });
    M(mPool).Set(6, "d");
    M(mPool).Set(7, "d");

    for (unsigned i = 0; i < kSelectors; ++i) {
        M(mSelector0 + i).Set(28, "", 0x9a000000 + i);
        M(mSelector0 + i).Set(67, "", 0, [](Obj *, uint32_t *) { return Draw(6) ? P(&M(mFileRef)) : 0u; });
    }
    M(mFileRef).Set(11, "", 0, [](Obj *, uint32_t *) { return Draw(6) ? 0x7f000000 + Draw(5) : 0u; });

    for (unsigned slot : {4u, 5u, 9u}) M(mWriter).Set(slot, "x", 0, [](Obj *, uint32_t *a) { return LogText(a[0]), Bool(); });
}

inline void BuildAnimations(std::mt19937 &rng)
{
    for (unsigned i = 0; i < kAnimations; ++i) {
        gAnimations[i].Reset(i);
        gAnimations[i].slots[17] = reinterpret_cast<void *>(&AnimationKeys);
        gAnimations[i].keyList = int(rng() % (kKeyLists + 1)) - 1;
    }
    for (unsigned i = 0; i < kScenes; ++i) {
        BasedFake &scene = gScenes[i];
        scene.Reset(kAnimations + i);
        scene.slots[6] = reinterpret_cast<void *>(&SceneTakes);
        scene.slots[7] = reinterpret_cast<void *>(&SceneName);
        scene.slots[15] = reinterpret_cast<void *>(&SceneList);
        scene.slots[16] = reinterpret_cast<void *>(&SceneCount);
        scene.takes = rng() % 4;
        scene.name = kNames[rng() % kNameCount];
        scene.lists.clear();
        for (uint32_t n = rng() % 4; n; --n) scene.lists.push_back(rng() % 6 ? kLists[rng() % 8] : nullptr);
    }
    for (unsigned i = 0; i < kKeyLists; ++i) {
        M(mKeyList0 + i).Set(13, "", rng() % 5);
        M(mKeyList0 + i).Set(7, "d", 0, [](Obj *, uint32_t *) { return Draw(6) ? P(&M(mEventKey0 + Draw(kEventKeys))) : 0u; });
    }
    for (unsigned i = 0; i < kEventKeys; ++i) {
        constexpr uint32_t kKinds[] = {8, 0x3f6, 8, 0x3f6, 9};
        M(mEventKey0 + i).Set(12, "", kKinds[i]);
        M(mEventKey0 + i).Set(14, "xx", 0, [](Obj *, uint32_t *a) {
            LogText(a[0]);
            LogString(a[1]);
            return WriteText(a[1], Pick(kNames)), 0u;
        });
    }
}

inline void BuildWorld(uint32_t seed)
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = 0;
    std::mt19937 rng(seed * 7919 + 3);
    gRng.seed(seed * 1000 + 17);
    for (unsigned i = 0; i < kFakes; ++i) {
        gMore[i].Reset(300 + i);
        svcfx::AddRange(&gMore[i], sizeof(Obj), 0x60000000u + (i << 16));
    }
    gWorld.segments = rng() % (kSegments + 1);
    gWorld.entries = rng() % 6;
    gWorld.noUi = rng() % 6 == 0;
    gWorld.noThumbnails = rng() % 6 == 0;
    gWorld.noCustomContent = rng() % 6 == 0;
    gWorld.badMarkers = rng() % 3 == 0;
    BuildServices();
    BuildPackages();
    BuildScene(rng);
    BuildAnimations(rng);
    for (unsigned i = 0; i < kAnimations; ++i) svcfx::AddRange(&gAnimations[i], sizeof(BasedFake), 0x71000000u + (i << 16));
    for (unsigned i = 0; i < kScenes; ++i) svcfx::AddRange(&gScenes[i], sizeof(BasedFake), 0x72000000u + (i << 16));
}

// ---- a collector per case ----

inline void DumpText(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    for (char c : text.mString) b.push_back(uint8_t(c));
}
inline void DumpNames(Blob &b, const NameSet &names)
{
    b.push_back(uint32_t(names.size()));
    for (const cRZString &name : names) DumpText(b, name);
}
template <class Refs> void DumpRefs(Blob &b, const Refs &refs)
{
    b.push_back(uint32_t(refs.size()));
    for (const auto &ref : refs) b.push_back(svcfx::Norm(P(ref.Get())));
}
inline void DumpObject(Blob &b, const CollectedObject &object)
{
    b.push_back(object.mGroup);
    b.push_back(uint32_t(object.mNameGroup));
    b.push_back(svcfx::Norm(P(object.mSelector.Get())));
}

constexpr NameSet Collector::*kNameSets[] = {
    &Collector::mPackages, &Collector::mSourceDirectories, &Collector::mDesignModeDirectories, &Collector::mLightingDirectories,
    &Collector::mFoundLightingDirectories, &Collector::mAudioDirectories, &Collector::mFoundAudioDirectories,
    &Collector::mModelNames, &Collector::mMaterialNames, &Collector::mTextureNames, &Collector::mAnimationNames,
    &Collector::mEffectNames, &Collector::mSoundNames, &Collector::mListedSoundNames, &Collector::mSceneNames,
    &Collector::mEffectFiles, &Collector::mAudioFiles, &Collector::mEffectMaterials, &Collector::mEffectTextures,
};

inline void DumpCollector(Blob &b, const Collector &c)
{
    for (NameSet Collector::*set : kNameSets) DumpNames(b, c.*set);
    DumpRefs(b, c.mModels);
    DumpRefs(b, c.mAttachedModels);
    DumpRefs(b, c.mShapes);
    DumpRefs(b, c.mLights);
    DumpRefs(b, c.mMaterialEntries);
    DumpRefs(b, c.mAnimations);
    DumpRefs(b, c.mScenes);
    b.push_back(uint32_t(c.mAnimations.capacity()));
    b.push_back(uint32_t(c.mScenes.capacity()));
    b.push_back(uint32_t(c.mObjects.capacity()));
    b.push_back(uint32_t(c.mIdentifiers.size()));
    for (const auto &entry : c.mIdentifiers) {
        b.push_back(entry.first.cell.mValue);
        b.push_back(entry.second.cell.mValue);
    }
    DumpText(b, c.mPictureName);
    b.push_back(c.mUpdateRequested);
    b.push_back(c.mUpdating);
    b.push_back(uint32_t(c.mObjects.size()));
    for (const CollectedObject &object : c.mObjects) DumpObject(b, object);
}

inline CollectedObject MakeObject(std::mt19937 &rng, bool withSelector)
{
    CollectedObject object;
    object.mGroup = 0x7f000000 + rng() % 5;
    object.mNameGroup = rng() % 5 ? int32_t(0x7f001000 + rng() % 5) : -1;
    if (withSelector) object.mSelector.Assign(As<cITSObjectSelector>(M(mSelector0 + rng() % kSelectors)));
    return object;
}

// Names, references and services in every member, as many as the case draws.
inline void Populate(Collector &c, std::mt19937 &rng)
{
    const auto some = [&rng](unsigned count) { return unsigned(rng() % count); };
    for (NameSet Collector::*set : kNameSets)
        for (unsigned n = some(4); n; --n) (c.*set).insert(cRZString(kNames[some(kNameCount)]));
    for (unsigned n = some(3); n; --n) {
        c.mModels.insert(cRZAutoRefCount<nGZSceneGraph::cIResourceNode>(As<nGZSceneGraph::cIResourceNode>(M(mResourceNode0 + some(3)))));
        c.mAttachedModels.insert(
            cRZAutoRefCount<nGZSceneGraph::cIResourceNode>(As<nGZSceneGraph::cIResourceNode>(M(mResourceNode0 + some(3)))));
    }
    for (unsigned n = some(4); n; --n) {
        c.mShapes.insert(cRZAutoRefCount<nGZSceneGraph::cIShape>(As<nGZSceneGraph::cIShape>(M(mShape0 + some(kShapes)))));
        c.mLights.insert(cRZAutoRefCount<nGZSceneGraph::cILight>(As<nGZSceneGraph::cILight>(M(mLight0 + some(kLights)))));
        c.mMaterialEntries.insert(cRZAutoRefCount<cITSModelMaterialEntry>(As<cITSModelMaterialEntry>(M(mEntry0 + some(kEntries)))));
        c.mIdentifiers.emplace(nGZSceneGraph::OwnedCell(0x2000 + some(5)), nGZSceneGraph::OwnedCell(0x3000 + some(5)));
        c.mObjects.push_back(MakeObject(rng, some(4) != 0));
    }
    for (unsigned n = some(4); n; --n)
        c.mAnimations.push_back(cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource>(Animation(some(kAnimations))));
    for (unsigned n = some(3); n; --n) c.mScenes.push_back(cRZAutoRefCount<nGZSceneDBAnim::cICinematicScene>(Scene(some(kScenes))));
    c.mPictureName.mString = kNames[some(kNameCount)];
    c.mUpdateRequested = some(2) != 0;
    c.mUpdating = some(2) != 0;

    c.mObjectModule.Assign(As<cIEdithObjectModule>(M(mObjectModule)));
    c.mObjectDefinitions.Assign(As<cITSObjectFolder>(M(mDefinitionTable)));
    c.mPersist.Assign(As<cITSPersistSystem>(M(mPersist)));
    if (some(6)) c.mMaterialCatalog.Assign(As<cITSMaterialCatalog>(M(mCatalog)));
    c.mResources.Assign(As<cIGZPersistResourceManager>(M(mManager)));
    c.mMaterials.Assign(As<nGZSceneGraph::cIMaterialManager>(M(mMaterialManager)));
    c.mSceneSystem.Assign(As<nTSSG::cITSSGSystem>(M(mSceneSystem)));
    if (some(3)) c.mWatcher.Assign(As<cIGZPersistDirectoryWatcher>(M(mWatcher)));
}

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
inline void __cdecl GameDeleteArray(void *p) { ::operator delete(p); }
inline int __cdecl NoAtExit(void (*)()) { return 0; }
inline cRZFileName *__fastcall StandFileName(cRZFileName *self, void *, const cRZString *path)
{
    Ev(0x1c7ef4);
    LogString(P(path));
    self->ConstructEmpty();
    cRZFileName::SplitInto(path, &self->mDrive, &self->mDir, &self->mName, &self->mExt);
    return self;
}

struct Case {
    difftest::Context &ctx;
    Collector *collector;
    bool ours;
    Blob log;

    // The member at `rva`: the original, or the address its hook gets, called with the original's signature.
    template <class R, class... A> R Call(uint32_t rva, void *replacement, A... a)
    {
        using Fn = R(__thiscall *)(Collector *, A...);
        return (ours ? reinterpret_cast<Fn>(replacement) : ctx.Original<Fn>(rva))(collector, a...);
    }
    // The same for a member that answers a bool: its low byte, logged.
    template <class... A> bool Test(uint32_t rva, void *replacement, A... a)
    {
        const uint32_t answer = Call<uint32_t>(rva, replacement, a...) & 0xff;
        log.push_back(answer);
        return answer != 0;
    }
    // A __cdecl function.
    template <class R, class... A> R CallFree(uint32_t rva, void *replacement, A... a)
    {
        using Fn = R(__cdecl *)(A...);
        return (ours ? reinterpret_cast<Fn>(replacement) : ctx.Original<Fn>(rva))(a...);
    }
};

struct Fixture {
    static constexpr uint32_t kFrameworkCell = 0x10c9378, kMaterialManagerCell = 0x10f8fcc, kPoolCell = 0x10f9070;

    difftest::Context &ctx;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)}, gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteArray{0x6c4b50u, shape::CodeOf(&GameDeleteArray)};
    shape::CodePatch atExit{0x824cbeu, shape::CodeOf(&NoAtExit)}; // the image's CRT, whose exit table the harness never sets up
    shape::StandIn fileName{0x1c7ef4, const_cast<uint8_t *>(&cRZFileName_ConstructorPath), &StandFileName};

    explicit Fixture(difftest::Context &context) : ctx(context)
    {
        char flag[4];
        svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
        globals.Set(kFrameworkCell, &svcfx::F(0));
        globals.Set(kMaterialManagerCell, &M(mMaterialManager));
        globals.Set(kPoolCell, &M(mPool));
    }

    // Runs `body(case, rng)` on a collector of each side per seed; rng gives both the same case.
    template <class Body> void Run(const char *name, uint32_t seeds, Body body)
    {
        for (const uint32_t seed : fuzz::Seeds(seeds, 1)) {
            Blob logs[2];
            for (int side = 0; side < 2; ++side) {
                BuildWorld(seed);
                logs[side] = RunSide(seed, side == 1, body);
                svcfx::gRanges.clear();
            }
            if (svcfx::gTrace) TraceDifference(logs[0], logs[1]);
            if (!svcfx::Same(ctx, logs[0], logs[1], name, seed)) return;
        }
    }

private:
    // The words around the first difference, printable ones as characters too.
    static void TraceDifference(const Blob &original, const Blob &ours)
    {
        size_t at = 0;
        while (at < original.size() && at < ours.size() && original[at] == ours[at]) ++at;
        if (at == original.size() && at == ours.size()) return;
        for (const Blob *log : {&original, &ours}) {
            fprintf(stderr, "%s:", log == &original ? "original" : "ours");
            for (size_t i = at < 60 ? 0 : at - 60; i < at + 60 && i < log->size(); ++i) {
                const uint32_t word = (*log)[i];
                fprintf(stderr, word >= 0x20 && word < 0x7f ? "%s%x'%c'" : "%s%x", i == at ? " >>> " : " ", word, int(word));
            }
            fprintf(stderr, "\n");
        }
    }
    template <class Body> Blob RunSide(uint32_t seed, bool ours, Body &body)
    {
        std::mt19937 rng(seed * 31 + 5);
        void *const memory = ::operator new(sizeof(Collector));
        std::memset(memory, 0x5e, sizeof(Collector));
        if (ours) ::new (memory) Collector;
        else ctx.Original<void *(__thiscall *)(void *)>(0x37f430)(memory);
        svcfx::AddRange(memory, sizeof(Collector), 0x7d000000);
        Case c{ctx, static_cast<Collector *>(memory), ours, {}};
        DumpCollector(c.log, *c.collector); // what the constructor makes, read through our layout
        Populate(*c.collector, rng);
        svcfx::gEv.clear();
        body(c, rng);
        DumpCollector(c.log, *c.collector);

        difftest::AllocationCounter counter;
        if (ours) c.collector->Collector::~Collector();
        else ctx.Original<void(__thiscall *)(void *)>(0x37fcc0)(memory);
        counter.Stop();
        c.log.push_back(uint32_t(counter.Blocks()));
        ::operator delete(memory);

        c.log.insert(c.log.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        for (const Obj &fake : gMore) c.log.push_back(uint32_t(fake.refs));
        for (const BasedFake &fake : gAnimations) c.log.push_back(uint32_t(fake.base.refs));
        for (const BasedFake &fake : gScenes) c.log.push_back(uint32_t(fake.base.refs));
        return std::move(c.log);
    }
};

} // namespace oac_test
