// cTSDataImporterExporter: see cTSDataImporterExporter.h.
#include "ts/cTSDataImporterExporter.h"

#include "game/vtable.h" // As
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cITSDataContainer.h"
#include "ts/cTSFamilyDataImportExportContext.h" // cITSDataImportExportContext
#include "ts/cTSPersistDBSegmentT.h"             // cITSPersistDBSegment
#include "ts/cTSPersistSystem.h"

void cTSDataImporterExporter::CheckLayout()
{
    static_assert(offsetof(cTSDataImporterExporter, mRefCount) == 4);
}

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kContextInstance = 1; // a package's one context of a class, in the package's own group

cITSPersistSystem *GetPersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// The package itself, of the segment object around it.
cIGZPersistDBSegment *PackageOf(cITSPersistDBSegment &segment)
{
    return static_cast<cIGZPersistDBSegment *>(segment.GetPersistDBSegment());
}

// The context's objects, cITSDataContainers; an entry may be null.
ServicePointerVector ContainersOf(cITSDataImportExportContext &context)
{
    ServicePointerVector containers;
    context.CopyObjects(&containers);
    return containers;
}

} // namespace

cTSDataImporterExporter::cTSDataImporterExporter() = default;
cTSDataImporterExporter::~cTSDataImporterExporter() = default;

cITSDataImporterExporter *__cdecl cTSDataImporterExporter::Create()
{
    return new cTSDataImporterExporter;
}

bool cTSDataImporterExporter::QueryInterface(uint32_t riid, void **out)
{
    if (!out || (riid != kUnknownIid && riid != kIid)) return false;
    *out = static_cast<cITSDataImporterExporter *>(this);
    AddRef();
    return true;
}

// The last reference is not counted down: the object goes with its count as it is.
uint32_t cTSDataImporterExporter::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSDataImporterExporter::ReadRecord(cIGZUnknown *segment, uint32_t classId, uint32_t iid, void **out)
{
    cRZAutoRefCount<cITSPersistDBSegment> package;
    if (!segment || !segment->QueryInterface(cITSPersistDBSegment::kIid, package.AsPPVoid())) return false;

    const cGZPersistResourceKey key{classId, package->GetSegmentGroup(), kContextInstance, 0};
    if (!PackageOf(*package.Get())->TestForRecord(key)) return false;

    cRZAutoRefCount<cITSDataImportExportContext> context;
    cITSPersistSystem *const persist = GetPersistSystem();
    bool succeeded = persist && static_cast<uint8_t>(persist->GetResource(&key.type, cITSDataImportExportContext::kIid,
                                                                         context.AsPPVoid(), 0, 0));
    if (!succeeded) GZCOM()->GetClassObject(classId, cITSDataImportExportContext::kIid, context.AsPPVoid());
    if (context) {
        context->AsPersistResource()->SetKey(key);
        context->SetHeld(segment);
        context->SetContextGroup(package->GetSegmentGroup());
        succeeded = context->QueryInterface(iid, out);
    }
    return succeeded;
}

bool cTSDataImporterExporter::Import(cITSDataImportExportContext *context)
{
    if (!context) return false;
    auto *const source = As<ifaces::cITSDataImportExportContext>(context);
    bool succeeded = true;
    for (void *const container : ContainersOf(*context))
        if (container) succeeded &= static_cast<cITSDataContainer *>(container)->Import(source);
    return succeeded;
}

bool cTSDataImporterExporter::Export(cITSDataImportExportContext *context)
{
    if (!context) return false;
    auto *const target = As<ifaces::cITSDataImportExportContext>(context);
    // Taken once: what the containers add to the context below are not asked themselves.
    const ServicePointerVector containers = ContainersOf(*context);

    // Again until no container has anything new that it refers to.
    bool collected;
    do {
        collected = false;
        for (void *const container : containers)
            if (container) collected |= static_cast<cITSDataContainer *>(container)->CollectReferenced(target);
    } while (collected);

    bool succeeded = true;
    for (void *const container : containers)
        if (container) succeeded &= static_cast<cITSDataContainer *>(container)->Export(target);

    if (cITSPersistSystem *const persist = GetPersistSystem()) {
        cRZAutoRefCount<cITSPersistDBSegment> package;
        if (context->QueryHeld(cITSPersistDBSegment::kIid, package.AsPPVoid())) {
            cGZPersistResourceKey key = context->AsPersistResource()->GetKey();
            key.type = context->GetClassId();
            key.group = package->GetSegmentGroup();
            key.instance = kContextInstance;
            context->AsPersistResource()->SetKey(key);
            succeeded &= persist->SaveResource(context->AsPersistResource(), package->GetPersistDBSegment()) != 0;
        }
    }
    return succeeded;
}
