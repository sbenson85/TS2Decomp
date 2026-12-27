#include "hook/hooks.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"

// The +4 face's adjustor thunks (0x9a2687, 0x1d3db4, 0x1d3f3b, 0x1d3b56, 0x9a27d5, 0x9a2b22, 0x1d4505, 0x99eaeb) and the
// folded AddRef (0x99f310) are not hooked: our tables hold our own thunks and AddRef.
namespace {

using A = cGZDBSegmentDirectoryFilesAdapters;

const HookSpec kHooks[] = {
    {"cGZDBSegmentDirectoryFiles_Constructor", 0x99e4c0, 32, 0xcb7c12ac, const_cast<uint8_t *>(&cGZDBSegmentDirectoryFiles_Constructor)},
    {"cGZDBSegmentDirectoryFiles_DeletingDestructor", 0x99ebf0, 32, 0x783740af, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cGZDBSegmentDirectoryFiles_QueryInterface", 0x9a2660, 32, 0x394feee8, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cGZDBSegmentDirectoryFiles_Release", 0x9a27b0, 32, 0xb032f85f, reinterpret_cast<void *>(&A::Release)},
    {"cGZDBSegmentDirectoryFiles_Init", 0x9a1de0, 12, 0xa8570f28, reinterpret_cast<void *>(&A::Init)},
    {"cGZDBSegmentDirectoryFiles_Shutdown", 0x9a2a60, 32, 0x2a754e8f, reinterpret_cast<void *>(&A::Shutdown)},
    {"cGZDBSegmentDirectoryFiles_Open", 0x9a1fc0, 32, 0x4d35af61, reinterpret_cast<void *>(&A::Open)},
    {"cGZDBSegmentDirectoryFiles_GetPath", 0x9a1b70, 31, 0xde001f8e, reinterpret_cast<void *>(&A::GetPath)},
    {"cGZDBSegmentDirectoryFiles_SetPath", 0x9a29c0, 32, 0x9696c909, reinterpret_cast<void *>(&A::SetPath)},
    {"cGZDBSegmentDirectoryFiles_CopyExtensionMap", 0x9a1bb0, 32, 0xe27177de, reinterpret_cast<void *>(&A::CopyExtensionMap)},
    {"cGZDBSegmentDirectoryFiles_AddExtension", 0x99ed70, 11, 0xf480bb04, reinterpret_cast<void *>(&A::AddExtension)},
    {"cGZDBSegmentDirectoryFiles_SetHexInstanceDigits", 0x9a28b0, 17, 0x52641cb0, reinterpret_cast<void *>(&A::SetHexInstanceDigits)},
    {"cGZDBSegmentDirectoryFiles_SetHashNameInstances", 0x9a28a0, 10, 0x7d15cb94, reinterpret_cast<void *>(&A::SetHashNameInstances)},
    {"cGZDBSegmentDirectoryFiles_GetFileName", 0x9a14a0, 32, 0x0b4049a7, reinterpret_cast<void *>(&A::GetFileName)},
    {"cGZDBSegmentDirectoryFiles_GetFilePath", 0x9a1520, 32, 0x2b96ac5e, reinterpret_cast<void *>(&A::GetFilePath)},
    {"cGZDBSegmentDirectoryFiles_KeyFromFileName", 0x9a15f0, 32, 0x425d92f5, reinterpret_cast<void *>(&A::KeyFromFileName)},
    {"cGZDBSegmentDirectoryFiles_IsResourceFileName", 0x9a1e80, 32, 0x71ddcce0, reinterpret_cast<void *>(&A::IsResourceFileName)},
    {"cGZDBSegmentDirectoryFiles_NewKey", 0x9a1100, 32, 0x8276ed09, reinterpret_cast<void *>(&A::NewKey)},
    {"cGZDBSegmentDirectoryFiles_GetFileNames", 0x9a0c80, 32, 0x82a4e9bd, reinterpret_cast<void *>(&A::GetFileNames)},
    {"cGZDBSegmentDirectoryFiles_SetKeyConverter", 0x9a2980, 32, 0xa47adb2b, reinterpret_cast<void *>(&A::SetKeyConverter)},
    {"cGZDBSegmentDirectoryFiles_SetAutoRefresh", 0x9a2920, 32, 0x0091b9ad, reinterpret_cast<void *>(&A::SetAutoRefresh)},
    {"cGZDBSegmentDirectoryFiles_Refresh", 0x9a00b0, 32, 0xc0bdb829, reinterpret_cast<void *>(&A::Refresh)},
    {"cGZDBSegmentDirectoryFiles_SetMatchInstanceOnly", 0x1d3ac0, 13, 0x0da43a8a, reinterpret_cast<void *>(&A::SetMatchInstanceOnly)},
    {"cGZDBSegmentDirectoryFiles_OpenRecordForWrite", 0x9a0990, 23, 0x1297c0da, reinterpret_cast<void *>(&A::OpenRecordForWrite)},
    {"cGZDBSegmentDirectoryFiles_OpenRecordFile", 0x9a2110, 32, 0x5822fb51, reinterpret_cast<void *>(&A::OpenRecordFile)},
    {"cGZDBSegmentDirectoryFiles_BuildKeyList", 0x99f360, 32, 0x6db02879, reinterpret_cast<void *>(&A::BuildKeyList)},
    {"cGZDBSegmentDirectoryFiles_FileChanged", 0x99ed80, 32, 0x0da820f8, reinterpret_cast<void *>(&A::FileChanged)},
    {"cGZDBSegmentDirectoryFiles_GetFileNameFromKey", 0x9a2fb0, 32, 0xa43b0550, reinterpret_cast<void *>(&A::GetFileNameFromKey)},
    {"cGZDBSegmentDirectoryFiles_GetFileNameAndExtension", 0x9a2fa0, 10, 0x360f3614, reinterpret_cast<void *>(&A::GetFileNameAndExtension)},
    // The +4 face's own slots.
    {"cGZDBSegmentDirectoryFiles_AutoOpen", 0x99f340, 19, 0xfb8e156d, reinterpret_cast<void *>(&A::AutoOpen)},
    {"cGZDBSegmentDirectoryFiles_IsOpen", 0x1d3df0, 8, 0x9c8ee2dc, reinterpret_cast<void *>(&A::IsOpen)},
    {"cGZDBSegmentDirectoryFiles_IsWritable", 0x1d3e00, 8, 0x053b410d, reinterpret_cast<void *>(&A::IsWritable)},
    {"cGZDBSegmentDirectoryFiles_Close", 0x99f980, 32, 0xe69b2e9d, reinterpret_cast<void *>(&A::Close)},
    {"cGZDBSegmentDirectoryFiles_SetSegmentID", 0x9a2a20, 25, 0x15fd3663, reinterpret_cast<void *>(&A::SetSegmentID)},
    {"cGZDBSegmentDirectoryFiles_Destroy", 0x9a0ee0, 20, 0x11144fbd, reinterpret_cast<void *>(&A::Destroy)},
    {"cGZDBSegmentDirectoryFiles_DoTestForRecord", 0x9a0bf0, 32, 0xb1daa45a, reinterpret_cast<void *>(&A::DoTestForRecord)},
    {"cGZDBSegmentDirectoryFiles_DoGetRecordSize", 0x9a0650, 32, 0x63fd9a60, reinterpret_cast<void *>(&A::DoGetRecordSize)},
    {"cGZDBSegmentDirectoryFiles_DoOpenRecord", 0x9a08e0, 32, 0x6ece9e0d, reinterpret_cast<void *>(&A::DoOpenRecord)},
    {"cGZDBSegmentDirectoryFiles_DoCreateNewRecord", 0x99ff20, 32, 0x993d8129, reinterpret_cast<void *>(&A::DoCreateNewRecord)},
    {"cGZDBSegmentDirectoryFiles_DoCloseRecord", 0x99fe80, 32, 0x268e4808, reinterpret_cast<void *>(&A::DoCloseRecord)},
    {"cGZDBSegmentDirectoryFiles_DoAbortRecord", 0x99fde0, 32, 0x268e4808, reinterpret_cast<void *>(&A::DoAbortRecord)},
    {"cGZDBSegmentDirectoryFiles_DoDeleteRecord", 0x99ff60, 32, 0x0fb5ad7a, reinterpret_cast<void *>(&A::DoDeleteRecord)},
    {"cGZDBSegmentDirectoryFiles_DoReadRecord", 0x9a09b0, 32, 0x482bf972, reinterpret_cast<void *>(&A::DoReadRecord)},
    {"cGZDBSegmentDirectoryFiles_DoGetRecordCount", 0x9a0630, 17, 0xebd8a0cf, reinterpret_cast<void *>(&A::DoGetRecordCount)},
    {"cGZDBSegmentDirectoryFiles_DoGetResourceKeyList", 0x9a0810, 32, 0x1c05e902, reinterpret_cast<void *>(&A::DoGetResourceKeyList)},
    {"cGZDBSegmentDirectoryFiles_DoGetRecordChangeID", 0x9a0520, 32, 0x8a55e634, reinterpret_cast<void *>(&A::DoGetRecordChangeID)},
    // Non-virtual helpers and callbacks.
    {"cGZDBSegmentDirectoryFiles_FindEntry", 0x9a0f00, 32, 0xbfe1e45c, MemberAddress<&cGZDBSegmentDirectoryFiles::FindEntry>()},
    {"cGZDBSegmentDirectoryFiles_EraseProbe", 0x9a1df0, 32, 0x3364974a, MemberAddress<&cGZDBSegmentDirectoryFiles::EraseProbe>()},
    {"cGZDBSegmentDirectoryFiles_VolumeStamp", 0x9a11c0, 32, 0x7a5672ce, reinterpret_cast<void *>(&cGZDBSegmentDirectoryFiles::VolumeStamp)},
    {"cGZDBSegmentDirectoryFiles_ClearFiles", 0x9a2f30, 32, 0xce401fa2, reinterpret_cast<void *>(&cGZDBSegmentDirectoryFiles::ClearFiles)},
    {"cGZDBSegmentDirectoryFiles_RemoveOpenRecord", 0x9a0d70, 32, 0xcae95bd2, MemberAddress(&DirFileEntry::RemoveOpenRecord)},
    {"cGZDBSegmentDirectoryFiles_StartRefreshTimer", 0x9a2b30, 32, 0x851640d6, MemberAddress<&cGZDBSegmentDirectoryFiles::StartRefreshTimer>()},
    {"cGZDBSegmentDirectoryFiles_RefreshCallback", 0x9a2b90, 9, 0x3db396d8, reinterpret_cast<void *>(&A::RefreshCallback)},
    {"cGZDBSegmentDirectoryFiles_AddRegisteredExtensions", 0x99fb10, 32, 0x588fb7c4, reinterpret_cast<void *>(&A::AddRegisteredExtensions)},
    {"DirFileEntry_Destruct", 0x99e7b0, 32, 0x72a63429, reinterpret_cast<void *>(&A::DestructDirFileEntry)},
    {"DirFileEntry_CopyConstruct", 0x99e2c0, 32, 0x42df11de, reinterpret_cast<void *>(&A::CopyDirFileEntry)},
    {"DirFileEntry_ConstructFromName", 0x99e3e0, 32, 0x2671f9f3, reinterpret_cast<void *>(&A::ConstructDirFileEntry)},
};
REGISTER_HOOKS(kHooks);

} // namespace
