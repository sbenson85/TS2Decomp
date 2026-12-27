// Sims2Pack archive reader (standalone shape).
// Every creation site (creator 0xcca700 / ctor 0xcc8920), destructor, own virtual slot adapter, and direct EA helper
// is hooked to ours. Folded cross-family slots (0x148fb0 AddRef, 0x142840 GetFileName, 0x23eec0 GetType) are
// implemented natively in cTSArchiveReader's compiler-emitted vtable and never hooked here.
#include "hook/hooks.h"
#include "ts/cTSArchiveReader.h"

namespace {

const HookSpec kHooks[] = {
    // Creation & lifecycle
    {"cTSArchiveReader_Create", 0xcca700, 32, 0xf9b3277f,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::Create)},
    {"cTSArchiveReader_Construct", 0xcc8920, 32, 0x3a350789,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::Construct)},
    {"cTSArchiveReader_Destruct", 0xcc98a0, 32, 0x124cf65e,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::Destruct)},
    {"cTSArchiveReader_DeletingDestruct", 0xcc9d20, 32, 0x83a54583,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::DeletingDestruct)},

    // Virtual slots
    {"cTSArchiveReader_QueryInterface", 0xccb5f0, 32, 0xf718a60d,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::QueryInterface)},
    {"cTSArchiveReader_Release", 0xccb9e0, 23, 0xdcf9ef28,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::Release)},
    {"cTSArchiveReader_SetFileName", 0xccbee0, 32, 0xa90bf7a8,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::SetFileName)},
    {"cTSArchiveReader_SetLanguage", 0xccc270, 32, 0xf1e0e3b8,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::SetLanguage)},
    {"cTSArchiveReader_GetFileCount", 0xcca8b0, 32, 0x0af0eb55,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetFileCount)},
    {"cTSArchiveReader_GetFileDetails", 0xccaa00, 32, 0x5aa38fde,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetFileDetails)},
    {"cTSArchiveReader_GetFileInfo", 0xcca8f0, 32, 0x1f305b6a,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetFileInfo)},
    {"cTSArchiveReader_GetRequiredPackCount", 0xccab60, 32, 0x756287bc,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetRequiredPackCount)},
    {"cTSArchiveReader_GetRequiredPack", 0xccab90, 32, 0xd8e0d2e6,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetRequiredPack)},
    {"cTSArchiveReader_GetGameVersionCount", 0xccabe0, 32, 0xbc7ba6b5,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetGameVersionCount)},
    {"cTSArchiveReader_GetGameVersion", 0xccac10, 32, 0x7f75e8ae,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetGameVersion)},
    {"cTSArchiveReader_GetCodeVersion", 0xccab40, 24, 0xd0280ab0,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetCodeVersion)},
    {"cTSArchiveReader_GetArchiveVersion", 0xcca7e0, 24, 0x5bd0ea7e,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetArchiveVersion)},
    {"cTSArchiveReader_SetDestinationDirectory", 0xccb6e0, 32, 0x50f49fc0,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::SetDestinationDirectory)},
    {"cTSArchiveReader_ExtractAllFiles", 0xcca330, 32, 0xa6d40943,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::ExtractAllFiles)},
    {"cTSArchiveReader_ExtractFile", 0xcca590, 32, 0x4edf8d22,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::ExtractFile)},
    {"cTSArchiveReader_WriteHeaderToFile", 0xccbe00, 32, 0xa7b6c211,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::WriteHeaderToFile)},

    // Direct non-virtual helpers
    {"cTSArchiveReader_ReadHeader", 0xccb300, 32, 0xfb1058ed,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::ReadHeader)},
    {"cTSArchiveReader_ExtractFileToPath", 0xcca220, 32, 0xe137370a,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::ExtractFileToPath)},
    {"cTSArchiveFileInfo_GetBaseFileName", 0xcca800, 32, 0x62f20159,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::GetFileBaseName)},
    {"cTSArchiveFileInfo_HasGuid", 0xccb2b0, 32, 0x0ad3192b,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::FileHasGuid)},
    {"cTSArchiveXMLHandler_AttachToParser", 0xccb930, 32, 0x8305bb64,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::AttachXmlHandler)},
    {"cTSArchiveXMLHandler_SetLanguage", 0xccc2a0, 32, 0x052d6150,
     reinterpret_cast<void *>(&cTSArchiveReaderAdapters::SetXmlHandlerLanguage)},
};
REGISTER_HOOKS(kHooks);

} // namespace
