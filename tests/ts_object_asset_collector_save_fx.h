#pragma once
// More of the world of ts_object_asset_collector_fx.h, for tests/ts_object_asset_collector_names.cpp and _save.cpp: scene graph
// resources and their private copies, string tables, the models' data lists, the effects parser, and the files the collector
// reads and writes.
//
// Stood in for on both sides (class Files), each logging its arguments and answering from the seed:
// - cRZFile::PathExists and PathDelete, cRZTextFile's Open and WriteLine and cRZFile::Close (no file is touched);
// - cRZIniFile's SetPath and ForEachKey: ForEachKey gives the callback names of its own;
// - DirectoryScan's SetPattern, which lists entries of its own, and EntryAt, which now and then has none (as the real one past
//   the end of its list); the scan itself, its paths and its destructor are the real ones;
// - cGZDBSegmentPackedFile's constructor: the block it is given becomes a recording package (PackageFake).
// The image keeps one cRZFileName for all its sound files (the static 0x10d9e00) and splits each path into it with Init
// 0x1c8bb8, where ours builds one a file: Init is stood in for as the base fixture does the constructor, with the same log.
#include "ts_object_asset_collector_fx.h"

#include "app/AppInit.h"
#include "gz/CommandParser.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZTextFile.h"
#include "sg/cGeometryNode.h"
#include "sg/cLightRefNode.h"

#include <iterator>

namespace oac_test {

constexpr unsigned kResources = 5, kGeometries = 3, kExtensions = 5;
enum : unsigned {
    xAppCommon = 0, xStrings, xImage, xCollection, xLightCopy, xShapeCopy, xGeometryCopy, xCopyResource, xMesh, xMeshCopy,
    xResource0, xGeometry0 = xResource0 + kResources, xTree0 = xGeometry0 + kGeometries,
    xExtension0 = xTree0 + kResourceNodes, kExtras = xExtension0 + kExtensions,
};
inline Obj gExtras[kExtras];
inline Obj &X(unsigned i) { return gExtras[i]; }

inline const char *const kResourceNames[] = {"lamp", "lamp_cres", "lamp_txtr", "lamp_cine", "Lamp_CRES", "nomodel", "NoModel",
                                             "##0x7f001234!lamp", "##0x7f001234!lamp_txtr", "#0x7f000005!a_long_resource_name", "_cres", ""};
constexpr uint32_t kResourceNameCount = 12;
inline const char *const kDirectories[] = {"C:\\Pack\\", "C:\\A long directory name\\", ""};
inline const char *const kSoundFiles[] = {"horn.xa", "horn.XML", "a_long_sound_file_name.bin", "list.hls", "plain", "Horn.mp3", ".xml"};

// ---- objects with virtual bases ----

// A model's cIDataListExtension: its counted base is a virtual one.
struct DataListFake {
    void **table;
    const int32_t *bases;
    void *slots[27];
    int32_t offsets[2];
    Obj base;
    unsigned id;
    const char *listName;
    const char *itemName;
    uint32_t count;
};
inline DataListFake gDataLists[kExtensions];

// The effects parser: its own table, then the counted base and the parser's base.
struct ParserFake {
    void **table;
    const int32_t *bases;
    void *slots[7];
    int32_t offsets[3];
    Obj unknown, parser;
};
inline ParserFake gParser;

inline const char *__fastcall DataListName(DataListFake *self, void *) { return Ev(0xd1000000 | self->id), self->listName; }
inline const char *__fastcall DataListItem(DataListFake *self, void *, int32_t index)
{
    return Ev(0xd1010000 | self->id), Ev(uint32_t(index)), self->itemName;
}
inline uint32_t __fastcall DataListCount(DataListFake *self, void *) { return Ev(0xd1020000 | self->id), self->count; }
template <uint32_t Slot> void __fastcall ParserTakes(ParserFake *, void *, uint32_t object)
{
    Ev(0xd2000000 | Slot);
    Ev(svcfx::Norm(object));
}
inline void __fastcall NotCalled() { Ev(0xbad0bad0); }

// ---- the package the effects are compiled to ----

struct PackageFake {
    void **primary, **segment; // the two faces' tables
    int32_t refs;
};
inline bool gOpenFails;
inline void *gPackageTable[60], *gPackageSegmentTable[36];

inline uint32_t __fastcall PackageAddRef(PackageFake *self, void *) { return Ev(0xe0000001), uint32_t(++self->refs); }
inline uint32_t __fastcall PackageRelease(PackageFake *self, void *)
{
    Ev(0xe0000002);
    const uint32_t left = uint32_t(--self->refs);
    if (!left) ::operator delete(static_cast<void *>(self));
    return left;
}
template <uint32_t Code> uint32_t __fastcall PackageCall(void *, void *) { return Ev(0xe0000000 | Code), Bool(); }
inline uint32_t __fastcall PackageSetPath(PackageFake *, void *, const cRZString *path)
{
    return Ev(0xe0000009), LogString(P(path)), Bool();
}
inline uint32_t __fastcall SegmentOpen(void *, void *, uint32_t read, uint32_t write)
{
    Ev(0xe0000105);
    Ev(read & 0xff);
    Ev(write & 0xff);
    return fuzz::DirtyBool(!gOpenFails);
}
inline void *__fastcall StandPackage(PackageFake *self, void *)
{
    Ev(0x9a6ed0);
    std::memset(static_cast<void *>(self), 0x5e, sizeof(cGZDBSegmentPackedFile));
    svcfx::AddRange(self, sizeof(cGZDBSegmentPackedFile), 0x7b000000);
    for (void *&slot : gPackageTable) slot = reinterpret_cast<void *>(&NotCalled);
    for (void *&slot : gPackageSegmentTable) slot = reinterpret_cast<void *>(&NotCalled);
    gPackageTable[1] = reinterpret_cast<void *>(&PackageAddRef);
    gPackageTable[2] = reinterpret_cast<void *>(&PackageRelease);
    gPackageTable[4] = reinterpret_cast<void *>(&PackageCall<4>);
    gPackageTable[5] = reinterpret_cast<void *>(&PackageCall<5>);
    gPackageTable[9] = reinterpret_cast<void *>(&PackageSetPath);
    gPackageSegmentTable[5] = reinterpret_cast<void *>(&SegmentOpen);
    gPackageSegmentTable[9] = reinterpret_cast<void *>(&PackageCall<0x109>);
    self->primary = gPackageTable;
    self->segment = gPackageSegmentTable;
    self->refs = 0;
    return self;
}

// ---- files ----

inline uint32_t gFilesExist; // of ten paths, how many exist
inline bool gScriptFails;

inline uint32_t __cdecl StandPathExists(const cIGZString *path)
{
    Ev(0x1c1242);
    LogString(P(path));
    return fuzz::DirtyBool(Draw(10) < gFilesExist);
}
inline uint32_t __cdecl StandPathDelete(const cIGZString *path)
{
    Ev(0x1c2e25);
    LogString(P(path));
    return Bool();
}
inline uint32_t __fastcall StandOpen(cRZTextFile *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    for (uint32_t word : {0x1c401au, access, creation, sharing}) Ev(word);
    LogChars(self->GetPathCStr());
    return fuzz::DirtyBool(!gScriptFails);
}
inline uint32_t __fastcall StandWriteLine(cRZTextFile *, void *, const char *text, uint32_t length)
{
    Ev(0x1c4347);
    Ev(length);
    LogChars(text);
    return Bool();
}
inline uint32_t __fastcall StandClose(cRZFile *, void *) { return Ev(0x1c0faa), Bool(); }

inline void __fastcall StandIniSetPath(cRZIniFile *, void *, const cIGZString *path)
{
    Ev(0x9c6b06);
    LogString(P(path));
}
inline uint32_t __fastcall StandForEachKey(cRZIniFile *, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context)
{
    Ev(0x9c5ef2);
    LogString(P(section));
    Ev(svcfx::Norm(P(context))); // which of the collector's lists
    for (uint32_t n = Draw(4); n; --n) {
        const cRZString key(Pick(kSoundFiles)), value("a value");
        callback(&key, &value, context);
    }
    return Bool();
}

inline void __fastcall StandSetPattern(DirectoryScan *self, void *, const cRZString *pattern, uint32_t scanNow)
{
    Ev(0x1c63d4);
    LogString(P(&self->mDirectory));
    LogString(P(pattern));
    Ev(scanNow & 0xff);
    for (uint32_t n = Draw(4); n; --n) {
        dscan::Entry entry(self);
        entry.mName.mString = Pick(kSoundFiles);
        self->mEntries.push_back(entry);
        ++self->mCount;
    }
}
inline dscan::Entry *__fastcall StandEntryAt(DirectoryScan *self, void *, uint32_t index)
{
    Ev(0x1c5047);
    Ev(index);
    if (Draw(6) == 0) return nullptr;
    return &*std::next(self->mEntries.begin(), index);
}
inline uint32_t __fastcall StandInit(cRZFileName *self, void *, const cRZString *path)
{
    self->Destruct();
    StandFileName(self, nullptr, path);
    return 1;
}

struct Files {
    difftest::Context &ctx;
    shape::StandIn exists{0x1c1242, static_cast<bool(__cdecl *)(const cIGZString &)>(&cRZFile::PathExists), &StandPathExists};
    shape::StandIn remove{0x1c2e25, &PathDelete, &StandPathDelete};
    shape::StandIn open{0x1c401a, shape::OurVirtualBody<cRZTextFile>(&cRZTextFile::Open), &StandOpen};
    shape::StandIn writeLine{0x1c4347, &cRZTextFile::WriteLine, &StandWriteLine};
    shape::StandIn close{0x1c0faa, shape::OurVirtualBody<cRZFile>(&cRZFile::Close), &StandClose};
    shape::StandIn iniPath{0x9c6b06, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::SetPath), &StandIniSetPath};
    shape::StandIn iniKeys{0x9c5ef2, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &StandForEachKey};
    shape::StandIn pattern{0x1c63d4, &DirectoryScan::SetPattern, &StandSetPattern};
    shape::StandIn entryAt{0x1c5047, &DirectoryScan::EntryAt, &StandEntryAt};
    shape::StandIn package{0x9a6ed0, const_cast<uint8_t *>(&cGZDBSegmentPackedFile_Constructor), &StandPackage};
    shape::CodePatch init{0x1c8bb8u, shape::CodeOf(&StandInit)}; // the image's alone: ours never calls it here
    cRZFileName *const soundFile = GameAddress<cRZFileName>(0x10d9e00); // built by a static initialiser (0x139790) in the game

    explicit Files(difftest::Context &context) : ctx(context) { ctx.Original<void *(__thiscall *)(void *)>(0x1c7f30)(soundFile); }
    ~Files()
    {
        ctx.Original<void(__thiscall *)(void *)>(0x1c0eb2)(soundFile);
        std::memset(static_cast<void *>(soundFile), 0, sizeof(cRZFileName));
    }
};

// ---- handlers ----

inline uint32_t AnswerBased(uint32_t out, void *object, Obj &base, uint32_t inverseOdds)
{
    const uint32_t answer = Bool(inverseOdds);
    if (!(answer & 1) && Draw(3)) return answer;
    Ev(*At<uint32_t>(out) != 0);
    ++base.refs;
    *At<void *>(out) = object;
    return answer;
}
inline uint32_t LoadResource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    switch (a[1]) {
    case nGZSceneGraph::cICompositionTreeNode::kIid: return Answer(a[2], X(xTree0 + Draw(kResourceNodes)));
    case nGZSceneGraph::cIResourceNode::kIid: return Answer(a[2], M(mResourceNode0 + Draw(kResourceNodes)), 3);
    case 0xfc49f6ee: return Answer(a[2], X(xImage), 4); // cIImageData
    case nGZSceneDBAnim::cCinematicScene::kIid: {
        BasedFake &scene = gScenes[Draw(kScenes)];
        return AnswerBased(a[2], &scene, scene.base, 4);
    }
    }
    return Ev(0xbad), 0;
}
// A private copy: always there (the original does not look at the answer).
inline uint32_t LoadPrivate(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    switch (a[1]) {
    case nGZSceneGraph::cILight::kIid: return Fill(a[2], X(xLightCopy)), Bool();
    case nGZSceneGraph::cIShape::kIid: return Fill(a[2], X(xShapeCopy)), Bool();
    case nGZSceneGraph::cIGeometryNode::kIid: return Fill(a[2], X(xGeometryCopy)), Bool();
    }
    return Answer(a[2], M(mResource0 + Draw(kDefinitions)), 4); // cIGZPersistResource
}
inline uint32_t GetEffectsObject(Obj *self, uint32_t *a)
{
    if (a[0] == 0xa956ad14 && a[1] == 0x6956babc) {
        Ev(*At<uint32_t>(a[2]) != 0);
        ++gParser.unknown.refs;
        *At<void *>(a[2]) = &gParser;
        return Bool();
    }
    if (a[0] == 0xedfa5b9e && a[1] == 0xc97cf5ce) return Fill(a[2], X(xCollection)), Bool();
    return GetClassObject(self, a);
}
inline uint32_t RunScript(Obj *, uint32_t *a)
{
    LogText(a[0]);
    if (Draw(4) == 0) throw nGZCommandParser::cError("a mistake in the script");
    return Bool();
}
inline uint32_t QueryResource(Obj *, uint32_t *a) // of a light's, shape's or geometry's copy
{
    if (a[0] != nGZSceneGraph::cISGResource::kIid) return Ev(0xbad), 0;
    return Fill(a[1], X(xCopyResource)), Bool();
}

inline void BuildResource(Obj &resource)
{
    resource.Set(10, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    resource.Set(12, "xp", 0, [](Obj *, uint32_t *a) { return LogText(a[0]), Bool(); });
    resource.Set(16, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0u; }); // a bool
    resource.Set(17, "", 0, [](Obj *self, uint32_t *) { return self->value[0]; });
    resource.Set(20, "", 0, [](Obj *, uint32_t *) { return Draw(4) ? P(&M(mSegment0 + Draw(kSegments))) : 0u; });
    resource.Set(22, "x", 0, [](Obj *self, uint32_t *a) {
        for (uint32_t i = 0; i < 4; ++i) At<uint32_t>(a[0])[i] = self->id * 16 + i;
        return a[0];
    });
    resource.value[0] = P(Pick(kResourceNames));
}

inline void BuildFiles()
{
    gFilesExist = Draw(4) ? Draw(10) : 0;
    gScriptFails = Draw(6) == 0;
    gOpenFails = Draw(6) == 0;
    X(xAppCommon).Set(4, "dxddd", 0, [](Obj *, uint32_t *a) { return LogString(a[1]), WriteText(a[1], Pick(kDirectories)), Bool(); });

    Obj &file = M(mTargetFile);
    file.Set(21, "xx", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), LogString(a[1]), Bool(); });
    file.Set(34, "xpdd", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    file.Set(36, "", 0, [](Obj *, uint32_t *) { return Bool(); });

    Obj &segment = M(mTargetDb);
    segment.Set(0, "dx", 0, [](Obj *, uint32_t *a) {
        return a[0] == cIGZDBSegmentPackedFile::kIid ? Answer(a[1], M(mTargetFile), 6) : (Ev(0xbad), 0u);
    });
    segment.Set(10, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    segment.Set(19, "xd", 0, &GetKeys);
    segment.Set(21, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Draw(40); });
    segment.Set(26, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Bool(); });
    segment.Set(27, "xxx", 0, [](Obj *, uint32_t *a) { // now and then fewer bytes than announced
        LogKey(a[0]);
        uint32_t &size = *At<uint32_t>(a[2]);
        Ev(size);
        for (uint32_t k = 0; k < size; ++k) Ev(At<uint8_t>(a[1])[k]), At<uint8_t>(a[1])[k] = uint8_t(gRng());
        if (size && Draw(5) == 0) --size;
        return Bool();
    });
    segment.Set(28, "xxd", 0, [](Obj *, uint32_t *a) {
        LogKey(a[0]);
        for (uint32_t k = 0; k < a[2]; ++k) Ev(At<const uint8_t>(a[1])[k]);
        return Bool();
    });
}

inline void BuildParser()
{
    gParser.table = gParser.slots;
    gParser.bases = gParser.offsets;
    for (void *&slot : gParser.slots) slot = reinterpret_cast<void *>(&NotCalled);
    gParser.slots[1] = reinterpret_cast<void *>(&ParserTakes<1>);
    gParser.slots[2] = reinterpret_cast<void *>(&ParserTakes<2>);
    gParser.slots[3] = reinterpret_cast<void *>(&ParserTakes<3>);
    gParser.offsets[0] = -4;
    gParser.offsets[1] = int32_t(P(&gParser.unknown) - P(&gParser.bases));
    gParser.offsets[2] = int32_t(P(&gParser.parser) - P(&gParser.bases));
    gParser.unknown.Reset(720);
    gParser.parser.Reset(721);
    gParser.parser.Set(0, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), Bool(); }); // a bool
    gParser.parser.Set(1, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    gParser.parser.Set(12, "xd", 0, &RunScript);
}

inline void BuildModels()
{
    for (unsigned i = 0; i < kResourceNodes; ++i) {
        M(mResourceNode0 + i).Set(0, "dx", 0, [](Obj *self, uint32_t *a) {
            switch (a[0]) {
            case nGZSceneGraph::cICompositionTreeNode::kIid: return Answer(a[1], X(xTree0 + IndexOf(self, mResourceNode0)), 8);
            case nGZSceneGraph::cISGResource::kIid: return Answer(a[1], X(xResource0 + Draw(kResources)), 6);
            case nGZSceneGraph::cILightRefNode::kIid: return Draw(2) ? (Fill(a[1], M(mLightNode0 + Draw(kRefNodes))), 0xab01u) : 0xab00u;
            case nGZSceneGraph::cIShapeRefNode::kIid: return Draw(2) ? (Fill(a[1], M(mShapeNode0 + Draw(kRefNodes))), 0xab01u) : 0xab00u;
            }
            return Ev(0xbad), 0u;
        });
        M(mResourceNode0 + i).Set(42, "x", 0, [](Obj *self, uint32_t *a) { // the children: a tail of the tree's first ones
            Obj **range = At<Obj *>(a[0]);
            range[0] = Draw(4) ? &M(mNode0 + IndexOf(self, mResourceNode0)) : nullptr;
            range[1] = nullptr; // where the range began: not read
            range[2] = nullptr;
            return a[0];
        });
        X(xTree0 + i).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Answer(a[1], M(mResourceNode0 + Draw(kResourceNodes)), 3); });
        X(xTree0 + i).Set(21, "", 0, [](Obj *, uint32_t *) { return Draw(8) ? P(&X(xExtension0 + Draw(kExtensions))) : 0u; });
    }
    for (unsigned i = 0; i < kExtensions; ++i) {
        Obj &extension = X(xExtension0 + i);
        extension.Set(0, "dx", 0, [](Obj *self, uint32_t *a) {
            if (a[0] != 0x6a836d51) return Ev(0xbad), 0u; // cIDataListExtension
            DataListFake &list = gDataLists[self - &X(xExtension0)];
            return AnswerBased(a[1], &list, list.base, 6);
        });
        extension.Set(20, "", 0, [](Obj *, uint32_t *) { return Draw(3) ? P(&X(xExtension0 + Draw(kExtensions))) : 0u; });

        DataListFake &list = gDataLists[i];
        list.table = list.slots;
        list.bases = list.offsets;
        for (void *&slot : list.slots) slot = reinterpret_cast<void *>(&NotCalled);
        list.slots[12] = reinterpret_cast<void *>(&DataListName);
        list.slots[22] = reinterpret_cast<void *>(&DataListItem);
        list.slots[26] = reinterpret_cast<void *>(&DataListCount);
        list.offsets[0] = -4;
        list.offsets[1] = int32_t(P(&list.base) - P(&list.bases));
        list.base.Reset(730 + i);
        list.id = i;
        constexpr const char *kListNames[] = {"thumbnailExtension", "ThumbnailExtension", "thumbnail", "thumbnailExtensions", nullptr, ""};
        list.listName = Draw(3) ? kListNames[0] : kListNames[Draw(6)];
        list.itemName = Draw(8) ? Pick(kResourceNames) : nullptr;
        list.count = Draw(8) ? 1 + Draw(3) : 0;
    }
}

inline uint32_t AnyResource(Obj *, uint32_t *) { return P(&X(xResource0 + Draw(kResources))); }

inline void BuildSceneResources()
{
    for (unsigned i = 0; i < kResources; ++i) BuildResource(X(xResource0 + i));
    BuildResource(X(xCopyResource));
    for (unsigned i = 0; i < kLights; ++i) M(mLight0 + i).Set(33, "", 0, &AnyResource);
    for (unsigned i = 0; i < kShapes; ++i) {
        Obj &shape = M(mShape0 + i);
        shape.Set(33, "", 0, &AnyResource);
        shape.Set(48, "d", 0, [](Obj *, uint32_t *) { return Draw(5) ? P(&X(xGeometry0 + Draw(kGeometries))) : 0u; });
        shape.Set(56, "x", 0, [](Obj *, uint32_t *a) {
            auto &lods = *At<nGZSceneGraph::ShapeLodVector>(a[0]);
            Ev(uint32_t(lods.size()));
            for (uint32_t n = Draw(4); n; --n) lods.push_back(int32_t(Draw(100)));
            return Bool();
        });
    }
    X(xImage).Set(5, "", 0, &AnyResource);
    X(xLightCopy).Set(0, "dx", 0, &QueryResource);
    X(xShapeCopy).Set(0, "dx", 0, &QueryResource);
    X(xGeometryCopy).Set(0, "dx", 0, &QueryResource);
    X(xGeometryCopy).Set(38, "p");
    for (unsigned i = 0; i < kGeometries; ++i) {
        X(xGeometry0 + i).Set(0, "dx", 0, [](Obj *, uint32_t *a) {
            if (a[0] != nGZSceneGraph::cISGResource::kIid) return Ev(0xbad), 0u;
            return Fill(a[1], X(xResource0 + Draw(kResources))), Bool();
        });
        X(xGeometry0 + i).Set(39, "x", 0, [](Obj *, uint32_t *a) { return Fill(a[0], X(xMesh)), Bool(); });
    }
    X(xMesh).Set(56, "dx", 0, [](Obj *, uint32_t *a) { return Fill(a[1], X(xMeshCopy)), Bool(); });
    for (BasedFake &animation : gAnimations) BuildResource(animation.base); // resources themselves
    for (BasedFake &scene : gScenes) BuildResource(scene.base);
    for (unsigned i = 0; i < kMaterialDefs; ++i)
        M(mMaterial0 + i).Set(8, "", 0, [](Obj *, uint32_t *) { return Draw(5) ? P(&X(xResource0 + Draw(kResources))) : 0u; });
}

inline void *__fastcall AnimationTarget(BasedFake *self, void *, uint32_t kind, int32_t start)
{
    Ev(0xa0230000 | self->id);
    Ev(kind);
    Ev(uint32_t(start));
    return Draw(2) ? static_cast<void *>(self) : nullptr;
}
inline void BuildNamed()
{
    M(mManager).Set(3, "xdxdd", 0, &LoadResource);
    M(mManager).Set(5, "xdxdd", 0, &LoadPrivate);
    M(mManager).Set(10, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Bool(); });
    M(mManager).Set(27, "p", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mPersist).Set(45, "p", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mPersist).Set(5, "xdxdd", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Answer(a[2], X(xStrings), 5); });
    X(xStrings).Set(5, "d", 0, [](Obj *, uint32_t *) { return Draw(12) ? Draw(5) : 0xffffffff; });
    X(xStrings).Set(7, "xdd", 0, [](Obj *, uint32_t *a) {
        LogString(a[0]);
        if (Draw(4)) WriteText(a[0], Pick(kNames));
        return Bool();
    });
    M(mSceneSystem).Set(26, "xxx", 0, [](Obj *, uint32_t *a) {
        LogText(a[0]);
        Ev(a[2] & 0xff); // a bool
        BasedFake &animation = gAnimations[Draw(kAnimations)];
        return AnswerBased(a[1], &animation, animation.base, 3);
    });
    for (BasedFake &animation : gAnimations) animation.slots[23] = reinterpret_cast<void *>(&AnimationTarget);
    svcfx::F(0).Set(3, "ddx", 0, &GetEffectsObject);
    svcfx::F(0).Set(7, "x", 0, [](Obj *, uint32_t *a) { return *At<uint32_t>(a[0]) = Draw(2) ? uint32_t(gRng()) : Draw(100), Bool(); });
}

// The number of calls of `slot` of `fake` so far.
inline uint32_t CallsOf(const Obj &fake, uint32_t slot)
{
    uint32_t calls = 0;
    for (size_t i = 0; i + 2 < svcfx::gEv.size(); ++i)
        calls += svcfx::gEv[i] == svcfx::evCall && svcfx::gEv[i + 1] == fake.id && svcfx::gEv[i + 2] == slot;
    return calls;
}

// The fixture with all of that: Run's body gets a collector whose names are also those of kResourceNames.
struct SaveFixture {
    static constexpr uint32_t kAppCommonCell = 0x10cc040;

    Fixture base;
    Files files;

    explicit SaveFixture(difftest::Context &context) : base(context), files(context) { base.globals.Set(kAppCommonCell, &X(xAppCommon)); }

    template <class Body> void Run(const char *name, uint32_t seeds, Body body)
    {
        base.Run(name, seeds, [&](Case &c, std::mt19937 &rng) {
            for (unsigned i = 0; i < kExtras; ++i) {
                gExtras[i].Reset(500 + i);
                svcfx::AddRange(&gExtras[i], sizeof(Obj), 0x64000000u + (i << 16));
            }
            BuildFiles();
            BuildParser();
            BuildModels();
            BuildSceneResources();
            BuildNamed();
            for (NameSet Collector::*set : {&Collector::mModelNames, &Collector::mSceneNames, &Collector::mTextureNames})
                for (uint32_t n = rng() % 4; n; --n) (c.collector->*set).insert(cRZString(kResourceNames[rng() % kResourceNameCount]));
            for (NameSet Collector::*set : {&Collector::mFoundAudioDirectories, &Collector::mFoundLightingDirectories})
                for (uint32_t n = rng() % 3; n; --n) (c.collector->*set).insert(cRZString(kDirectories[rng() % 3]));

            body(c, rng);
            for (const Obj &fake : gExtras) c.log.push_back(uint32_t(fake.refs));
            for (const DataListFake &fake : gDataLists) c.log.push_back(uint32_t(fake.base.refs));
            c.log.push_back(uint32_t(gParser.unknown.refs));
        });
    }
};

} // namespace oac_test
