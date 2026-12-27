#include "hook/hooks.h"
#include "ts/cTSPersistDBRecord.h"

namespace {

using A = cTSPersistDBRecordAdapters;

const HookSpec kHooks[] = {
    {"cTSPersistDBRecord_vf30", 0x1f0e50, 12, 0x9fe5573a, reinterpret_cast<void *>(&A::SetKeyGroup)},
    {"cTSPersistDBRecord_vf56_5", 0x1f08a0, 12, 0x0b1580b5, reinterpret_cast<void *>(&A::GetSerializableStream)},
    {"cTSPersistDBRecord_vf56_6", 0x1f0890, 12, 0xdf6ab09b, reinterpret_cast<void *>(&A::GetPersistDBRecord)},
    {"cTSPersistDBRecord_vf56_15", 0x1f0c20, 17, 0xbd49527d, reinterpret_cast<void *>(&A::GetDataLength)},
    {"cTSPersistDBRecord_vf56_16", 0x1f0ed0, 19, 0xb3aef341, reinterpret_cast<void *>(&A::SetDataPosition)},
    {"cTSPersistDBRecord_vf56_17", 0x1f0ab0, 17, 0xe97880d4, reinterpret_cast<void *>(&A::GetDataPosition)},
    {"cTSPersistDBRecord_vf60_13", 0x1f0df0, 18, 0x7da7552b, reinterpret_cast<void *>(&A::SeekAbsolute)},
    {"cTSPersistDBRecord_vf60_14", 0x1f0e10, 32, 0xe86ac27a, reinterpret_cast<void *>(&A::SeekRelative)},
    {"cTSPersistDBRecord_vf60_15", 0x1f0a70, 32, 0x09615591, reinterpret_cast<void *>(&A::QueryChild)},
    {"cTSPersistDBRecord_vf60_17", 0x1f0bf0, 17, 0x8bfeb181, reinterpret_cast<void *>(&A::TestHighFlags)},
    {"cTSPersistDBRecord_vf60_18", 0x1f0fa0, 32, 0xc9244fe1, reinterpret_cast<void *>(&A::SetHighFlags)},
    // Second batch. The shared_vf_* members (primary slots 29 and 31, cITSPersistDBRecord slots 25 and
    // 26, cIGZPersistDBRecord slot 16) are folded with unrelated classes and cannot be hooked.
    {"cTSPersistDBRecord_vf16_18", 0x1f0a33, 8, 0xad6a6c96, reinterpret_cast<void *>(&A::GetErrorIS)},
    {"cTSPersistDBRecord_vf32_13", 0x1f0a3b, 8, 0x9c8fbb75, reinterpret_cast<void *>(&A::GetErrorSS)},
    {"cTSPersistDBRecord_vf32_7", 0x1f0860, 12, 0xf4db7668, reinterpret_cast<void *>(&A::GetIStream)},
    {"cTSPersistDBRecord_vf32_10", 0x1f0a10, 27, 0xc4bb383f, reinterpret_cast<void *>(&A::GetData)},
    {"cTSPersistDBRecord_vf32_11", 0x1f09e0, 27, 0x5afe1c19, reinterpret_cast<void *>(&A::GetDataSize)},
    {"cTSPersistDBRecord_ITS_AddRef", 0x1f0805, 8, 0x2737563e, reinterpret_cast<void *>(&A::AddRefTS)},
    {"cTSPersistDBRecord_IGZ_AddRef", 0x1f080d, 8, 0x8939c466, reinterpret_cast<void *>(&A::AddRefGZ)},
    {"cTSPersistDBRecord_vf56_3", 0x1f0884, 8, 0xed553c2e, reinterpret_cast<void *>(&A::GetOStreamTS)},
    {"cTSPersistDBRecord_vf56_4", 0x1f086c, 8, 0x78f8435e, reinterpret_cast<void *>(&A::GetIStreamTS)},
    {"cTSPersistDBRecord_vf56_9", 0x1f0a2b, 8, 0x306fdc9a, reinterpret_cast<void *>(&A::GetDataTS)},
    {"cTSPersistDBRecord_vf56_10", 0x1f09fb, 8, 0x306fdc9a, reinterpret_cast<void *>(&A::GetDataSizeTS)},
    {"cTSPersistDBRecord_vf56_11", 0x1f0a60, 8, 0xcf85aa8e, reinterpret_cast<void *>(&A::GetRawData)},
    {"cTSPersistDBRecord_vf56_20", 0x1f0cd0, 32, 0x086cefc1, reinterpret_cast<void *>(&A::GetPaddedCString)},
    {"cTSPersistDBRecord_vf56_22", 0x1f0ef0, 32, 0x8a31207c, reinterpret_cast<void *>(&A::SetName)},
    {"cTSPersistDBRecord_vf56_23", 0x1f0ad0, 32, 0x61a24204, reinterpret_cast<void *>(&A::GetName)},
    {"cTSPersistDBRecord_GetKey", 0x1f0a68, 8, 0xc424acb5, reinterpret_cast<void *>(&A::GetKeyGZ)},
    {"cTSPersistDBRecord_SetKey", 0x1f0e7e, 8, 0x2987de62, reinterpret_cast<void *>(&A::SetKeyGZ)},
    {"cTSPersistDBRecord_Close", 0x1f07e0, 11, 0x9d196629, reinterpret_cast<void *>(&A::Close)},
    {"cTSPersistDBRecord_vf60_10", 0x1f0be0, 9, 0xec208890, reinterpret_cast<void *>(&A::GetSize)},
    {"cTSPersistDBRecord_vf60_12", 0x1f0aa0, 9, 0x6ed5cc23, reinterpret_cast<void *>(&A::GetPosition)},
    // Third batch: constructor, factory, destructor and the thunks into cRZSerializableStream. The
    // plain `jmp` thunks (GetVoid 0x1f0c10, SetByteOrder 0x1f0c40, Read 0x1f0cc0, Release 0x1f0dc0,
    // SetVoid 0x1f0fd0, Reset 0x1f1010, Write 0x1f1030) and the shared_vf_* ones (0x1f07f0, 0x1f07f5,
    // 0x1f07fd, 0x1f0880) cannot be hooked.
    {"cTSPersistDBRecord_Construct", 0x1f0690, 32, 0x0ad676ba, const_cast<uint8_t *>(&cTSPersistDBRecord_Constructor)},
    {"cTSPersistDBRecord_Create", 0x1f0900, 32, 0x52a691fb, reinterpret_cast<void *>(&cTSPersistDBRecord::Create)},
    {"cTSPersistDBRecord_vf21", 0x1f0740, 32, 0x026a5022, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSPersistDBRecord_vf16_21", 0x1f0733, 8, 0x3f62e993, reinterpret_cast<void *>(&A::DeletingDestructorIS)},
    {"cTSPersistDBRecord_vf56_21", 0x1f0820, 32, 0x53a484b7, reinterpret_cast<void *>(&A::Resize)},
    {"cTSPersistDBRecord_vf56_19", 0x1f08b0, 32, 0x4fd49bfd, reinterpret_cast<void *>(&A::Fill)},
    {"cTSPersistDBRecord_vf60_8", 0x1f0a50, 8, 0x7dbe05d8, reinterpret_cast<void *>(&A::ReadBytes)},
    {"cTSPersistDBRecord_vf16_22", 0x1f0c45, 8, 0x9cd186fa, reinterpret_cast<void *>(&A::SetByteOrderIS)},
    {"cTSPersistDBRecord_vf32_8", 0x1f0c4d, 8, 0x0d06fe27, reinterpret_cast<void *>(&A::SetByteOrderSS)},
    {"cTSPersistDBRecord_vf56_7", 0x1f0c55, 8, 0x2737563e, reinterpret_cast<void *>(&A::SetByteOrderTS)},
    {"cTSPersistDBRecord_QueryInterface", 0x1f0c60, 32, 0x2081a369, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSPersistDBRecord_QueryInterface_IS", 0x1f0c9d, 8, 0xc271f628, reinterpret_cast<void *>(&A::QueryInterfaceIS)},
    {"cTSPersistDBRecord_QueryInterface_SS", 0x1f0ca5, 8, 0x03bfd96a, reinterpret_cast<void *>(&A::QueryInterfaceSS)},
    {"cTSPersistDBRecord_QueryInterface_ITS", 0x1f0cad, 8, 0x799726ec, reinterpret_cast<void *>(&A::QueryInterfaceTS)},
    {"cTSPersistDBRecord_QueryInterface_IGZ", 0x1f0cb5, 8, 0x27b24c15, reinterpret_cast<void *>(&A::QueryInterfaceGZ)},
    {"cTSPersistDBRecord_Release_IS", 0x1f0dc5, 8, 0x9cd186fa, reinterpret_cast<void *>(&A::ReleaseIS)},
    {"cTSPersistDBRecord_Release_SS", 0x1f0dcd, 8, 0x0d06fe27, reinterpret_cast<void *>(&A::ReleaseSS)},
    {"cTSPersistDBRecord_Release_ITS", 0x1f0dd5, 8, 0x2737563e, reinterpret_cast<void *>(&A::ReleaseTS)},
    {"cTSPersistDBRecord_Release_IGZ", 0x1f0ddd, 8, 0x8939c466, reinterpret_cast<void *>(&A::ReleaseGZ)},
    {"cTSPersistDBRecord_vf60_9", 0x1f0e40, 8, 0x583b20ff, reinterpret_cast<void *>(&A::WriteBytes)},
    {"cTSPersistDBRecord_vf56_18", 0x1f0fd5, 8, 0x772e01a1, reinterpret_cast<void *>(&A::SetVoidTS)},
    {"cTSPersistDBRecord_vf56_14", 0x1f0fe0, 32, 0x63a7616f, reinterpret_cast<void *>(&A::SetDataSize)},
    {"cTSPersistDBRecord_vf16_23", 0x1f1015, 8, 0x9cd186fa, reinterpret_cast<void *>(&A::ResetIS)},
    {"cTSPersistDBRecord_vf32_9", 0x1f101d, 8, 0x0d06fe27, reinterpret_cast<void *>(&A::ResetSS)},
    {"cTSPersistDBRecord_vf56_8", 0x1f1025, 8, 0x2737563e, reinterpret_cast<void *>(&A::ResetTS)},
};
REGISTER_HOOKS(kHooks);

} // namespace
