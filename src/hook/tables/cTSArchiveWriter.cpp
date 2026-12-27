// Sims2Pack archive writer and XML handler (standalone shape).
// Every creation site (cTSArchiveWriter creator 0xcca760 / ctor 0xcc8ac0, cTSArchiveXMLHandler ctor 0xcc8bd0),
// destructor, virtual slot adapter, and direct EA helper is hooked to ours.
#include "hook/hooks.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSArchiveXMLHandler.h"

namespace {

const HookSpec kHooks[] = {
    // cTSArchiveFileInfo / cTSArchiveWriterFileEntry & GUID helpers
    {"cTSArchiveFileInfo_Construct", 0xcc8810, 32, 0x5698d607,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::ConstructFileInfo)},
    {"cTSArchiveFileInfo_CopyConstruct", 0xcc85f0, 32, 0x8ffa0f5e,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::CopyConstructFileInfo)},
    {"cTSArchiveFileInfo_Destruct", 0xcc9700, 32, 0xd656dbb5,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::DestructFileInfo)},
    {"FormatArchiveGuid", 0xcca1f0, 32, 0x477ab344, reinterpret_cast<void *>(&FormatArchiveGuid)},
    {"ParseArchiveGuid", 0xccc2e0, 32, 0xb615487d, reinterpret_cast<void *>(&ParseArchiveGuid)},
    {"cTSArchiveWriterFileEntry_Construct", 0xcc80a0, 32, 0x479e7b8f,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::ConstructWriterEntry)},

    // cTSArchiveWriter
    {"cTSArchiveWriter_Create", 0xcca760, 32, 0xface057f, reinterpret_cast<void *>(&cTSArchiveWriterAdapters::Create)},
    {"cTSArchiveWriter_Construct", 0xcc8ac0, 32, 0x1f0440c0,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::Construct)},
    {"cTSArchiveWriter_Destruct", 0xcc9a90, 32, 0x5f7f87a0,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::Destruct)},
    {"cTSArchiveWriter_DeletingDestruct", 0xcc9d50, 32, 0x87cdca62,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::DeletingDestruct)},
    {"cTSArchiveWriter_QueryInterface", 0xccb620, 32, 0x962e5f59,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::QueryInterface)},
    {"cTSArchiveWriter_SetFileName", 0xccbff0, 32, 0xd776748a,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::SetFileName)},
    {"cTSArchiveWriter_SetType", 0xccc250, 18, 0x546b44cc,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::SetType)},
    {"cTSArchiveWriter_AddFile", 0xcc9e80, 32, 0x327fa015,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::AddFile)},
    {"cTSArchiveWriter_AddFileInfo", 0xcc9db0, 32, 0xbcff23ee,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::AddFileInfo)},
    {"cTSArchiveWriter_AddLocaleDescription", 0xcc9f30, 32, 0xaff7370b,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::AddLocaleDescription)},
    {"cTSArchiveWriter_AddRequiredPack", 0xcca090, 32, 0x159d3560,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::AddRequiredPack)},
    {"cTSArchiveWriter_SetGameVersion", 0xcca1c0, 32, 0xc1d3cda8,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::SetGameVersion)},
    {"cTSArchiveWriter_Write", 0xccbb20, 32, 0xd6f6e6e0, reinterpret_cast<void *>(&cTSArchiveWriterAdapters::Write)},
    {"cTSArchiveWriter_WriteHeader", 0xccc430, 32, 0x1d035b41,
     reinterpret_cast<void *>(&cTSArchiveWriterAdapters::WriteHeader)},

    // cTSArchiveXMLHandler
    {"cTSArchiveXMLHandler_XmlElement_Construct", 0xcc8120, 32, 0x3fbd5307,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::ConstructElement)},
    {"cTSArchiveXMLHandler_Construct", 0xcc8bd0, 32, 0x12820d01,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::Construct)},
    {"cTSArchiveXMLHandler_Destruct", 0xcc9b90, 32, 0xd2768f50,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::Destruct)},
    {"cTSArchiveXMLHandler_DeletingDestruct", 0xcc9d80, 32, 0x83735a88,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::DeletingDestruct)},
    {"cTSArchiveXMLHandler_QueryInterface", 0xccb650, 32, 0x6110a0f7,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::QueryInterface)},
    {"cTSArchiveXMLHandler_StartElement", 0xccb230, 32, 0xd22bf2f1,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::StartElement)},
    {"cTSArchiveXMLHandler_EndElement", 0xccada0, 32, 0x338d2fd1,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::EndElement)},
    {"cTSArchiveXMLHandler_CharacterData", 0xccace0, 32, 0x2f5ce3ed,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::CharacterData)},
    {"cTSArchiveXMLHandler_ResetCurrentFile", 0xccba00, 32, 0xd5db4633,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::ResetCurrentFile)},
    {"cTSArchiveXMLHandler_LookupTag", 0xccac60, 32, 0x936376fc,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::LookupTag)},
    {"cTSArchiveXMLHandler_GetAncestorTag", 0xccab00, 32, 0xec69bdc0,
     reinterpret_cast<void *>(&cTSArchiveXMLHandlerAdapters::GetAncestorTag)},
};
REGISTER_HOOKS(kHooks);

} // namespace
