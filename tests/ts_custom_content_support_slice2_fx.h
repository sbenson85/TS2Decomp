#pragma once
// Fixture of tests/ts_custom_content_support_slice2.cpp: a Sim's outfit with its fragments, parts, shapes and materials, and
// the archives, on top of the services and packages of tests/ts_custom_content_support_slice1_fx.h.
//
// Resources are found by their key's instance (fakes answer LoadResource's identifiers one by one), packages by the key's
// words, so both sides meet the same world while they make the same calls. Stood in for on both sides, besides that
// fixture's: cTSString's constructor from a string table (0x1d0e90), ShapeRefOfNodeOrSubtree (0xaeba70) and the directory
// search of DirectoryScan (SetPattern 0x1c63d4, ListFiles 0x1c5bbd).
#include "ts_custom_content_support_slice1_fx.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "misc/UtilitiesE.h"
#include "rz/DirectoryScan.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSPersistResKeyList.h"
#include "ts/cTSString.h"

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <list>

namespace ccs2_test {

using namespace ccs1_test;
using Key = cGZPersistResourceKey;

constexpr unsigned kParts = 4, kShapes = 3, kOverrides = 3;
enum : unsigned {
    sOutfit = 0, sFragment0, sPart0 = sFragment0 + kParts, sSkin0 = sPart0 + kParts, sTexture0 = sSkin0 + kParts,
    sMesh0 = sTexture0 + kParts, sFragmentList = sMesh0 + kParts, sNode, sShapeRef, sShape0,
    sGeometry = sShape0 + kShapes, sBegin, sCursor, sEnd, sSceneGraph, sMaterials, sDefinition, sResource0,
    sOverride0 = sResource0 + kShapes + 1, sWriter = sOverride0 + kOverrides, sReader, kSimObjects,
};
inline Obj gSimObjects[kSimObjects];
inline Obj &S(unsigned i) { return gSimObjects[i]; }

inline const char *const kPackagePaths[] = {"C:\\Downloads\\a.package", "c:\\downloads\\A.Package", "C:\\Downloads\\skins.package",
                                            "C:\\Game\\SKINS.Package", "D:\\Some Directory\\a long package name.package",
                                            "C:\\Downloads\\b.package", "skins.package"};
inline const char *const kTexts[] = {"", "a shirt", "a description over fifteen characters"};
inline const char *const kSubsets[] = {"body", "hair", "top_alpha", "a subset name over fifteen characters"};

// Keys that differ in one word at most from the first, the zero key.
inline Key NearZeroKey(uint32_t which)
{
    Key key{};
    if (which == 1) key.type = 1;
    if (which == 2) key.group = 1;
    if (which == 3) key.instance = 1;
    if (which == 4) key.resource = 1;
    return key;
}

// What the fakes answer for one case. Drawn before the call, the same for both sides.
struct Sim {
    Key outfitKey{}, outfitCreator{};
    Key creators[kParts]{}, families[kParts]{}, partKeys[kParts]{}, stringSets[kParts]{};
    uint32_t skinTypes[kParts]{};
    bool skin[kParts]{}, texture[kParts]{}, mesh[kParts]{}; // the overlay and clothing faces a part has
    nTSCASCore::ResourceKeyVector lists[3];                 // GetPartKeys'
    PersistResKeyVector fragments;
    const char *paths[6]{};
    nGZSceneGraph::cIShape *shapes[kShapes]{};
    unsigned shapeCount = 0;
    unsigned subsets = 0, subset = 0; // the geometry's subsets, and the iterator's place
    bool ownPackage = true, registry = true, persist = true, failures = false;
    std::vector<ContentString> archives;
};
inline Sim *gSim;

inline uint32_t PutKey(uint32_t out, const Key &key)
{
    *At<Key>(out) = key;
    return out;
}
inline void LogHalf(uint32_t word) { Ev(word & 0xffff); }

// ---- the framework and the persist system ----

inline uint32_t SimService(Obj *self, uint32_t *a)
{
    if (a[0] == 0xe5074b6b && a[1] == 0x25074b4d) return Fill(a[2], S(sSceneGraph)), 1;
    if (a[0] == 0x0dc7057a && !gSim->registry) return 0;
    if (a[0] == 0x056b906e && !gSim->persist) return 0;
    return GetSystemService(self, a);
}
inline uint32_t SimClassObject(Obj *self, uint32_t *a)
{
    if (a[0] != 0xad50ac22 && a[0] != 0x2d524d58) return GetClassObject(self, a);
    Ev(a[0] == a[1]);
    Fill(a[2], S(a[0] == 0xad50ac22 ? sWriter : sReader)); // both are used unchecked
    return Bool();
}
inline Obj *ResourceFor(uint32_t iid, uint32_t instance)
{
    switch (iid) {
    case 0x6cd04176: return &S(sFragmentList);
    case 0x0c560f33: return &S(sFragment0 + instance % kParts);
    case 0x8c1571d6: return &S(sPart0 + instance % kParts);
    case 0xebcf3e20: return &S(sSkin0 + instance % kParts);
    case 0xac598ea8: return &S(sOutfit);
    case 0x4512dd13: return &S(sNode);
    case 0x3c6eb1f0: return &S(sShape0 + instance % kShapes);
    default: Ev(0xbad); return nullptr;
    }
}
inline uint32_t LoadSimResource(Obj *, uint32_t *a) // (key, iid, out, 0, 0)
{
    LogKey(a[0]);
    Obj *const resource = ResourceFor(a[1], At<const Key>(a[0])->instance);
    return resource ? Answer(a[2], *resource, gSim->failures ? 5 : 1000) : 0u;
}
inline Obj &PackageOf(uint32_t key) { return M(mSource0 + (At<const Key>(key)->instance + At<const Key>(key)->group) % 6); }
inline uint32_t BestSegment(Obj *, uint32_t *a) // (key, iid, out): the answer is not looked at
{
    LogKey(a[0]);
    if (gSim->ownPackage || At<const Key>(a[0])->type != gSim->outfitKey.type) Fill(a[2], PackageOf(a[0]));
    return Bool();
}
inline uint32_t SegmentWithKey(Obj *, uint32_t *a) // (key, out)
{
    LogKey(a[0]);
    if (Draw(12) == 0) return 0xab01; // found, and none given
    return Answer(a[1], PackageOf(a[0]), 6);
}

// ---- the content registry ----

inline uint32_t AnswerEntry(uint32_t out) // left alone when there is none
{
    static constexpr uint16_t kEntries[] = {0, 1, 2, 7, 0xffff, 0x8000};
    LogHalf(*At<uint16_t>(out));
    if (Draw(4) == 0) return 0xab00;
    *At<uint16_t>(out) = kEntries[Draw(6)];
    return 0xab01;
}
inline void SetSimRegistry(Obj &registry)
{
    registry.Set(7, "px", 0, [](Obj *, uint32_t *a) { // the key as it was, for a package whose key it cannot tell
        if (Draw(6) == 0) return 0xab00u;
        for (uint32_t i = 0; i < 4; ++i) At<uint32_t>(a[1])[i] = Draw(0x10000) * (i + 0x101);
        return 0xab01u;
    });
    registry.Set(11, "xx", 0, [](Obj *, uint32_t *a) { // a half-word
        LogHalf(a[0]);
        const auto *version = At<const uint32_t>(a[1]);
        Ev(version[0]), Ev(version[1]);
        At<uint32_t>(a[1])[0] = Draw(20);
        At<uint32_t>(a[1])[1] = Draw(4) ? Draw(0x300) << 16 | Draw(9) : 0xfffe8001u;
        return Bool(5);
    });
    registry.Set(13, "xx", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), AnswerEntry(a[1]); });
    registry.Set(14, "xx", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), AnswerEntry(a[1]); });
}

// ---- the outfit, its fragments and parts ----

inline uint32_t QueryPart(Obj *self, uint32_t *a)
{
    const unsigned i = self->id - S(sPart0).id;
    Obj *face = nullptr;
    if (a[0] == 0xebcf3e20 && gSim->skin[i]) face = &S(sSkin0 + i);
    if (a[0] == 0x2c1fd89d && gSim->texture[i]) face = &S(sTexture0 + i);
    if (a[0] == 0x0c1fe23e && gSim->mesh[i]) face = &S(sMesh0 + i);
    if (!face) return Ev(*At<uint32_t>(a[1]) != 0), 0xab00;
    Fill(a[1], *face);
    return Bool(8);
}
inline uint32_t MaterialOverrides(uint32_t out)
{
    auto *list = At<nTSCASCore::MaterialOverrideList>(out);
    Ev(uint32_t(list->size()));
    for (uint32_t i = Draw(kOverrides + 1); i; --i)
        list->push_back(static_cast<nTSCASCore::cITSSkinMaterialOverride *>(static_cast<void *>(&S(sOverride0 + i - 1))));
    return 0x1212;
}

inline void SetOutfit(std::mt19937 &rng)
{
    Obj &outfit = S(sOutfit);
    outfit.Set(3, "x", 0, [](Obj *, uint32_t *a) { return PutKey(a[0], gSim->outfitKey); });
    outfit.Set(6, 0, 0x0f0f0000u + rng() % 5);
    outfit.Set(17, 0, &gSim->outfitCreator);
    outfit.Set(41, 0, 1u << rng() % 8);
    outfit.Set(42, "dd", 0, [](Obj *, uint32_t *) { return Draw(2) ? P(&gSim->lists[Draw(3)]) : 0u; });
    S(sFragmentList).Set(7, 0, &gSim->fragments);
}
inline void SetPart(unsigned i, std::mt19937 &rng)
{
    Obj &fragment = S(sFragment0 + i);
    fragment.Set(15, 0, &gSim->stringSets[i]);
    fragment.Set(17, 0, 0xab000000u | rng() % 0x10000); // in ax
    fragment.Set(21, 0, &gSim->partKeys[i]);

    Obj &part = S(sPart0 + i);
    part.Set(0, "dx", 0, &QueryPart);
    part.Set(12, 0, gSim->skinTypes[i]);
    part.Set(15, 0, 0xab000000u | (rng() % 3 ? rng() % 9 : rng() % 2 ? 0xffffu : 0u)); // in ax
    part.Set(16, 0, &gSim->creators[i]);
    part.Set(22, 0, rng() % 6 ? 1u << rng() % 7 : uint32_t(rng() % 64));

    Obj &skin = S(sSkin0 + i);
    skin.Set(3, 0, &part);
    skin.Set(10, "x", 0, [](Obj *, uint32_t *a) { return PutKey(a[0], {0x5e0, 0x51, Draw(5), Draw(2)}); });
    skin.Set(11, "x", 0, [](Obj *, uint32_t *a) { return PutKey(a[0], {0x5e1, 0x52, Draw(5), Draw(2)}); });
    skin.Set(12, "x", 0, [](Obj *, uint32_t *a) { return MaterialOverrides(a[0]); });

    const uint32_t subtype = rng() % 10 ? rng() % 9 : uint32_t(rng());
    S(sTexture0 + i).Set(4, 0, subtype);
    S(sTexture0 + i).Set(5, 0, &gSim->families[i]);
    S(sMesh0 + i).Set(4, 0, subtype);
    S(sMesh0 + i).Set(5, 0, &gSim->families[i]);
}

// ---- what a part is drawn with ----

inline uint32_t SubsetNames(Obj *, uint32_t *a)
{
    auto *range = At<nGZSceneGraph::cGeometrySubsetRange>(a[0]);
    gSim->subset = 0;
    gSim->subsets = Draw(4);
    const auto iterator = [](unsigned which) {
        ++S(which).refs;
        return static_cast<cIGZUnknown *>(static_cast<void *>(&S(which)));
    };
    range->mCursor = iterator(sCursor);
    range->mBegin = Draw(6) ? iterator(sBegin) : nullptr;
    range->mEnd = iterator(sEnd);
    return a[0];
}
inline uint32_t MaterialInfoOf(Obj *, uint32_t *a) // (hidden result, index)
{
    auto *info = At<nGZSceneGraph::MaterialInfo>(a[0]);
    *info = {};
    info->material = Draw(5) ? &S(sDefinition) : nullptr;
    return a[0];
}
inline void SetScene(std::mt19937 &rng)
{
    S(sShapeRef).Set(93, "x", 0, [](Obj *, uint32_t *a) {
        auto *range = At<nGZSceneGraph::cShapeRange>(a[0]);
        nGZSceneGraph::cIShape **const end = gSim->shapes + gSim->shapeCount;
        *range = {gSim->shapes, end, end}; // the middle one is not looked at
        return a[0];
    });
    for (unsigned i = 0; i < kShapes; ++i) {
        gSim->shapes[i] = static_cast<nGZSceneGraph::cIShape *>(static_cast<void *>(&S(sShape0 + i)));
        S(sShape0 + i).Set(33, 0, &S(sResource0 + i));
        S(sShape0 + i).Set(50, 0, &S(sGeometry));
        S(sShape0 + i).Set(53, "x", 0, [](Obj *, uint32_t *a) {
            LogChars(At<const char>(a[0]));
            return Draw(5) ? P(kFiles[Draw(5)]) : 0u;
        });
    }
    gSim->shapeCount = rng() % (kShapes + 1);
    for (unsigned i = 0; i <= kShapes; ++i)
        S(sResource0 + i).Set(22, "x", 0, [](Obj *, uint32_t *a) { return PutKey(a[0], {0x5e2, 0x53, Draw(8), 0}); });

    S(sGeometry).Set(42, "x", 0, &SubsetNames);
    S(sCursor).Set(4, "p", 0, [](Obj *, uint32_t *) { return 0xab00u | (gSim->subset == gSim->subsets); });
    S(sCursor).Set(5, 0, 0, [](Obj *, uint32_t *) { return P(kSubsets[gSim->subset]); });
    S(sCursor).Set(6, 0, 0, [](Obj *, uint32_t *) { return ++gSim->subset; });

    S(sSceneGraph).Set(5, 0, &S(sMaterials));
    S(sMaterials).Set(19, "x", 0, [](Obj *, uint32_t *a) { return LogChars(At<const char>(a[0])), Draw(100); });
    S(sMaterials).Set(33, "xd", 0, &MaterialInfoOf);
    S(sDefinition).Set(8, 0, &S(sResource0 + kShapes));
    for (unsigned i = 0; i < kOverrides; ++i)
        S(sOverride0 + i).Set(5, "x", 0, [](Obj *, uint32_t *a) { return PutKey(a[0], {0x5e3, 0x54, Draw(8), 1}); });
}

// ---- the archives ----

inline void SetWriter(Obj &writer)
{
    writer.Set(3, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    writer.Set(5, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    writer.Set(7, "xxxxx", 0, [](Obj *, uint32_t *a) { // (type, path, key, version, description)
        LogString(a[0]), LogString(a[1]), LogKey(a[2]), LogString(a[3]), LogString(a[4]);
        return Bool();
    });
    writer.Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    writer.Set(12, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), Bool(); }); // a byte
}
// The reader's slot 8 has one argument more than a recorded slot can take.
inline uint32_t __fastcall FileDetails(Obj *self, void *, uint32_t index, uint32_t name, uint32_t length, uint32_t type,
                                       uint32_t description, uint32_t hasKey, uint32_t key, uint32_t version)
{
    static const char *const kTypes[] = {"part", "PART", "sim", "Pet", "lot", ""};
    for (uint32_t w : {svcfx::evCall + 0u, self->id, 8u, index, uint32_t(*At<uint8_t>(hasKey))}) Ev(w);
    for (uint32_t text : {name, type, description, version}) LogString(text);
    LogKey(key);
    Write(name, Pick(kFiles));
    Write(type, Pick(kTypes));
    Write(description, Pick(kTexts));
    Write(version, Pick(kVersions));
    *At<uint32_t>(length) = Draw(100000);
    for (uint32_t i = 0; i < 4; ++i) At<uint32_t>(key)[i] = Draw(2) ? Draw(16) : uint32_t(gRng());
    *At<uint8_t>(hasKey) = Draw(6) != 0;
    return Bool(4); // not looked at
}
inline cRZString *ArchiveType()
{
    static cRZString type;
    return &type;
}
inline void SetReader(Obj &reader)
{
    ArchiveType()->mString.reserve(64); // never grows under a test's block count
    reader.Set(3, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    reader.Set(6, 0, 0, [](Obj *, uint32_t *) {
        static const char *const kArchiveTypes[] = {"assets", "ASSETS", "Sim", "", "a type over fifteen characters"};
        Write(P(ArchiveType()), Pick(kArchiveTypes));
        return P(ArchiveType());
    });
    reader.Set(7, "x", 0, [](Obj *, uint32_t *a) { return *At<uint32_t>(a[0]) = Draw(5), Bool(6); });
    reader.table[8] = reinterpret_cast<void *>(&FileDetails);
}

// ---- stand-ins ----

inline cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    Ev(0x1d0e90);
    LogHalf(table), LogHalf(entry), Ev(group), Ev(type);
    self->mString.Construct(Pick(kTexts));
    return self;
}
inline cIGZUnknown *__cdecl StandShapeRef(void *node)
{
    Ev(0xaeba70);
    Ev(svcfx::Norm(P(node)));
    return Draw(6) ? static_cast<cIGZUnknown *>(static_cast<void *>(&S(sShapeRef))) : nullptr;
}
inline void __fastcall StandPattern(DirectoryScan *scan, void *, const cRZString *pattern, uint32_t scanNow)
{
    Ev(0x1c63d4);
    LogString(P(&scan->mDirectory)), LogString(P(pattern));
    Ev(scanNow & 0xff), Ev(scan->mKeepDot), Ev(scan->mKeepDotDot);
}
inline uint32_t __fastcall StandListFiles(DirectoryScan *, void *, dscan::PathList *out)
{
    Ev(0x1c5bbd);
    Ev(uint32_t(out->size()));
    for (const ContentString &name : gSim->archives) out->emplace_back(name.s);
    return Bool();
}

// What may go wrong in a test's world.
struct Options {
    bool failures = true;     // resources now and then cannot be loaded
    bool missing = false;     // the outfit's package, the registry or the persist system may be missing
};

// Lays out the case's world: called at the start of a body, on each side.
class SimScope {
public:
    explicit SimScope(std::mt19937 &rng, Options options = {})
    {
        gSim = &sim;
        for (unsigned i = 0; i < kSimObjects; ++i) {
            S(i).Reset(400 + i);
            svcfx::AddRange(&S(i), sizeof(Obj), 0x72000000u + (i << 16));
        }
        svcfx::AddRange(&sim, sizeof(sim), 0x78000000u);
        sim.failures = options.failures && rng() % 2 == 0;
        if (options.missing) {
            for (bool *there : {&sim.ownPackage, &sim.registry, &sim.persist}) *there = rng() % 8 != 0;
        }
        sim.outfitKey = {0x0f0f, uint32_t(rng() % 3), uint32_t(rng() % 6), uint32_t(rng() % 2)};
        sim.outfitCreator = NearZeroKey(rng() % 5);
        for (unsigned i = 0; i < kParts; ++i) MakePart(i, rng);
        for (auto &list : sim.lists)
            for (unsigned n = rng() % 4; n; --n) list.push_back({0x5e4, uint32_t(rng() % 3), uint32_t(rng() % 6), uint32_t(rng() % 2)});
        for (unsigned n = rng() % 7; n; --n)
            sim.fragments.push_back({0x5e5, uint32_t(rng() % 3), uint32_t(rng() % kParts), uint32_t(rng() % 2)});
        SetOutfit(rng);
        SetScene(rng);
        SetWriter(S(sWriter));
        SetReader(S(sReader));
        SetPackages(rng);
        F(kFramework).Set(5, "ddx", 0, &SimService);
        F(kFramework).Set(3, "dxx", 0, &SimClassObject); // the identifier: the class's
        F(kPersist).Set(5, "xdxdd", 0, &LoadSimResource);
        F(kPersist).Set(33, "xdx", 0, &BestSegment);
        F(kManager).Set(34, "xx", 0, &SegmentWithKey);
        SetSimRegistry(F(kRegistry));
        *GameAddress<void *>(kMaterialManagerCell) = gWorld.filled ? &S(sMaterials) : nullptr;
        if (!sim.persist) *GameAddress<void *>(svcfx::kPersistCell) = nullptr;
        if (!sim.registry) *GameAddress<void *>(0x10faf80) = nullptr;
    }
    // Every fake's count, once the side is done with them.
    void Log(Blob &b) const
    {
        for (const Obj &o : gSimObjects) b.push_back(uint32_t(o.refs));
    }
    ~SimScope() { gSim = nullptr; }
    SimScope(const SimScope &) = delete;
    SimScope &operator=(const SimScope &) = delete;

    static constexpr uint32_t kMaterialManagerCell = 0x10f8fcc;
    Sim sim;

private:
    void MakePart(unsigned i, std::mt19937 &rng)
    {
        sim.creators[i] = NearZeroKey(rng() % 5);
        sim.families[i] = NearZeroKey(rng() % 5);
        sim.partKeys[i] = {0x5e6, uint32_t(rng() % 3), i, uint32_t(rng() % 2)};
        sim.stringSets[i] = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        sim.skinTypes[i] = rng() % 12 ? 1 + rng() % 5 : uint32_t(rng() % 8);
        // The face its type stands for is used unchecked; others are there now and then.
        sim.skin[i] = sim.skinTypes[i] == 1 || rng() % 4 == 0;
        sim.texture[i] = sim.skinTypes[i] == 4 || rng() % 6 == 0;
        sim.mesh[i] = sim.skinTypes[i] == 5 || rng() % 6 == 0;
        SetPart(i, rng);
    }
    void SetPackages(std::mt19937 &rng)
    {
        for (unsigned i = 0; i < 6; ++i) {
            sim.paths[i] = kPackagePaths[rng() % std::size(kPackagePaths)];
            Obj &package = M(mSource0 + i);
            package.value[0] = i;
            package.Values("d");
            package.Set(11, "x", 0, [](Obj *self, uint32_t *a) {
                LogString(a[0]);
                Write(a[0], gSim->paths[self->value[0]]);
                return 0x1111u;
            });
        }
    }
};

struct SimFixture : Fixture {
    shape::StandIn text{0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
                        &StandTableText};
    shape::StandIn shapeRef{0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef};
    shape::StandIn pattern{0x1c63d4, &DirectoryScan::SetPattern, &StandPattern};
    shape::StandIn list{0x1c5bbd, &DirectoryScan::ListFiles, &StandListFiles};

    explicit SimFixture(difftest::Context &context) : Fixture(context) { globals.SetWord(SimScope::kMaterialManagerCell, 0); }
};

// The type name the original keeps in a static that the game's initialiser builds (the harness does not run it).
class SimTypeName {
public:
    SimTypeName()
    {
        std::memcpy(saved_, GameAddress<uint8_t>(kName), sizeof(saved_));
        GameAddress<cRZString>(kName)->Construct("sim");
    }
    ~SimTypeName()
    {
        GameAddress<cRZString>(kName)->Destruct();
        std::memcpy(GameAddress<uint8_t>(kName), saved_, sizeof(saved_));
    }
    SimTypeName(const SimTypeName &) = delete;
    SimTypeName &operator=(const SimTypeName &) = delete;

private:
    static constexpr uint32_t kName = 0x100a5b4;
    uint8_t saved_[sizeof(cRZString)];
};

inline ContentPackages SomePackages(std::mt19937 &rng)
{
    ContentPackages packages;
    for (unsigned n = rng() % 4; n; --n) packages.emplace_back(Package(mSource0 + rng() % 6));
    return packages;
}
inline void DumpPackages(Blob &b, const ContentPackages &packages)
{
    b.push_back(uint32_t(packages.size()));
    b.push_back(uint32_t(packages.capacity()));
    for (const ContentPackageRef &package : packages) b.push_back(svcfx::Norm(P(package.Get())));
}
inline void DumpProducts(Blob &b, const ContentProductIds &products)
{
    b.push_back(uint32_t(products.size()));
    for (const uint16_t product : products) b.push_back(product);
}

} // namespace ccs2_test
