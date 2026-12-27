#pragma once
// cHitIniFile (RTTI name): the ini file that sets the HIT sound system up: which COM classes make its sound sources, where
// the sound files and the scripts are, and which resource types they hold. 0x78 bytes, /O1 (cHitIniFile.size.cpp). RVAs
// 1.18.0.187. Lane 261223t.
//
// The file is an ordinary ini file (cRZIniFile), or a resource with the text of one (LoadFromResource). Its sections, numbers
// decimal or 0x hexadecimal, lists separated as shown:
//   [Config]                  DefaultSndDataSourcePlayer2DClassId, DefaultSndDataSourcePlayer3DClassId: class ids;
//                             AllowTextAsKey = true: a sound file without an id in its name gets a hash of the name
//   [SndFileDefaultDataSourceClassIds]  n = class id,name: a named value of the sound system
//   [PackedDbSegments]        group = class id;section;path: a package. The section's keys are the groups it stands for,
//                             which the next two sections then leave alone
//   [DBSegments]              group = class id;path: a directory of sound files
//   [DBSegmentDirectoryFiles] group = type:extension,type:extension,...: the files of that directory
//   [TrackDataBlocks]         n = file: a script file in the data directory
//   [PackedTrackDataBlocks]   n = type,group,instance[,high instance]: a script in a package
//   [HitManTypeGroups]        type = group,group,...
//   [SndDataSourceCreators]   section = class id,creator id: a data source creator. The section holds its types
//   [SndCreators]             class id = section[,...]: a sound creator, and the section with its settings
//   [ResourceFactories]       type = class id
// A path that starts with %DataDirectory% is in the data directory, which is the sound system's name.
//
// Faces: cRZIniFile (vtable 0xe816a0, 22 slots) and at +0x40 cIHitIniFile (0xe816fc, 8 slots), which holds the count.
#include "game/owned.h"
#include "gz/cIGZDBSerialRecordAsIGZFile.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

struct cGZPersistResourceKey;
class cIGZPersistDBSegment;

// What the audio code uses of it. Slot names are tentative.
class cIHitIniFile : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdd802d53;
    virtual bool LoadAll() = 0;          // 3 (0xb2a9f3): every section; false without a file
    virtual bool LoadDirectories() = 0;  // 4 (0xb2b57a): DBSegments and DBSegmentDirectoryFiles
    virtual bool ForEachKey(const cIGZString &section, cRZIniFile::KeyCallback callback, void *context) = 0;    // 5 (0xb2ac8f)
    virtual bool OpenPath(const cIGZString &path) = 0;                                                         // 6 (0xb2caa5)
    virtual bool GetString(const cIGZString &section, const cIGZString &key, cIGZString *out) = 0;             // 7 (0xb2ca82)
};

class cHitIniFile : public cRZIniFile, public cIHitIniFile {
public:
    static constexpr uint32_t kVTable = 0xe816a0; // the game's
    static constexpr uint32_t kVTable40 = 0xe816fc;

    cHitIniFile();                                         // 0xb2a8ec
    explicit cHitIniFile(const cIGZString &path);          // 0xb2a876
    explicit cHitIniFile(const cGZPersistResourceKey &key); // 0xb2a803
    ~cHitIniFile() noexcept override;                      // slot 0: 0xb2a958; deleting 0xb2a9b3
    cHitIniFile(const cHitIniFile &) = delete;
    cHitIniFile &operator=(const cHitIniFile &) = delete;
    static cIHitIniFile *__cdecl Create();                 // 0xb2a9d2: the class's COM factory

    // cRZIniFile, and cIHitIniFile's slots 7 and 5: false without a file.
    bool GetString(const cIGZString &section, const cIGZString &key, cIGZString *out) override;     // 6, 0xb2ca72
    bool ForEachKey(const cIGZString &section, KeyCallback callback, void *context) override;       // 13, 0xb2ac7f
    // Reads the resource as the file; false when it isn't there.
    virtual bool LoadFromResource(const cGZPersistResourceKey &key);                                // 20, 0xb2cae7
    // LoadAll but for what is set up once: the segments, the type groups and the resource factories.
    virtual bool LoadScriptsAndCreators();                                                          // 21, 0xb2ac97

    // cIHitIniFile
    bool QueryInterface(uint32_t riid, void **out) override; // 0, 0xb2ca26
    uint32_t AddRef() override { return ++mRefCount; }       // 1 (folded 0x148fb0)
    uint32_t Release() override;                             // 2, 0xb2ca8a
    bool LoadAll() override;                                 // 3, 0xb2a9f3
    bool LoadDirectories() override;                         // 4, 0xb2b57a
    bool OpenPath(const cIGZString &path) override;          // 6, 0xb2caa5: true, whether the file is there or not

private:
    friend struct cHitIniFileAdapters;
    using NumberedValues = std::map<uint32_t, cRZString>;

    bool ReadDataDirectory();
    cRZString ExpandPath(const cRZString &path) const;
    NumberedValues ReadSection(const cIGZString &section);

    void LoadSoundDefaults();
    void LoadPackedSegments();        // 0xb2ba2e
    void LoadTrackFiles();            // 0xb2be3d
    void LoadTrackResources();        // 0xb2baf3
    void LoadTypeGroups();            // 0xb2b8b5
    void LoadDataSourceCreators();    // 0xb2b83e
    void LoadSoundCreators();         // 0xb2bc71
    void LoadResourceFactories();     // 0xb2bb80

    // One entry of a section, by its key and value. False when it couldn't be set up.
    bool AddPackedSegment(uint32_t group, const cRZString &value);      // 0xb2c49b
    bool AddDirectory(uint32_t group, const cRZString &value);          // 0xb2c170: made, but not opened
    bool AddDirectoryTypes(uint32_t group, cRZString &value);           // 0xb2bf48
    bool OpenDirectory(uint32_t group, const cRZString &value);         // 0xb2c2a8
    bool AddTrackFile(const cRZString &path);                           // 0xb2c9f5
    bool AddTrackResource(const cRZString &value);                      // 0xb2c86f
    cIGZPersistDBSegment *FindSegment(const cRZString &path);           // 0xb2b157: not counted; null when none

    // ForEachKey's callbacks.
    static void __cdecl CollectNumbered(const cIGZString *key, const cIGZString *value, void *values);      // 0xb2b374
    static void __cdecl AddDataSourceCreator(const cIGZString *key, const cIGZString *value, void *unused); // 0xb2b3d6
    static void __cdecl AddDataSourceType(const cIGZString *key, const cIGZString *value, void *creatorId); // 0xb2b4b9
    static void __cdecl ConfigureCreator(const cIGZString *key, const cIGZString *value, void *creator);    // 0xb2b535

    uint32_t mRefCount = 0;             // +0x44
    std::set<uint32_t> mPackedGroups;   // +0x48: the groups the packages stand for
    bool mHashNames = false;            // +0x50: AllowTextAsKey
    bool mFileFound = false;            // +0x51
    cRZString mDataDirectory;           // +0x54: empty without a sound system
    cRZAutoRefCount<cIGZDBSerialRecordAsIGZFile> mRecordFile; // +0x74: the resource LoadFromResource reads

    static void CheckLayout();
};
static_assert(sizeof(cHitIniFile) == 0x78);

// The section of each data source creator, by its id (0x10fae60).
using HitCreatorSections = std::map<uint32_t, cRZString>;
TS2_OWNED_STATIC(HitCreatorSections, 10fae60);

// The game's entry points. Our constructors are hooked, so the game's tables are on no object; the slots are hooked too, as
// cHitTrackPlayer's are. The calls are qualified: they run this class's body, whatever table the object has.
struct cHitIniFileAdapters {
    using Self = cHitIniFile;
    static Self *__fastcall Construct(void *memory, void *);                                                  // 0xb2a8ec
    static Self *__fastcall ConstructFromPath(void *memory, void *, const cIGZString *path);                  // 0xb2a876
    static Self *__fastcall ConstructFromResource(void *memory, void *, const cGZPersistResourceKey *key);    // 0xb2a803
    static void __fastcall Destruct(Self *self, void *);                                                      // 0xb2a958
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                           // 0xb2a9b3

    static bool __fastcall GetString(Self *self, void *, const cIGZString *section, const cIGZString *key, cIGZString *out); // 0xb2ca72
    static bool __fastcall ForEachKey(Self *self, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context); // 0xb2ac7f
    static bool __fastcall LoadFromResource(Self *self, void *, const cGZPersistResourceKey *key);            // 0xb2cae7
    static bool __fastcall LoadScriptsAndCreators(Self *self, void *);                                        // 0xb2ac97

    static bool __fastcall QueryInterface(cIHitIniFile *face, void *, uint32_t riid, void **out);             // 0xb2ca26
    static uint32_t __fastcall Release(cIHitIniFile *face, void *);                                           // 0xb2ca8a
    static bool __fastcall LoadAll(cIHitIniFile *face, void *);                                               // 0xb2a9f3
    static bool __fastcall LoadDirectories(cIHitIniFile *face, void *);                                       // 0xb2b57a
    static bool __fastcall FaceForEachKey(cIHitIniFile *face, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context); // 0xb2ac8f
    static bool __fastcall OpenPath(cIHitIniFile *face, void *, const cIGZString *path);                      // 0xb2caa5
    static bool __fastcall FaceGetString(cIHitIniFile *face, void *, const cIGZString *section, const cIGZString *key, cIGZString *out); // 0xb2ca82

    // The helpers. The game's return true where ours return nothing.
    static bool __fastcall LoadPackedSegments(Self *self, void *);     // 0xb2ba2e
    static bool __fastcall LoadTrackFiles(Self *self, void *);         // 0xb2be3d
    static bool __fastcall LoadTrackResources(Self *self, void *);     // 0xb2baf3
    static bool __fastcall LoadTypeGroups(Self *self, void *);         // 0xb2b8b5
    static bool __fastcall LoadDataSourceCreators(Self *self, void *); // 0xb2b83e
    static bool __fastcall LoadSoundCreators(Self *self, void *);      // 0xb2bc71
    static bool __fastcall LoadResourceFactories(Self *self, void *);  // 0xb2bb80
    static bool __fastcall AddPackedSegment(Self *self, void *, uint32_t group, const cRZString *value);  // 0xb2c49b
    static bool __fastcall AddDirectory(Self *self, void *, uint32_t group, const cRZString *value);      // 0xb2c170
    static bool __fastcall AddDirectoryTypes(Self *self, void *, uint32_t group, cRZString *value);       // 0xb2bf48
    static bool __fastcall OpenDirectory(Self *self, void *, uint32_t group, const cRZString *value);     // 0xb2c2a8
    static bool __fastcall AddTrackFile(Self *self, void *, const cRZString *path);                       // 0xb2c9f5
    static bool __fastcall AddTrackResource(Self *self, void *, const cRZString *value);                  // 0xb2c86f
    static cIGZPersistDBSegment *__fastcall FindSegment(Self *self, void *, const cRZString *path);       // 0xb2b157

    static constexpr cRZIniFile::KeyCallback kCollectNumbered = &cHitIniFile::CollectNumbered;            // 0xb2b374
    static constexpr cRZIniFile::KeyCallback kAddDataSourceCreator = &cHitIniFile::AddDataSourceCreator;  // 0xb2b3d6
    static constexpr cRZIniFile::KeyCallback kAddDataSourceType = &cHitIniFile::AddDataSourceType;        // 0xb2b4b9
    static constexpr cRZIniFile::KeyCallback kConfigureCreator = &cHitIniFile::ConfigureCreator;          // 0xb2b535
};
