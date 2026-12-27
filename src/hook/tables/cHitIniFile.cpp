#include "gz/cHitIniFile.h"
#include "hook/hooks.h"

namespace {

using Adapters = cHitIniFileAdapters;

const HookSpec kHooks[] = {
    {"cHitIniFile_Construct", 0xb2a8ec, 32, 0xf50bb69a, reinterpret_cast<void *>(&Adapters::Construct)},
    {"cHitIniFile_ConstructFromPath", 0xb2a876, 32, 0x0d7988b7, reinterpret_cast<void *>(&Adapters::ConstructFromPath)},
    {"cHitIniFile_ConstructFromResource", 0xb2a803, 32, 0xa63bbf1d, reinterpret_cast<void *>(&Adapters::ConstructFromResource)},
    {"cHitIniFile_Create", 0xb2a9d2, 32, 0xa2872a40, reinterpret_cast<void *>(&cHitIniFile::Create)},
    {"cHitIniFile_Destruct", 0xb2a958, 32, 0xbd63aa61, reinterpret_cast<void *>(&Adapters::Destruct)},
    {"cHitIniFile_DeletingDestructor", 0xb2a9b3, 31, 0x71849c06, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cHitIniFile_GetString", 0xb2ca72, 16, 0x4cf2c63b, reinterpret_cast<void *>(&Adapters::GetString)},
    {"cHitIniFile_ForEachKey", 0xb2ac7f, 16, 0xf4031049, reinterpret_cast<void *>(&Adapters::ForEachKey)},
    {"cHitIniFile_LoadFromResource", 0xb2cae7, 32, 0xdabdb9dc, reinterpret_cast<void *>(&Adapters::LoadFromResource)},
    {"cHitIniFile_LoadScriptsAndCreators", 0xb2ac97, 32, 0xab3aade3, reinterpret_cast<void *>(&Adapters::LoadScriptsAndCreators)},
    {"cHitIniFile_QueryInterface", 0xb2ca26, 32, 0x31c374ff, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cHitIniFile_Release", 0xb2ca8a, 27, 0xcb61f416, reinterpret_cast<void *>(&Adapters::Release)},
    {"cHitIniFile_LoadAll", 0xb2a9f3, 32, 0xff92b106, reinterpret_cast<void *>(&Adapters::LoadAll)},
    {"cHitIniFile_LoadDirectories", 0xb2b57a, 32, 0x777d1bfd, reinterpret_cast<void *>(&Adapters::LoadDirectories)},
    {"cHitIniFile_FaceForEachKey", 0xb2ac8f, 8, 0x17475e93, reinterpret_cast<void *>(&Adapters::FaceForEachKey)},
    {"cHitIniFile_OpenPath", 0xb2caa5, 32, 0x752dbb04, reinterpret_cast<void *>(&Adapters::OpenPath)},
    {"cHitIniFile_FaceGetString", 0xb2ca82, 8, 0x17475e93, reinterpret_cast<void *>(&Adapters::FaceGetString)},
    {"cHitIniFile_LoadPackedSegments", 0xb2ba2e, 32, 0x0b68dbac, reinterpret_cast<void *>(&Adapters::LoadPackedSegments)},
    {"cHitIniFile_LoadTrackFiles", 0xb2be3d, 32, 0xec99e1c8, reinterpret_cast<void *>(&Adapters::LoadTrackFiles)},
    {"cHitIniFile_LoadTrackResources", 0xb2baf3, 32, 0xf9208b96, reinterpret_cast<void *>(&Adapters::LoadTrackResources)},
    {"cHitIniFile_LoadTypeGroups", 0xb2b8b5, 32, 0xf9bfcec7, reinterpret_cast<void *>(&Adapters::LoadTypeGroups)},
    {"cHitIniFile_LoadDataSourceCreators", 0xb2b83e, 32, 0x3db1109f, reinterpret_cast<void *>(&Adapters::LoadDataSourceCreators)},
    {"cHitIniFile_LoadSoundCreators", 0xb2bc71, 32, 0x7ec4c7ee, reinterpret_cast<void *>(&Adapters::LoadSoundCreators)},
    {"cHitIniFile_LoadResourceFactories", 0xb2bb80, 32, 0x737835f5, reinterpret_cast<void *>(&Adapters::LoadResourceFactories)},
    {"cHitIniFile_AddPackedSegment", 0xb2c49b, 32, 0x99f54f7d, reinterpret_cast<void *>(&Adapters::AddPackedSegment)},
    {"cHitIniFile_AddDirectory", 0xb2c170, 32, 0x62cb5a75, reinterpret_cast<void *>(&Adapters::AddDirectory)},
    {"cHitIniFile_AddDirectoryTypes", 0xb2bf48, 32, 0x300bd5ea, reinterpret_cast<void *>(&Adapters::AddDirectoryTypes)},
    {"cHitIniFile_OpenDirectory", 0xb2c2a8, 32, 0x57604f6e, reinterpret_cast<void *>(&Adapters::OpenDirectory)},
    {"cHitIniFile_AddTrackFile", 0xb2c9f5, 32, 0xcafe9d89, reinterpret_cast<void *>(&Adapters::AddTrackFile)},
    {"cHitIniFile_AddTrackResource", 0xb2c86f, 32, 0x963b6526, reinterpret_cast<void *>(&Adapters::AddTrackResource)},
    {"cHitIniFile_FindSegment", 0xb2b157, 32, 0x7c184d64, reinterpret_cast<void *>(&Adapters::FindSegment)},
    {"cHitIniFile_CollectNumbered", 0xb2b374, 32, 0x74522468, reinterpret_cast<void *>(Adapters::kCollectNumbered)},
    {"cHitIniFile_AddDataSourceCreator", 0xb2b3d6, 32, 0x51d375f4, reinterpret_cast<void *>(Adapters::kAddDataSourceCreator)},
    {"cHitIniFile_AddDataSourceType", 0xb2b4b9, 32, 0xc6508e52, reinterpret_cast<void *>(Adapters::kAddDataSourceType)},
    {"cHitIniFile_ConfigureCreator", 0xb2b535, 32, 0x4b0b2644, reinterpret_cast<void *>(Adapters::kConfigureCreator)},
};
REGISTER_HOOKS(kHooks);

} // namespace
