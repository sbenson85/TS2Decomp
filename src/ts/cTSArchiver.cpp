#include "ts/cTSArchiver.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "game/vtable.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/cITSFamilyManager.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"

#include <cstring>

namespace {

constexpr int32_t kNeighborAttrFamilyId = 0x3d;

cITSLotInfo *LotFromHandle(uint32_t handle)
{
    cITSLotInfo *lot = nullptr;
    std::memcpy(&lot, &handle, sizeof(lot));
    return lot;
}

} // namespace

cITSArchiver *__cdecl cTSArchiver::Create()
{
    auto *obj = new cTSArchiver();
    return static_cast<cITSArchiver *>(obj);
}

cTSArchiver::~cTSArchiver()
{
    if (mCustomContentSupport != nullptr) mCustomContentSupport->Release();
}

bool cTSArchiver::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (ppvObj == nullptr) return false;
    if (riid != cITSArchiver::kIID) {
        return rz::cRZUnknown::QueryInterface(riid, ppvObj);
    }
    *ppvObj = static_cast<cITSArchiver *>(this);
    AddRef();
    return true;
}

uint32_t cTSArchiver::Archive(cIGZUnknown *object, cITSArchiveDesc *desc)
{
    if (object == nullptr) return 1;

    if (mCustomContentSupport == nullptr) {
        RZAutoRef serviceRef{};
        cIGZFrameWork *fw = RZFramework();
        if (fw != nullptr) {
            fw->GetSystemService(kCustomContentServiceId, kCustomContentIid, &serviceRef.mObject);
        }
        auto *svc = static_cast<cITSCustomContentSupport *>(serviceRef.mObject);
        cITSCustomContentSupport *prev = mCustomContentSupport;
        if (svc != prev) {
            if (svc != nullptr) svc->AddRef();
            mCustomContentSupport = svc;
            if (prev != nullptr) prev->Release();
        }
        serviceRef.ReleaseObject();
        if (mCustomContentSupport == nullptr) return 2;
    }

    void *lotRaw = nullptr;
    if (object->QueryInterface(kLotInfoIid, &lotRaw)) {
        auto *lotInfo = static_cast<cITSLotInfo *>(lotRaw);
        const uint32_t result = ArchiveLot(lotInfo, desc);
        if (lotInfo != nullptr) lotInfo->Release();
        return result;
    }

    void *outfitRaw = nullptr;
    uint32_t result = 3;
    if (object->QueryInterface(kSimOutfitDataIid, &outfitRaw)) {
        result = ArchiveSim(static_cast<cIGZUnknown *>(outfitRaw), desc);
    }
    if (outfitRaw != nullptr) static_cast<cIGZUnknown *>(outfitRaw)->Release();
    return result;
}

uint32_t cTSArchiver::ArchiveLot(cITSLotInfo *lotInfo, cITSArchiveDesc *desc)
{
    cITSGlobals *globals = TSGlobals();
    ifaces::cITSFamilyManager *familyMgr = globals->GetFamilyManager();
    int32_t savedFunds = 0;
    uint32_t savedLastSavedFunds = 0;
    auto *family = As<cITSFamily>(familyMgr->GetFamilyByLot(static_cast<uint32_t>(lotInfo->GetLotNumber())));
    if (family != nullptr) {
        family->AddRef();
        savedFunds = family->GetFunds();
        // GetField70 / SetField70: the funds as last saved (Lua GetLastSavedFunds).
        savedLastSavedFunds = family->GetField70();
        AddOwnedBusinessLotValuesToFamily(family);
    }

    uint32_t result = 5u;
    {
        cRZString archivePath = BuildArchivePath(kPackagedLotsDirId, static_cast<const cIGZString *>(lotInfo->GetBaseName()));
        const bool ok = mCustomContentSupport->InstallFile(lotInfo->GetBaseName(), &archivePath);
        result = ok ? 0u : 5u;

        if (family != nullptr) {
            family->SetFunds(savedFunds);
            family->SetField70(savedLastSavedFunds);
        }
        if (desc != nullptr && ok) {
            desc->SetString(kArchivePathKey, &archivePath);
        }
    }
    if (family != nullptr) family->Release();
    return result;
}

uint32_t cTSArchiver::ArchiveSim(cIGZUnknown *outfit, cITSArchiveDesc *desc)
{
    cRZString name("Sim");
    cRZString description;
    if (desc != nullptr) {
        if (!desc->GetString(kSimNameKey, &name)) desc->GetString(kSimFallbackNameKey, &name);
        desc->GetString(kSimDescriptionKey, &description);
    }

    cRZString archivePath = BuildArchivePath(kPackagedSimsDirId, &name);
    const bool ok = mCustomContentSupport->InstallSim(outfit, &archivePath, &description);
    if (desc != nullptr && ok) desc->SetString(kArchivePathKey, &archivePath);
    return ok ? 0 : 5;
}

cRZString __cdecl cTSArchiver::BuildArchivePath(uint32_t dirId, const cIGZString *baseName)
{
    cRZString dir;
    appinit::GetAppOptionText(dirId, &dir, 1, 0, -1);
    folders::EnsureDirectory(&dir);
    cRZFileName::NormaliseSeparators(&dir, '\\');

    cRZString name(*baseName);
    const cRZString extension(".Sims2Pack");
    cRZFileName::MakeUniqueName(&name, &dir, &extension);
    return cRZString(dir.mString + name.mString + extension.mString);
}

void __cdecl cTSArchiver::AddOwnedBusinessLotValuesToFamily(cITSFamily *family)
{
    if (family == nullptr) return;

    cITSGlobals *globals = TSGlobals();
    auto *neighborMgr = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *groupData = static_cast<cITSNeighborhoodGroupData *>(globals->GetUnidentified34());

    for (cITSLotInfo *lot = LotFromHandle(groupData->BeginIteration()); lot != nullptr;
         lot = LotFromHandle(groupData->Next())) {
        const int32_t ownerNeighborId = lot->GetUnidentified4C();
        if (ownerNeighborId == 0) continue;
        auto *owner = static_cast<cITSNeighbor *>(neighborMgr->GetNeighbor(ownerNeighborId, 1));
        if (owner == nullptr) continue;
        const int16_t ownerFamilyId = static_cast<int16_t>(owner->GetAttribute(kNeighborAttrFamilyId));
        if (static_cast<int32_t>(family->GetFamilyId()) != static_cast<int32_t>(ownerFamilyId)) continue;
        const int32_t lotNumber = lot->GetLotNumber();
        auto *nhood = static_cast<cITSNeighborhood *>(groupData->GetByKey(lotNumber));
        int32_t lotValue = 0;
        uint8_t flagA = 0;
        uint8_t flagB = 0;
        if (nhood->GetLotValue(lotNumber, &lotValue, &flagA, &flagB, 1) != 0) {
            const int32_t newFunds = family->GetFunds() + lotValue;
            family->SetFunds(newFunds);
            family->SetField70(static_cast<uint32_t>(newFunds));
        }
    }
}

cITSArchiver *__cdecl cTSArchiverAdapters::Create()
{
    return cTSArchiver::Create();
}

bool __fastcall cTSArchiverAdapters::QueryInterface(cTSArchiver *self, void *, uint32_t riid, void **ppvObj)
{
    return self->cTSArchiver::QueryInterface(riid, ppvObj);
}

cTSArchiver *__fastcall cTSArchiverAdapters::DeletingDestruct(cTSArchiver *self, void *, uint32_t flags)
{
    self->cTSArchiver::~cTSArchiver();
    if ((flags & 1u) != 0) ::operator delete(self, sizeof(cTSArchiver));
    return self;
}

uint32_t __fastcall cTSArchiverAdapters::Archive(cITSArchiver *face, void *, cIGZUnknown *object, cITSArchiveDesc *desc)
{
    return static_cast<cTSArchiver *>(face)->cTSArchiver::Archive(object, desc);
}

uint32_t __fastcall cTSArchiverAdapters::ArchiveLot(cTSArchiver *self, void *, cITSLotInfo *lotInfo,
                                                    cITSArchiveDesc *desc)
{
    return self->cTSArchiver::ArchiveLot(lotInfo, desc);
}

uint32_t __fastcall cTSArchiverAdapters::ArchiveSim(cTSArchiver *self, void *, cIGZUnknown *outfit,
                                                    cITSArchiveDesc *desc)
{
    return self->ArchiveSim(outfit, desc);
}

void __cdecl cTSArchiverAdapters::AddOwnedBusinessLotValuesToFamily(cITSFamily *family)
{
    cTSArchiver::AddOwnedBusinessLotValuesToFamily(family);
}
