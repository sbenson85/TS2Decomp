#include "hook/hooks.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSCustomContentSupport.h"

namespace {

// The factory is the class's switch: registered by address with nTSSG::cDllCOMDirector (class 0xec59ab08), the only place
// the game makes one; the constructor (its only caller) is hooked too. With them on every service carries our vtables; the
// slots, the destructor and the deleting destructor have no entry: only the game's vtables reach their originals, trapped
// under Hooks.cTSCustomContentSupport_Construct=1 ("in_effect": "callers").
const HookSpec kHooks[] = {
    {"cTSCustomContentSupport_Create", 0x3989c0, 32, 0xdfab0c25, reinterpret_cast<void *>(&cTSCustomContentSupport::Create)},
    {"cTSCustomContentSupport_Construct", 0x38e0a0, 32, 0xe7ead2d9,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::Construct)},
    // Not a slot: slots 7, 9 and 14 call it, all ours.
    {"cTSCustomContentSupport_StateCode", 0x39cb80, 32, 0xdf4a57b7,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::StateCode)},
    // Below slots 8, 11, 24 and 29, which are ours too: reached only from code the trap above keeps from running.
    {"cTSCustomContentSupport_OpenSources", 0x395ec0, 32, 0xfddd5192,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::OpenSources)},
    {"cTSCustomContentSupport_InstallLot", 0x392880, 32, 0xfcfdcd2f,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::InstallLot)},
    {"cTSCustomContentSupport_InstallPackages", 0x392e70, 32, 0xc85cb457,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::InstallPackages)},
    {"cTSCustomContentSupport_CopySources", 0x393020, 32, 0xb236bef1,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CopySources)},
    {"cTSCustomContentSupport_CloseSources", 0x391310, 32, 0x6655f28a,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CloseSources)},
    {"cTSCustomContentSupport_GetInstallDirectory", 0x39be90, 32, 0x0df9a2af,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::GetInstallDirectory)},
    {"cTSCustomContentSupport_AnnounceImport", 0x39f080, 32, 0xd20370d6,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AnnounceImport)},
    {"cTSCustomContentSupport_AddObjectsToCatalog", 0x39f380, 32, 0xdc4ca555,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AddObjectsToCatalog)},
    {"cTSCustomContentSupport_HasPackage", 0x397490, 32, 0x5d9bb1a4,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::HasPackage)},
    {"cTSCustomContentSupport_RemoveObject", 0x397c50, 32, 0x43320697,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::RemoveObject)},
    // Below slots 4 and 12, which are ours too.
    {"cTSCustomContentSupport_CollectParts", 0x391350, 32, 0x274b589a,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CollectParts)},
    {"cTSCustomContentSupport_CollectRequirements", 0x39bf30, 32, 0x6ecb64e9,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CollectRequirements)},
    {"CustomContent_CollectOutfitPackages", 0x39c580, 32, 0x342c5604,
     reinterpret_cast<void *>(&custom_content::CollectOutfitPackages)},
    {"CustomContent_AddPackageOf", 0x398600, 32, 0x8e2585d6, reinterpret_cast<void *>(&custom_content::AddPackageOf)},
    {"CustomContent_ContentTypeOf", 0x39b200, 32, 0x76d1ee86, reinterpret_cast<void *>(&custom_content::ContentTypeOf)},
    {"CustomContent_ProductOfResource", 0xb61290, 32, 0x860332f0,
     reinterpret_cast<void *>(&custom_content::ProductOfResource)},
    {"CustomContent_FormatKey", 0x393190, 32, 0x0ef725c4, reinterpret_cast<void *>(&custom_content::FormatKey)},
    // Below slots 13 and 14, which are ours too.
    {"cTSCustomContentSupport_ExportSimPictures", 0x39a730, 32, 0x12ef5c04,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::ExportSimPictures)},
    {"cTSCustomContentSupport_WriteSimMetadata", 0x394dd0, 32, 0x2ee97b1b,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::WriteSimMetadata)},
    {"cTSCustomContentSupport_CollectUpload", 0x39bad0, 32, 0x10f1a2a7,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CollectUpload)},
    {"cTSCustomContentSupport_PackFamily", 0x3963a0, 32, 0xa18c6114,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::PackFamily)},
    {"cTSCustomContentSupport_PackPeople", 0x3966b0, 32, 0x0354a355,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::PackPeople)},
    {"cTSCustomContentSupport_CollectLotContents", 0x398a30, 32, 0x139fe98d,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CollectLotContents)},
    {"cTSCustomContentSupport_AddLotObjects", 0x399f20, 32, 0x33ac8277,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AddLotObjects)},
    {"cTSCustomContentSupport_AddObjectMaterials", 0x39a100, 32, 0x64ea62cc,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AddObjectMaterials)},
    {"cTSCustomContentSupport_AddGroupPackages", 0x38fb20, 32, 0x56d913d5,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AddGroupPackages)},
    {"cTSCustomContentSupport_AddResourcePackage", 0x38f9a0, 32, 0x49e9bd2a,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::AddResourcePackage)},
    {"cTSCustomContentSupport_WriteLotMetadata", 0x3931c0, 32, 0xb9cf1631,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::WriteLotMetadata)},
    {"CustomContent_GetAspirationTexts", 0x39ac00, 32, 0x8ba109f2,
     reinterpret_cast<void *>(&custom_content::GetAspirationTexts)},
    {"CustomContent_CollectCustomOutfitPackages", 0x39b480, 32, 0x2bcb8526,
     reinterpret_cast<void *>(&custom_content::CollectCustomOutfitPackages)},
    {"CustomContent_AddOverlayPackages", 0x38ff60, 32, 0xbbfa08fb,
     reinterpret_cast<void *>(&custom_content::AddOverlayPackages)},
    {"CustomContent_AddCustomPackageOf", 0x398720, 32, 0x12b63180,
     reinterpret_cast<void *>(&custom_content::AddCustomPackageOf)},
    {"CustomContent_GetBreedName", 0xb5ce90, 32, 0x8d300424, reinterpret_cast<void *>(&custom_content::GetBreedName)},
    // The pet bin's 0x603f51 and 0xb5fb70 call it too.
    {"CustomContent_BreedNamesKey", 0xb5e0c0, 32, 0x023dd5fe, reinterpret_cast<void *>(&custom_content::BreedNamesKey)},
    // The persist system (cITSPersistSystem) into a holder; 0x22cd5a and 0x68a0ad call it too.
    {"QueryPersistSystemInto", 0x22b0d7, 32, 0x2e95c32e, reinterpret_cast<void *>(&QueryServiceInto<0x056b906e, 0x9af5e924>)},
    // The vectors' code in the image calls these too.
    {"ContentRecord_Construct", 0x38ec20, 32, 0x3285c5ae,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::ConstructRecord)},
    {"ContentRecord_Copy", 0x38ea40, 32, 0x0d3c75e6, reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CopyRecord)},
    {"ContentRecord_Destroy", 0x38f6f0, 32, 0x9f67358e,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::DestroyRecord)},
    {"ContentImportFile_Copy", 0x38df40, 32, 0x5033f44c,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::CopyImportFile)},
    {"ContentImportFile_Destroy", 0x38f2e0, 32, 0xbc9b95ab,
     reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::DestroyImportFile)},
    // The web service into a holder.
    {"QueryWebServiceInto", 0x38dde0, 32, 0xa0fb6c04, reinterpret_cast<void *>(&QueryServiceInto<0x8bfc2f67, 0x0bfc2ed0>)},
    // The skin catalogue (nTSCASCore::cITSSkinCatalog) into a holder; 0x772048 and 0x772c2d call it too.
    {"QuerySkinCatalogServiceInto", 0x38ddb0, 32, 0xf8f89480, reinterpret_cast<void *>(&QueryServiceInto<0x4bcf1bb0, 0x0bcf1b58>)},
    // 0x7c4aa1, 0x7c5104 and 0x7c51ff call it too.
    {"cRZFileName_SameFile", 0x1c8850, 32, 0xe6eb62b9, reinterpret_cast<void *>(&cTSCustomContentSupportAdapters::SameFile)},
};
REGISTER_HOOKS(kHooks);

} // namespace
