#pragma once
// The rest of the world of ts_object_asset_collector_fx.h and _save_fx.h, for tests/ts_object_asset_collector_lists.cpp, _class.cpp
// and _pack.cpp: what a whole job asks for. The game's globals and the cells of its services, the object folder, packages the
// persist system and the catalogue open, the content registry, the language manager, the common system and an XML writer.
//
// Stood in for on both sides, besides what those fixtures do (each tested on its own):
// - cTSString's loading constructor (0x1d0df0): a drawn text; ParseWalkStyle (0x27dc00): names of its own;
// - cRZIniFile::ForEachKey gives values too, and keys that name identifiers;
// - DirectoryExists, CreateDirectories, cRZFile's Open and Remove (no file is touched), cRZVersion::GetFileVersion.
//
// The string pool's own counting (its slots 6 and 7) is kept out of the call log and compared as a net count for each handle: the
// original copies the identifiers' cells one by one into a vector for WriteProperties (0x389e4f), ours their handles.
#include "ts_object_asset_collector_save_fx.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportBlockers.h"
#include "app/ReportFinish.h"
#include "gz/cGZXmlWriter.h"
#include "sg/LocomotableWalkStyle.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSString.h"

#include <map>

namespace oac_test {

enum : unsigned { pGlobals = 0, pRegistry, pLanguages, pCommon, pFileWriter, pDefinitionFile, kPackFakes };
inline Obj gPack[kPackFakes];
inline Obj &K(unsigned i) { return gPack[i]; }

inline std::map<uint32_t, int32_t> gPoolCounts; // by handle
inline uint32_t gObjectsFound, gPropertiesWritten;

inline const char *const kFilePaths[] = {"C:\\Pack\\lamp.package", "lamp.package", ".\\Materials\\", "\\Sounds\\", "C:\\Pack\\Textures",
                                         "Lights/", "", "a_directory_with_a_long_name\\chair.package"};
inline const char *const kPackagePaths[] = {"C:\\Pack\\lamp.package", "lamp.package", "a_directory_with_a_long_name\\chair.package",
                                            "C:\\Pack\\table.package", ".\\desk.package", ""};
inline const char *const kIdentifierKeys[] = {"crc", "version", "creator", "crc"};
// Texts of the string pool: long enough for GuidDigits, which prints an address for a shorter one.
inline const char *const kPoolTexts[] = {"{01234567-89ab-cdef-0123-456789abcdef}", "fedcba9876543210fedcba9876543210",
                                         "0123456789abcdef0123456789abcdef01234567"};

template <int Change> uint32_t __fastcall CountInPool(Obj *, void *, uint32_t handle)
{
    difftest::NotCounted bookkeeping;
    if (svcfx::gTrace) fprintf(stderr, "pool %+d %x\n", Change, handle);
    return uint32_t(gPoolCounts[handle] += Change);
}

// The base fixture's slot 5 (0x1000 and the text's length), counted. "version" is not logged: the original also looks it up when
// a configuration was read, and drops the answer (0x387bc2).
inline uint32_t __fastcall InternInPool(Obj *, void *, const char *text, uint32_t caseSensitive)
{
    const uint32_t handle = 0x1000 + uint32_t(std::strlen(text));
    if (svcfx::gTrace) fprintf(stderr, "pool intern %s\n", text);
    if (std::strcmp(text, "version") != 0) {
        Ev(0x389810);
        LogChars(text);
        Ev(caseSensitive & 0xff);
    }
    return handle;
}

// ---- stand-ins ----

inline cTSString *__fastcall StandText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags, uint32_t type)
{
    for (uint32_t word : {0x1d0df0u, table & 0xffff, entry & 0xffff, group, flags & 0xff, type}) Ev(word);
    self->ConstructEmpty();
    if (Draw(4)) self->mString.mString = Pick(kNames);
    return self;
}
inline void __cdecl StandParseWalkStyle(void *system, void *set, const char *spec, const char *prefix, const char *gender, const char *age,
                                        const char *suffix, void *names)
{
    Ev(0x27dc00);
    Ev(svcfx::Norm(P(system)));
    Ev(svcfx::Norm(P(set)));
    for (const char *text : {spec, prefix, gender, age, suffix}) LogChars(text);
    Ev(names != nullptr);
    if (names)
        for (uint32_t n = Draw(3); n; --n) static_cast<std::vector<cRZString> *>(names)->push_back(cRZString(Pick(kNames)));
}
inline uint32_t __fastcall StandForEachPair(cRZIniFile *, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context)
{
    Ev(0x9c5ef2);
    LogString(P(section));
    Ev(svcfx::Norm(P(context)));
    const bool identifiers = std::strcmp(section->ToChar(), "Identifiers") == 0;
    const bool packages = std::strcmp(section->ToChar(), "Packages") == 0;
    for (uint32_t n = Draw(packages ? 7 : 4); n; --n) {
        const cRZString key(identifiers ? Pick(kIdentifierKeys) : Pick(kSoundFiles)), value(packages ? Pick(kPackagePaths) : Pick(kFilePaths));
        callback(&key, &value, context);
    }
    return Bool();
}
inline uint32_t __cdecl StandDirectoryExists(const cRZString *path)
{
    Ev(0x1c4f94);
    LogString(P(path));
    return Bool(3);
}
inline uint32_t __cdecl StandCreateDirectories(const cRZString *path)
{
    Ev(0x1c4caf);
    LogString(P(path));
    return Bool();
}
inline uint32_t __fastcall StandFileOpen(cRZFile *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    for (uint32_t word : {0x1c285du, access, creation, sharing}) Ev(word);
    LogChars(self->GetPathCStr());
    return Bool(6);
}
inline uint32_t __fastcall StandFileRemove(cRZFile *self, void *)
{
    Ev(0x1c2ea2);
    LogChars(self->GetPathCStr());
    return Bool();
}
inline uint32_t __fastcall StandFileVersion(void *, void *, cRZString *out)
{
    Ev(0x1c9b6d);
    LogString(P(out));
    return WriteText(P(out), "1.18.0.187"), Bool();
}

struct Pack {
    shape::StandIn text{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                        &StandText};
    shape::StandIn walkStyle{0x27dc00, &nTSSG::cLocomotableWalkStyleBodies::ParseWalkStyle, &StandParseWalkStyle};
    shape::StandIn iniKeys{0x9c5ef2, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::ForEachKey), &StandForEachPair};
    shape::StandIn directoryExists{0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists};
    shape::StandIn createDirectories{0x1c4caf, &appbase::CreateDirectories, &StandCreateDirectories};
    shape::StandIn fileOpen{0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandFileOpen};
    shape::StandIn fileRemove{0x1c2ea2, shape::OurVirtualBody<cRZFile>(&cRZFile::Remove), &StandFileRemove};
    shape::StandIn fileVersion{0x1c9b6d, &appbase::cRZVersion::GetFileVersion, &StandFileVersion};
};

// ---- handlers ----

inline uint32_t GetPackService(Obj *self, uint32_t *a)
{
    if (a[0] == 0x8af76dc8 && a[1] == 0x4af76d8c) return Fill(a[2], K(pCommon)), Bool();
    if (a[0] == 0x056b906e && a[1] == 0x9af5e924) return Fill(a[2], M(mPersist)), Bool();
    if (a[0] == 0x056b906e && a[1] == 0x656b8efc) return Fill(a[2], M(mManager)), Bool();
    if (a[0] == 0xac6965bc && a[1] == 0x6c69658c) return Fill(a[2], M(mCatalog)), Bool();
    if (a[0] == 0x9a353ce8 && a[1] == 0xfa353cdb) return Fill(a[2], M(mSceneSystem)), Bool();
    if (a[0] == 0x0dc7057a && a[1] == 0xcdb467ae) return Fill(a[2], K(pRegistry)), Bool();
    return GetSystemService(self, a);
}
inline uint32_t GetPackObject(Obj *self, uint32_t *a)
{
    if (a[0] == 0x0c7e8d17 && a[1] == cIGZXmlFileWriter::kIid) return Answer(a[2], K(pFileWriter), 8);
    if (a[0] == cIGZPersistDirectoryWatcher::kClassId && a[1] == cIGZPersistDirectoryWatcher::kIID) return Answer(a[2], M(mWatcher), 4);
    return GetEffectsObject(self, a);
}
// The package to write is not always opened, one to read always (its segment is used unchecked).
inline uint32_t OpenPackage(Obj *, uint32_t *a)
{
    LogString(a[3]);
    LogString(a[4]);
    if (a[0] == cITSPersistDBSegment::kIid) return Answer(a[1], M(mTarget), 8);
    if (a[0] != cIGZPersistDBSegment::kIID) return Ev(0xbad), 0;
    return Fill(a[1], M(mSegment0 + Draw(kSegments))), Bool();
}
inline uint32_t OpenMaterials(Obj *, uint32_t *a) { return LogText(a[0]), Answer(a[1], M(mSegment0 + Draw(kSegments)), 4); }
// The base fixture's keys, two times in three with a definition among them.
inline uint32_t GetPackageKeys(Obj *self, uint32_t *a)
{
    const uint32_t count = GetKeys(self, a);
    if (Draw(3) == 0) return count;
    At<cIGZPersistResourceKeyList>(a[0])->push_back({0x4f424a44, 0x7f000000, 1 + Draw(100), 0});
    return count + 1;
}
inline uint32_t WriteName(Obj *, uint32_t *a) { return LogString(a[0]), WriteText(a[0], Pick(kNames)), Bool(); }

inline void BuildPack()
{
    gPoolCounts.clear();
    gObjectsFound = gPropertiesWritten = 0;
    for (unsigned i = 0; i < kPackFakes; ++i) {
        gPack[i].Reset(800 + i);
        svcfx::AddRange(&gPack[i], sizeof(Obj), 0x66000000u + (i << 16));
    }
    svcfx::F(0).Set(3, "ddx", 0, &GetPackObject);
    svcfx::F(0).Set(5, "ddx", 0, &GetPackService);

    K(pGlobals).Set(24, "", &M(mDefinitionTable));
    K(pGlobals).Set(26, "", &M(mObjectModule));
    // Of the objects asked for, the first is always there: a package without any is written for no object at all.
    M(mDefinitionTable).Set(14, "d", 0, [](Obj *, uint32_t *) {
        return gObjectsFound == 0 || Draw(4) ? ++gObjectsFound, P(&M(mSelector0 + Draw(kSelectors))) : 0u;
    });
    M(mDefinitionTable).Set(24, "");
    for (unsigned i = 0; i < kSelectors; ++i) {
        M(mSelector0 + i).Set(4, "", 0, [](Obj *, uint32_t *) { return P(&M(mDefinition0 + Draw(kDefinitions))); });
        M(mSelector0 + i).Set(49, "x", 0, &WriteName);
        M(mSelector0 + i).Set(53, "x", 0, &WriteName);
    }

    M(mPersist).Set(19, "d");
    M(mPersist).Set(22, "dxdxxdd", 0, &OpenPackage);
    for (unsigned i = 0; i < kSegments; ++i) M(mSegment0 + i).Set(19, "xd", 0, &GetPackageKeys);
    M(mManager).Set(30, "p", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mCatalog).Set(11, "xx", 0, &OpenMaterials);
    M(mCatalog).Set(12, "xx", 0, &OpenMaterials);
    M(mTarget).Set(5, "d");
    M(mTargetDb).Set(9, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mTargetDb).Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), WriteText(a[0], Pick(kPaths)), 0u; });

    M(mPool).table[5] = reinterpret_cast<void *>(&InternInPool);
    M(mPool).table[6] = reinterpret_cast<void *>(&CountInPool<1>);
    M(mPool).table[7] = reinterpret_cast<void *>(&CountInPool<-1>);
    M(mPool).Set(8, "d", 0, [](Obj *, uint32_t *a) { return P(kPoolTexts[a[0] % 3]); });

    K(pRegistry).Set(7, "px", 0, [](Obj *, uint32_t *a) {
        for (int i = 0; i < 4; ++i) Ev(At<uint32_t>(a[1])[i]), At<uint32_t>(a[1])[i] = uint32_t(gRng());
        return Bool();
    });
    K(pRegistry).Set(25, "px", 0, [](Obj *, uint32_t *a) {
        for (const auto &[name, value] : *At<const ContentPropertyIds>(a[1])) Ev(name), Ev(value), ++gPropertiesWritten;
        return Bool();
    });
    K(pLanguages).Set(7, "", 0, [](Obj *, uint32_t *) { return Draw(30); });
    K(pLanguages).Set(24, "xd", 0, &WriteName);
    K(pLanguages).Set(26, "xd", 0, &WriteName);
    K(pCommon).Set(17, "x", 0, &WriteName);
    // The file writer always is an XML writer (the original uses the query's answer unchecked, 0x383c0f).
    K(pFileWriter).Set(0, "dx", 0, [](Obj *, uint32_t *a) {
        return a[0] == cIGZXmlWriter::kIid ? (Fill(a[1], M(mWriter)), Bool()) : (Ev(0xbad), 0u);
    });
    K(pFileWriter).Set(3, "px", 0, [](Obj *, uint32_t *a) { return Ev(a[1] & 0xff), 0u; }); // a bool
    M(mWriter).Set(3, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mWriter).Set(10, "x", 0, [](Obj *, uint32_t *a) { return LogText(a[0]), Bool(); });
    K(pDefinitionFile).Set(3, "ddd", 0, [](Obj *, uint32_t *) { return Bool(8); });
    K(pDefinitionFile).Set(5, "", 0, [](Obj *, uint32_t *) { return Bool(); });

    M(mWatcher).Set(4, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mWatcher).Set(5, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mWatcher).Set(6, "", 0, [](Obj *, uint32_t *) { return Bool(); });
    M(mWatcher).Set(8, "p");
    M(mWatcher).Set(10, "xdd", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), 0u; });
    M(mWatcher).Set(12, "x", 0, [](Obj *, uint32_t *a) {
        constexpr const char *kWatched[] = {"C:\\Watched\\", "C:\\Watched", "C:\\A watched directory/", ""};
        return LogString(a[0]), WriteText(a[0], Pick(kWatched)), Bool();
    });
}

// The fixture with all of that. The cells of the services Init fetches hold the services, or nothing yet (one in four).
struct PackFixture {
    SaveFixture save;
    Pack pack;

    explicit PackFixture(difftest::Context &context) : save(context) {}

    template <class Body> void Run(const char *name, uint32_t seeds, Body body)
    {
        save.Run(name, seeds, [&](Case &c, std::mt19937 &rng) {
            BuildPack();
            svcfx::Globals cells;
            cells.Set(svcfx::kAppCell, &K(pGlobals));
            cells.Set(0x10f51c8, &K(pLanguages));
            const std::pair<uint32_t, Obj *> services[] = {{0x10faf6c, &M(mPersist)}, {0x10faf7c, &M(mCatalog)}, {0x10cc2d8, &M(mManager)},
                                                           {0x10cc458, &M(mSceneSystem)}, {0x10faf80, &K(pRegistry)}};
            for (const auto &[cell, service] : services) cells.Set(cell, rng() % 4 ? service : nullptr);

            body(c, rng);
            for (const auto &[cell, service] : services) c.log.push_back(svcfx::Norm(*GameAddress<uint32_t>(cell)));
            for (const Obj &fake : gPack) c.log.push_back(uint32_t(fake.refs));
            for (const auto &[handle, count] : gPoolCounts)
                if (count) c.log.push_back(handle), c.log.push_back(uint32_t(count));
        });
    }
};

} // namespace oac_test
