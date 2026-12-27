#pragma once
#include "game/owned.h"

// Import address table slots owned as statics (milestone O, lane O-c; docs/subsystems/scenegraph.md, "Milestone O").
// The same call as ImportFunction (game/import.h), `call dword ptr [slot]`, through a named slot instead of game base +
// RVA:
//
//   ImportSlot<BOOL(WINAPI *)(HWND, LPRECT), &ts2_rva_d9a4a8>()(hwnd, &rect)   // GetWindowRect
//
// - Hooked builds: the symbol is the game's slot (tools/origsyms.py), so the game's loader-resolved import is called
//   and the differential test harness's fakes (tests/app_fixture.h, IatPatch, which write the game's slot) still apply.
// - Image-free programs: the program defines the slot, initialised with the function its own import table resolves
//   (standalone/owned_graphics.cpp, `= reinterpret_cast<void *>(::GetWindowRect)`).
//
// One declaration per slot, here, whichever class calls it; a class switching from ImportFunction to its slot adds the
// slot here and its definition to the image-free program that links it.
template <class Fn, void **Slot> __forceinline Fn ImportSlot() { return reinterpret_cast<Fn>(*Slot); }

// A named slot constant: `constexpr IatSlot kIatGetDC = &ts2_rva_d9a518;`, then ImportSlot<Fn, kIatGetDC>().
using IatSlot = void **;

// ADVAPI32
TS2_OWNED_STATIC(void *, d9a004); // InitializeSecurityDescriptor
TS2_OWNED_STATIC(void *, d9a008); // InitializeAcl
TS2_OWNED_STATIC(void *, d9a00c); // GetLengthSid
TS2_OWNED_STATIC(void *, d9a010); // FreeSid
TS2_OWNED_STATIC(void *, d9a014); // DuplicateToken
TS2_OWNED_STATIC(void *, d9a018); // AllocateAndInitializeSid
TS2_OWNED_STATIC(void *, d9a01c); // AddAccessAllowedAce
TS2_OWNED_STATIC(void *, d9a020); // AccessCheck
TS2_OWNED_STATIC(void *, d9a024); // RegSetValueExA
TS2_OWNED_STATIC(void *, d9a028); // RegOpenKeyExA
TS2_OWNED_STATIC(void *, d9a02c); // RegCloseKey
TS2_OWNED_STATIC(void *, d9a030); // RegCreateKeyExA
TS2_OWNED_STATIC(void *, d9a034); // SetSecurityDescriptorOwner
TS2_OWNED_STATIC(void *, d9a038); // SetSecurityDescriptorGroup
TS2_OWNED_STATIC(void *, d9a04c); // OpenThreadToken
TS2_OWNED_STATIC(void *, d9a050); // SetSecurityDescriptorDacl
TS2_OWNED_STATIC(void *, d9a054); // RegQueryValueExA
TS2_OWNED_STATIC(void *, d9a05c); // OpenProcessToken
TS2_OWNED_STATIC(void *, d9a060); // IsValidSecurityDescriptor
// AVIFIL32
TS2_OWNED_STATIC(void *, d9a068); // AVIStreamRelease
TS2_OWNED_STATIC(void *, d9a06c); // AVIStreamWrite
TS2_OWNED_STATIC(void *, d9a070); // AVIFileExit
TS2_OWNED_STATIC(void *, d9a074); // AVIFileRelease
TS2_OWNED_STATIC(void *, d9a078); // AVIFileOpenA
TS2_OWNED_STATIC(void *, d9a07c); // AVIFileInit
TS2_OWNED_STATIC(void *, d9a080); // AVIStreamSetFormat
TS2_OWNED_STATIC(void *, d9a084); // AVIFileCreateStreamA
// GDI32
TS2_OWNED_STATIC(void *, d9a094); // GetDIBits
TS2_OWNED_STATIC(void *, d9a098); // GetObjectA
TS2_OWNED_STATIC(void *, d9a09c); // CreateDIBSection
TS2_OWNED_STATIC(void *, d9a0a4); // CreateCompatibleBitmap
TS2_OWNED_STATIC(void *, d9a0a8); // DeleteObject
TS2_OWNED_STATIC(void *, d9a0ac); // CreateSolidBrush
TS2_OWNED_STATIC(void *, d9a0b0); // GetDCOrgEx
TS2_OWNED_STATIC(void *, d9a0b4); // GetClipBox
TS2_OWNED_STATIC(void *, d9a0b8); // DeleteDC
TS2_OWNED_STATIC(void *, d9a0bc); // CreateDCA
TS2_OWNED_STATIC(void *, d9a0c0); // GetDeviceCaps
TS2_OWNED_STATIC(void *, d9a0c4); // GetStockObject
// IMM32
TS2_OWNED_STATIC(void *, d9a0cc); // ImmGetContext
TS2_OWNED_STATIC(void *, d9a0d0); // ImmGetOpenStatus
TS2_OWNED_STATIC(void *, d9a0d4); // ImmNotifyIME
TS2_OWNED_STATIC(void *, d9a0d8); // ImmGetCandidateListW
TS2_OWNED_STATIC(void *, d9a0dc); // ImmSetCompositionStringW
TS2_OWNED_STATIC(void *, d9a0e0); // ImmGetCompositionStringW
TS2_OWNED_STATIC(void *, d9a0e4); // ImmReleaseContext
TS2_OWNED_STATIC(void *, d9a0e8); // ImmSetOpenStatus
// KERNEL32
TS2_OWNED_STATIC(void *, d9a0f0); // GlobalLock
TS2_OWNED_STATIC(void *, d9a0f4); // GlobalFree
TS2_OWNED_STATIC(void *, d9a0f8); // GlobalAlloc
TS2_OWNED_STATIC(void *, d9a100); // FindCloseChangeNotification
TS2_OWNED_STATIC(void *, d9a104); // FindFirstChangeNotificationA
TS2_OWNED_STATIC(void *, d9a108); // FindNextChangeNotification
TS2_OWNED_STATIC(void *, d9a10c); // SetEvent
TS2_OWNED_STATIC(void *, d9a110); // OutputDebugStringA
TS2_OWNED_STATIC(void *, d9a114); // GetModuleHandleA
TS2_OWNED_STATIC(void *, d9a118); // GetLastError
TS2_OWNED_STATIC(void *, d9a11c); // GetVersion
TS2_OWNED_STATIC(void *, d9a120); // FreeLibrary
TS2_OWNED_STATIC(void *, d9a124); // GetProcAddress
TS2_OWNED_STATIC(void *, d9a128); // LoadLibraryA
TS2_OWNED_STATIC(void *, d9a12c); // LoadLibraryW
TS2_OWNED_STATIC(void *, d9a130); // LocalFree
TS2_OWNED_STATIC(void *, d9a134); // FormatMessageA
TS2_OWNED_STATIC(void *, d9a138); // GetVersionExA
TS2_OWNED_STATIC(void *, d9a13c); // lstrcpyA
TS2_OWNED_STATIC(void *, d9a140); // SetLastError
TS2_OWNED_STATIC(void *, d9a144); // Sleep
TS2_OWNED_STATIC(void *, d9a148); // EnumResourceNamesA
TS2_OWNED_STATIC(void *, d9a14c); // SetThreadExecutionState
TS2_OWNED_STATIC(void *, d9a150); // GetLocaleInfoA
TS2_OWNED_STATIC(void *, d9a164); // GetEnvironmentVariableA
TS2_OWNED_STATIC(void *, d9a168); // SetEnvironmentVariableA
TS2_OWNED_STATIC(void *, d9a16c); // GetModuleFileNameA
TS2_OWNED_STATIC(void *, d9a17c); // CloseHandle
TS2_OWNED_STATIC(void *, d9a184); // WaitForSingleObject
TS2_OWNED_STATIC(void *, d9a188); // SleepEx
TS2_OWNED_STATIC(void *, d9a18c); // QueueUserAPC
TS2_OWNED_STATIC(void *, d9a190); // GetCurrentThread
TS2_OWNED_STATIC(void *, d9a194); // GetCurrentThreadId
TS2_OWNED_STATIC(void *, d9a198); // SetThreadPriority
TS2_OWNED_STATIC(void *, d9a19c); // GetThreadPriority
TS2_OWNED_STATIC(void *, d9a1a0); // GetExitCodeThread
TS2_OWNED_STATIC(void *, d9a1a4); // SuspendThread
TS2_OWNED_STATIC(void *, d9a1a8); // ResumeThread
TS2_OWNED_STATIC(void *, d9a1b4); // SetUnhandledExceptionFilter
TS2_OWNED_STATIC(void *, d9a1b8); // GetCurrentProcess
TS2_OWNED_STATIC(void *, d9a1bc); // GetCurrentProcessId
TS2_OWNED_STATIC(void *, d9a1c0); // TerminateProcess
TS2_OWNED_STATIC(void *, d9a1c4); // GetSystemInfo
TS2_OWNED_STATIC(void *, d9a1c8); // GetLocalTime
TS2_OWNED_STATIC(void *, d9a1cc); // VirtualQuery
TS2_OWNED_STATIC(void *, d9a1d0); // IsBadReadPtr
TS2_OWNED_STATIC(void *, d9a1d4); // IsBadWritePtr
TS2_OWNED_STATIC(void *, d9a1e4); // VirtualAlloc
TS2_OWNED_STATIC(void *, d9a1e8); // VirtualFree
TS2_OWNED_STATIC(void *, d9a1ec); // GetFullPathNameA
TS2_OWNED_STATIC(void *, d9a204); // GetFileAttributesA
TS2_OWNED_STATIC(void *, d9a220); // GetVolumeInformationA
TS2_OWNED_STATIC(void *, d9a23c); // GetDriveTypeA
TS2_OWNED_STATIC(void *, d9a244); // CreateEventA
TS2_OWNED_STATIC(void *, d9a248); // GetLogicalDriveStringsA
TS2_OWNED_STATIC(void *, d9a24c); // QueryPerformanceCounter
TS2_OWNED_STATIC(void *, d9a250); // QueryPerformanceFrequency
TS2_OWNED_STATIC(void *, d9a254); // SetPriorityClass
TS2_OWNED_STATIC(void *, d9a258); // GetPriorityClass
TS2_OWNED_STATIC(void *, d9a268); // VerSetConditionMask
TS2_OWNED_STATIC(void *, d9a26c); // GlobalMemoryStatusEx
TS2_OWNED_STATIC(void *, d9a270); // GetComputerNameA
TS2_OWNED_STATIC(void *, d9a274); // VerifyVersionInfoW
TS2_OWNED_STATIC(void *, d9a2a4); // GetSystemTimeAsFileTime
TS2_OWNED_STATIC(void *, d9a2d8); // ExitProcess
TS2_OWNED_STATIC(void *, d9a328); // GetModuleFileNameW
TS2_OWNED_STATIC(void *, d9a330); // GetTempPathW
TS2_OWNED_STATIC(void *, d9a34c); // GetUserDefaultLCID
TS2_OWNED_STATIC(void *, d9a398); // GetCommandLineW
TS2_OWNED_STATIC(void *, d9a3b0); // LockResource
TS2_OWNED_STATIC(void *, d9a3b4); // LoadResource
TS2_OWNED_STATIC(void *, d9a3b8); // SizeofResource
TS2_OWNED_STATIC(void *, d9a3bc); // FindResourceA
TS2_OWNED_STATIC(void *, d9a3c8); // CompareStringA
TS2_OWNED_STATIC(void *, d9a3d4); // WaitForMultipleObjects
TS2_OWNED_STATIC(void *, d9a3d8); // ResetEvent
TS2_OWNED_STATIC(void *, d9a3dc); // PulseEvent
TS2_OWNED_STATIC(void *, d9a3e0); // GetDiskFreeSpaceExA
TS2_OWNED_STATIC(void *, d9a3e4); // OpenEventA
TS2_OWNED_STATIC(void *, d9a3e8); // LocalAlloc
TS2_OWNED_STATIC(void *, d9a3ec); // CreateMutexA
TS2_OWNED_STATIC(void *, d9a3f0); // ReleaseMutex
TS2_OWNED_STATIC(void *, d9a424); // GlobalSize
TS2_OWNED_STATIC(void *, d9a428); // GlobalUnlock
TS2_OWNED_STATIC(void *, d9a42c); // GetProcessTimes
TS2_OWNED_STATIC(void *, d9a440); // GetWindowsDirectoryA
// MSVFW32
TS2_OWNED_STATIC(void *, d9a448); // ICClose
TS2_OWNED_STATIC(void *, d9a44c); // ICSendMessage
TS2_OWNED_STATIC(void *, d9a450); // ICSeqCompressFrameStart
TS2_OWNED_STATIC(void *, d9a454); // ICSeqCompressFrameEnd
TS2_OWNED_STATIC(void *, d9a458); // ICOpen
TS2_OWNED_STATIC(void *, d9a45c); // ICCompressorFree
TS2_OWNED_STATIC(void *, d9a460); // ICGetInfo
TS2_OWNED_STATIC(void *, d9a464); // ICSeqCompressFrame
// SHELL32
TS2_OWNED_STATIC(void *, d9a47c); // SHGetPathFromIDListA
TS2_OWNED_STATIC(void *, d9a480); // SHGetSpecialFolderLocation
TS2_OWNED_STATIC(void *, d9a488); // SHGetMalloc
// USER32
TS2_OWNED_STATIC(void *, d9a490); // CloseClipboard
TS2_OWNED_STATIC(void *, d9a494); // OpenClipboard
TS2_OWNED_STATIC(void *, d9a498); // SendMessageA
TS2_OWNED_STATIC(void *, d9a49c); // ScreenToClient
TS2_OWNED_STATIC(void *, d9a4a0); // IsIconic
TS2_OWNED_STATIC(void *, d9a4a4); // GetSystemMetrics
TS2_OWNED_STATIC(void *, d9a4a8); // GetWindowRect
TS2_OWNED_STATIC(void *, d9a4b0); // ShowCursor
TS2_OWNED_STATIC(void *, d9a4b4); // SetCursorPos
TS2_OWNED_STATIC(void *, d9a4b8); // RegisterClassA
TS2_OWNED_STATIC(void *, d9a4bc); // GetClassInfoA
TS2_OWNED_STATIC(void *, d9a4c0); // LoadCursorA
TS2_OWNED_STATIC(void *, d9a4c4); // LoadImageA
TS2_OWNED_STATIC(void *, d9a4c8); // CreateCursor
TS2_OWNED_STATIC(void *, d9a4cc); // LoadCursorFromFileA
TS2_OWNED_STATIC(void *, d9a4d0); // GetCursorPos
TS2_OWNED_STATIC(void *, d9a4d4); // GetCursorInfo
TS2_OWNED_STATIC(void *, d9a4d8); // ChangeClipboardChain
TS2_OWNED_STATIC(void *, d9a4dc); // MonitorFromPoint
TS2_OWNED_STATIC(void *, d9a4e0); // GetMonitorInfoA
TS2_OWNED_STATIC(void *, d9a4e4); // RegisterWindowMessageA
TS2_OWNED_STATIC(void *, d9a4e8); // IntersectRect
TS2_OWNED_STATIC(void *, d9a4ec); // OffsetRect
TS2_OWNED_STATIC(void *, d9a4f0); // SetClipboardViewer
TS2_OWNED_STATIC(void *, d9a4f4); // SetClipboardData
TS2_OWNED_STATIC(void *, d9a4f8); // GetClipboardData
TS2_OWNED_STATIC(void *, d9a4fc); // EmptyClipboard
TS2_OWNED_STATIC(void *, d9a500); // IsClipboardFormatAvailable
TS2_OWNED_STATIC(void *, d9a504); // CharUpperBuffA
TS2_OWNED_STATIC(void *, d9a508); // CharLowerBuffA
TS2_OWNED_STATIC(void *, d9a50c); // GetWindowPlacement
TS2_OWNED_STATIC(void *, d9a510); // SetWindowPos
TS2_OWNED_STATIC(void *, d9a514); // ReleaseDC
TS2_OWNED_STATIC(void *, d9a518); // GetDC
TS2_OWNED_STATIC(void *, d9a51c); // SystemParametersInfoA
TS2_OWNED_STATIC(void *, d9a520); // GetKeyboardLayout
TS2_OWNED_STATIC(void *, d9a524); // DefWindowProcA
TS2_OWNED_STATIC(void *, d9a528); // UnregisterClassA
TS2_OWNED_STATIC(void *, d9a52c); // RegisterClassExA
TS2_OWNED_STATIC(void *, d9a530); // CreateWindowExA
TS2_OWNED_STATIC(void *, d9a534); // DestroyWindow
TS2_OWNED_STATIC(void *, d9a538); // ShowWindow
TS2_OWNED_STATIC(void *, d9a53c); // MoveWindow
TS2_OWNED_STATIC(void *, d9a540); // IsZoomed
TS2_OWNED_STATIC(void *, d9a544); // GetActiveWindow
TS2_OWNED_STATIC(void *, d9a548); // GetAsyncKeyState
TS2_OWNED_STATIC(void *, d9a54c); // SetCapture
TS2_OWNED_STATIC(void *, d9a550); // ReleaseCapture
TS2_OWNED_STATIC(void *, d9a554); // SetTimer
TS2_OWNED_STATIC(void *, d9a558); // KillTimer
TS2_OWNED_STATIC(void *, d9a55c); // UpdateWindow
TS2_OWNED_STATIC(void *, d9a560); // SetActiveWindow
TS2_OWNED_STATIC(void *, d9a564); // EnumDisplaySettingsA
TS2_OWNED_STATIC(void *, d9a568); // MessageBoxA
TS2_OWNED_STATIC(void *, d9a570); // PostMessageA
TS2_OWNED_STATIC(void *, d9a574); // WaitMessage
TS2_OWNED_STATIC(void *, d9a578); // PeekMessageA
TS2_OWNED_STATIC(void *, d9a57c); // DispatchMessageA
TS2_OWNED_STATIC(void *, d9a580); // TranslateMessage
TS2_OWNED_STATIC(void *, d9a584); // GetIconInfo
TS2_OWNED_STATIC(void *, d9a588); // BeginPaint
TS2_OWNED_STATIC(void *, d9a58c); // EndPaint
TS2_OWNED_STATIC(void *, d9a590); // InvalidateRect
TS2_OWNED_STATIC(void *, d9a594); // ValidateRect
TS2_OWNED_STATIC(void *, d9a598); // SetWindowTextA
TS2_OWNED_STATIC(void *, d9a59c); // GetClientRect
TS2_OWNED_STATIC(void *, d9a5a0); // AdjustWindowRectEx
TS2_OWNED_STATIC(void *, d9a5a4); // GetKeyState
TS2_OWNED_STATIC(void *, d9a5a8); // CreateIconIndirect
TS2_OWNED_STATIC(void *, d9a5ac); // DestroyCursor
TS2_OWNED_STATIC(void *, d9a5b0); // SetCursor
TS2_OWNED_STATIC(void *, d9a5b4); // GetSysColorBrush
TS2_OWNED_STATIC(void *, d9a5b8); // GetSysColor
TS2_OWNED_STATIC(void *, d9a5bc); // wsprintfA
TS2_OWNED_STATIC(void *, d9a5c0); // GetWindowThreadProcessId
TS2_OWNED_STATIC(void *, d9a5c4); // IsWindow
TS2_OWNED_STATIC(void *, d9a5c8); // GetAncestor
TS2_OWNED_STATIC(void *, d9a5cc); // LoadIconA
TS2_OWNED_STATIC(void *, d9a5d0); // GetDesktopWindow
TS2_OWNED_STATIC(void *, d9a5d4); // SetWindowLongA
TS2_OWNED_STATIC(void *, d9a5d8); // GetWindowLongA
TS2_OWNED_STATIC(void *, d9a5dc); // FillRect
TS2_OWNED_STATIC(void *, d9a5e0); // ClientToScreen
// d3d9, ole32, steam_api, version
TS2_OWNED_STATIC(void *, d9a5e8); // GetFileVersionInfoA
TS2_OWNED_STATIC(void *, d9a5ec); // VerQueryValueA
TS2_OWNED_STATIC(void *, d9a5f0); // GetFileVersionInfoSizeA
TS2_OWNED_STATIC(void *, d9a6c8); // Direct3DCreate9
TS2_OWNED_STATIC(void *, d9a6d0); // CoCreateGuid
TS2_OWNED_STATIC(void *, d9a6d4); // CoInitialize
TS2_OWNED_STATIC(void *, d9a6d8); // StringFromGUID2
TS2_OWNED_STATIC(void *, d9a6e8); // CoUninitialize
TS2_OWNED_STATIC(void *, d9a6f8); // SteamAPI_RunCallbacks
TS2_OWNED_STATIC(void *, d9a6fc); // SteamAPI_RegisterCallback(callback, id), cdecl
TS2_OWNED_STATIC(void *, d9a700); // SteamInternal_ContextInit
TS2_OWNED_STATIC(void *, d9a708); // SteamAPI_Shutdown
TS2_OWNED_STATIC(void *, d9a70c); // SteamInternal_SteamAPI_Init
TS2_OWNED_STATIC(void *, d9a710); // SteamAPI_UnregisterCallback(callback), cdecl
// WS2_32
TS2_OWNED_STATIC(void *, d9a658); // getpeername
TS2_OWNED_STATIC(void *, d9a65c); // getsockname
TS2_OWNED_STATIC(void *, d9a660); // getsockopt
TS2_OWNED_STATIC(void *, d9a664); // connect
TS2_OWNED_STATIC(void *, d9a668); // ioctlsocket
TS2_OWNED_STATIC(void *, d9a66c); // listen
TS2_OWNED_STATIC(void *, d9a670); // WSAAsyncSelect
TS2_OWNED_STATIC(void *, d9a678); // shutdown
TS2_OWNED_STATIC(void *, d9a67c); // setsockopt
TS2_OWNED_STATIC(void *, d9a680); // send
TS2_OWNED_STATIC(void *, d9a684); // inet_ntoa
TS2_OWNED_STATIC(void *, d9a688); // WSAStartup
TS2_OWNED_STATIC(void *, d9a68c); // WSACleanup
TS2_OWNED_STATIC(void *, d9a690); // select
TS2_OWNED_STATIC(void *, d9a694); // bind
TS2_OWNED_STATIC(void *, d9a698); // accept
TS2_OWNED_STATIC(void *, d9a69c); // __WSAFDIsSet
TS2_OWNED_STATIC(void *, d9a6a0); // WSAGetLastError
TS2_OWNED_STATIC(void *, d9a6a4); // gethostname
TS2_OWNED_STATIC(void *, d9a6a8); // gethostbyname
TS2_OWNED_STATIC(void *, d9a6ac); // socket
TS2_OWNED_STATIC(void *, d9a6b0); // closesocket
TS2_OWNED_STATIC(void *, d9a6b4); // inet_addr
TS2_OWNED_STATIC(void *, d9a6b8); // recvfrom
TS2_OWNED_STATIC(void *, d9a6bc); // sendto
TS2_OWNED_STATIC(void *, d9a6c0); // recv
