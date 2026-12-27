#pragma once
// cTSDataImporterExporter: reads a data import / export context out of a package and carries its containers' import and
// export. 8 bytes: the vtable (0xeb9ddc, 7 slots) and the count. RVAs 1.18.0.187. Lane 261226i.
//
// Made only by the class factory 0xcd7740 (class 0x4db5c310, cTSCommonCOMDirector's). Its table is stored by the constructor
// and the destructor alone, so every slot is ours in effect through the factory.
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>

class cITSDataImportExportContext; // ts/cTSFamilyDataImportExportContext.h

// cITSDataImporterExporter (interface id 0x6db5bf23): what the lot, family and neighborhood packages are read and written
// with (cTSLotCatalog, cTSGameStateController). The context's objects are cITSDataContainers.
class cITSDataImporterExporter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6db5bf23;

    // The context of class `classId` that `segment` holds, as its interface `iid`: the persist system's resource when it can
    // read it, else a new, empty one. False when the segment has none.
    virtual bool ReadRecord(cIGZUnknown *segment, uint32_t classId, uint32_t iid, void **out) = 0; // 3
    // Every container takes its data from the context; false when one of them fails (the others still run).
    virtual bool Import(cITSDataImportExportContext *context) = 0; // 4
    // Every container puts its data into the context, which is then saved to the segment it holds, if any.
    virtual bool Export(cITSDataImportExportContext *context) = 0; // 5
};

class cTSDataImporterExporter : public cITSDataImporterExporter {
public:
    static constexpr uint32_t kClassId = 0x4db5c310;
    static constexpr uint32_t kVTable = 0xeb9ddc; // the game's

    static cITSDataImporterExporter *__cdecl Create(); // 0xcd7740

    cTSDataImporterExporter(); // 0xcd7590
    cTSDataImporterExporter(const cTSDataImporterExporter &) = delete;
    cTSDataImporterExporter &operator=(const cTSDataImporterExporter &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // 0, 0xcd79e0
    uint32_t AddRef() override { return ++mRefCount; }       // 1 (folded 0x148fb0)
    uint32_t Release() override;                             // 2 (folded 0x1be540)

    // cITSDataImporterExporter
    bool ReadRecord(cIGZUnknown *segment, uint32_t classId, uint32_t iid, void **out) override; // 3, 0xcd7870
    bool Import(cITSDataImportExportContext *context) override;                                  // 4, 0xcd7770
    bool Export(cITSDataImportExportContext *context) override;                                  // 5, 0xcd75d0
    virtual ~cTSDataImporterExporter(); // 6: 0xcd75a0; deleting 0xcd75b0

private:
    uint32_t mRefCount = 0; // +4

    static void CheckLayout();
};
static_assert(sizeof(cTSDataImporterExporter) == 8, "what its deleting destructor frees");
