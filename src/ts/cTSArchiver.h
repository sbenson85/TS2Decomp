#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

class cIGZString;
class cITSCustomContentSupport;
class cITSFamily;
class cITSLotInfo;

// cITSArchiveDesc: descriptor/result bag passed to cITSArchiver::Archive (slot 4 receives the output archive path).
class cITSArchiveDesc : public cIGZUnknown {
public:
    virtual bool GetString(uint32_t key, cIGZString *out) = 0;         // slot 3 (+0x0c, ret 8)
    virtual void SetString(uint32_t key, const cIGZString *value) = 0; // slot 4 (+0x10, ret 8)
    virtual void Clear() = 0;                                          // slot 5 (+0x14, ret 0)
};

// cITSArchiver (interface id 0x91a28c38; COM class 0xb1a28c47).
class cITSArchiver : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0xb1a28c47;
    static constexpr uint32_t kIID = 0x91a28c38;

    virtual uint32_t Archive(cIGZUnknown *object, cITSArchiveDesc *desc) = 0; // slot 3
};

// cTSArchiver (COM class 0xb1a28c47; vtables 0xdcdf24 +0 cRZUnknown, 0xdcdf40 +8 cITSArchiver).
// Exports a lot (cITSLotInfo) or Sim outfit (cITSSimOutfitData) into a Sims2Pack archive via cITSCustomContentSupport.
// RVAs are 1.18.0.187.
class cTSArchiver : public rz::cRZUnknown, public cITSArchiver {
public:
    static constexpr uint32_t kVTable = 0xdcdf24;
    static constexpr uint32_t kArchiverVTable = 0xdcdf40;
    static constexpr uint32_t kCustomContentServiceId = 0xac59cfaf;
    static constexpr uint32_t kCustomContentIid = 0xec59ab01;
    static constexpr uint32_t kLotInfoIid = 0x6bf97e03;
    static constexpr uint32_t kSimOutfitDataIid = 0xac598ea8;
    // Application directories (GetAppOptionText).
    static constexpr uint32_t kPackagedLotsDirId = 0x51a396fe;
    static constexpr uint32_t kPackagedSimsDirId = 0x71a39707;
    // cITSArchiveDesc keys: the archive's path is written back, the others are read for a Sim.
    static constexpr uint32_t kArchivePathKey = 0x31a380e5;
    static constexpr uint32_t kSimNameKey = 0xd1a37c8a;
    static constexpr uint32_t kSimFallbackNameKey = 0xd1a4b365;
    static constexpr uint32_t kSimDescriptionKey = 0xd1a37c94;

    static const void *OwnVTable();
    static const void *OwnArchiverVTable();

    static cITSArchiver *__cdecl Create(); // COM factory 0x4f0320

    cTSArchiver() = default;
    ~cTSArchiver() override; // +0 slot 3, 0x4efce0

    bool QueryInterface(uint32_t riid, void **ppvObj) override;        // +0 slot 0, 0x4f08a0 (+8 thunk 0x4f08df)
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }    // +0/+8 slot 1
    uint32_t Release() override { return rz::cRZUnknown::Release(); }  // +0/+8 slot 2

    uint32_t Archive(cIGZUnknown *object, cITSArchiveDesc *desc) override; // +8 slot 3, 0x4f00e0

    uint32_t ArchiveLot(cITSLotInfo *lotInfo, cITSArchiveDesc *desc);  // 0x4efd50
    uint32_t ArchiveSim(cIGZUnknown *outfit, cITSArchiveDesc *desc);  // 0x4efee0
    // 0x4f03c0: a path for a new archive in the application directory `dirId` (created when missing): `baseName` made
    // unique there, with the Sims2Pack extension.
    static cRZString __cdecl BuildArchivePath(uint32_t dirId, const cIGZString *baseName);
    static void __cdecl AddOwnedBusinessLotValuesToFamily(cITSFamily *family); // 0x54d850

    cITSCustomContentSupport *mCustomContentSupport = nullptr; // +0x0c
};

static_assert(offsetof(cTSArchiver, mCustomContentSupport) == 0x0c, "cTSArchiver: mCustomContentSupport at +0x0c");
static_assert(sizeof(cTSArchiver) == 0x10, "cTSArchiver: size 0x10");

extern "C" const uint8_t ts2_cTSArchiver_vftable;
extern "C" const uint8_t ts2_cTSArchiver_archiver_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSArchiver_vftable=??_7cTSArchiver@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiver_archiver_vftable=??_7cTSArchiver@@6BcITSArchiver@@@")
inline const void *cTSArchiver::OwnVTable() { return &ts2_cTSArchiver_vftable; }
inline const void *cTSArchiver::OwnArchiverVTable() { return &ts2_cTSArchiver_archiver_vftable; }

struct cTSArchiverAdapters {
    static cITSArchiver *__cdecl Create();
    static bool __fastcall QueryInterface(cTSArchiver *self, void *, uint32_t riid, void **ppvObj);
    static cTSArchiver *__fastcall DeletingDestruct(cTSArchiver *self, void *, uint32_t flags);
    static uint32_t __fastcall Archive(cITSArchiver *face, void *, cIGZUnknown *object, cITSArchiveDesc *desc);
    static uint32_t __fastcall ArchiveLot(cTSArchiver *self, void *, cITSLotInfo *lotInfo, cITSArchiveDesc *desc);
    static uint32_t __fastcall ArchiveSim(cTSArchiver *self, void *, cIGZUnknown *outfit, cITSArchiveDesc *desc);
    static void __cdecl AddOwnedBusinessLotValuesToFamily(cITSFamily *family);
};
