// The Win32 import slots of game/import_slots.h that the application's own start calls through (the boot gate,
// docs/subsystems/startup.md): each holds the function the program's own import table resolves. The slots the graphics
// layer alone uses are in owned_graphics.cpp. The libraries beyond CMake's standard ones (imm32, vfw32, ws2_32) come with
// ts2core_noimage (CMakeLists.txt).
#include <winsock2.h>
#include <windows.h>
#include <imm.h>
#include <objbase.h>
#include <shlobj.h>
#include <vfw.h>

#include "game/import_slots.h"

// AVIFIL32
TS2_OWNED_STATIC(void *, d9a068) = reinterpret_cast<void *>(::AVIStreamRelease);
TS2_OWNED_STATIC(void *, d9a06c) = reinterpret_cast<void *>(::AVIStreamWrite);
TS2_OWNED_STATIC(void *, d9a070) = reinterpret_cast<void *>(::AVIFileExit);
TS2_OWNED_STATIC(void *, d9a074) = reinterpret_cast<void *>(::AVIFileRelease);
TS2_OWNED_STATIC(void *, d9a078) = reinterpret_cast<void *>(::AVIFileOpenA);
TS2_OWNED_STATIC(void *, d9a07c) = reinterpret_cast<void *>(::AVIFileInit);
TS2_OWNED_STATIC(void *, d9a080) = reinterpret_cast<void *>(::AVIStreamSetFormat);
TS2_OWNED_STATIC(void *, d9a084) = reinterpret_cast<void *>(::AVIFileCreateStreamA);

// GDI32
TS2_OWNED_STATIC(void *, d9a0c4) = reinterpret_cast<void *>(::GetStockObject);

// IMM32
TS2_OWNED_STATIC(void *, d9a0cc) = reinterpret_cast<void *>(::ImmGetContext);
TS2_OWNED_STATIC(void *, d9a0d0) = reinterpret_cast<void *>(::ImmGetOpenStatus);
TS2_OWNED_STATIC(void *, d9a0d4) = reinterpret_cast<void *>(::ImmNotifyIME);
TS2_OWNED_STATIC(void *, d9a0d8) = reinterpret_cast<void *>(::ImmGetCandidateListW);
TS2_OWNED_STATIC(void *, d9a0dc) = reinterpret_cast<void *>(::ImmSetCompositionStringW);
TS2_OWNED_STATIC(void *, d9a0e0) = reinterpret_cast<void *>(::ImmGetCompositionStringW);
TS2_OWNED_STATIC(void *, d9a0e4) = reinterpret_cast<void *>(::ImmReleaseContext);
TS2_OWNED_STATIC(void *, d9a0e8) = reinterpret_cast<void *>(::ImmSetOpenStatus);

// KERNEL32
TS2_OWNED_STATIC(void *, d9a0f0) = reinterpret_cast<void *>(::GlobalLock);
TS2_OWNED_STATIC(void *, d9a0f4) = reinterpret_cast<void *>(::GlobalFree);
TS2_OWNED_STATIC(void *, d9a0f8) = reinterpret_cast<void *>(::GlobalAlloc);
TS2_OWNED_STATIC(void *, d9a100) = reinterpret_cast<void *>(::FindCloseChangeNotification);
TS2_OWNED_STATIC(void *, d9a104) = reinterpret_cast<void *>(::FindFirstChangeNotificationA);
TS2_OWNED_STATIC(void *, d9a108) = reinterpret_cast<void *>(::FindNextChangeNotification);
TS2_OWNED_STATIC(void *, d9a23c) = reinterpret_cast<void *>(::GetDriveTypeA);
TS2_OWNED_STATIC(void *, d9a248) = reinterpret_cast<void *>(::GetLogicalDriveStringsA);
TS2_OWNED_STATIC(void *, d9a34c) = reinterpret_cast<void *>(::GetUserDefaultLCID);
TS2_OWNED_STATIC(void *, d9a3b0) = reinterpret_cast<void *>(::LockResource);
TS2_OWNED_STATIC(void *, d9a3b4) = reinterpret_cast<void *>(::LoadResource);
TS2_OWNED_STATIC(void *, d9a3b8) = reinterpret_cast<void *>(::SizeofResource);
TS2_OWNED_STATIC(void *, d9a3bc) = reinterpret_cast<void *>(::FindResourceA);
TS2_OWNED_STATIC(void *, d9a3c8) = reinterpret_cast<void *>(::CompareStringA);
TS2_OWNED_STATIC(void *, d9a3d4) = reinterpret_cast<void *>(::WaitForMultipleObjects);
TS2_OWNED_STATIC(void *, d9a3ec) = reinterpret_cast<void *>(::CreateMutexA);
TS2_OWNED_STATIC(void *, d9a3f0) = reinterpret_cast<void *>(::ReleaseMutex);
TS2_OWNED_STATIC(void *, d9a424) = reinterpret_cast<void *>(::GlobalSize);
TS2_OWNED_STATIC(void *, d9a428) = reinterpret_cast<void *>(::GlobalUnlock);
TS2_OWNED_STATIC(void *, d9a42c) = reinterpret_cast<void *>(::GetProcessTimes);
TS2_OWNED_STATIC(void *, d9a440) = reinterpret_cast<void *>(::GetWindowsDirectoryA);

// MSVFW32
TS2_OWNED_STATIC(void *, d9a448) = reinterpret_cast<void *>(::ICClose);
TS2_OWNED_STATIC(void *, d9a44c) = reinterpret_cast<void *>(::ICSendMessage);
TS2_OWNED_STATIC(void *, d9a450) = reinterpret_cast<void *>(::ICSeqCompressFrameStart);
TS2_OWNED_STATIC(void *, d9a454) = reinterpret_cast<void *>(::ICSeqCompressFrameEnd);
TS2_OWNED_STATIC(void *, d9a458) = reinterpret_cast<void *>(::ICOpen);
TS2_OWNED_STATIC(void *, d9a45c) = reinterpret_cast<void *>(::ICCompressorFree);
TS2_OWNED_STATIC(void *, d9a460) = reinterpret_cast<void *>(::ICGetInfo);
TS2_OWNED_STATIC(void *, d9a464) = reinterpret_cast<void *>(::ICSeqCompressFrame);

// SHELL32
TS2_OWNED_STATIC(void *, d9a47c) = reinterpret_cast<void *>(::SHGetPathFromIDListA);
TS2_OWNED_STATIC(void *, d9a480) = reinterpret_cast<void *>(::SHGetSpecialFolderLocation);
TS2_OWNED_STATIC(void *, d9a488) = reinterpret_cast<void *>(::SHGetMalloc);

// USER32
TS2_OWNED_STATIC(void *, d9a490) = reinterpret_cast<void *>(::CloseClipboard);
TS2_OWNED_STATIC(void *, d9a494) = reinterpret_cast<void *>(::OpenClipboard);
TS2_OWNED_STATIC(void *, d9a498) = reinterpret_cast<void *>(::SendMessageA);
TS2_OWNED_STATIC(void *, d9a4b8) = reinterpret_cast<void *>(::RegisterClassA);
TS2_OWNED_STATIC(void *, d9a4bc) = reinterpret_cast<void *>(::GetClassInfoA);
TS2_OWNED_STATIC(void *, d9a4c8) = reinterpret_cast<void *>(::CreateCursor);
TS2_OWNED_STATIC(void *, d9a4d8) = reinterpret_cast<void *>(::ChangeClipboardChain);
TS2_OWNED_STATIC(void *, d9a4dc) = reinterpret_cast<void *>(::MonitorFromPoint);
TS2_OWNED_STATIC(void *, d9a4e0) = reinterpret_cast<void *>(::GetMonitorInfoA);
TS2_OWNED_STATIC(void *, d9a4f0) = reinterpret_cast<void *>(::SetClipboardViewer);
TS2_OWNED_STATIC(void *, d9a4f4) = reinterpret_cast<void *>(::SetClipboardData);
TS2_OWNED_STATIC(void *, d9a4f8) = reinterpret_cast<void *>(::GetClipboardData);
TS2_OWNED_STATIC(void *, d9a4fc) = reinterpret_cast<void *>(::EmptyClipboard);
TS2_OWNED_STATIC(void *, d9a500) = reinterpret_cast<void *>(::IsClipboardFormatAvailable);
TS2_OWNED_STATIC(void *, d9a504) = reinterpret_cast<void *>(::CharUpperBuffA);
TS2_OWNED_STATIC(void *, d9a508) = reinterpret_cast<void *>(::CharLowerBuffA);
TS2_OWNED_STATIC(void *, d9a564) = reinterpret_cast<void *>(::EnumDisplaySettingsA);
TS2_OWNED_STATIC(void *, d9a5b4) = reinterpret_cast<void *>(::GetSysColorBrush);
TS2_OWNED_STATIC(void *, d9a5b8) = reinterpret_cast<void *>(::GetSysColor);

// WS2_32
TS2_OWNED_STATIC(void *, d9a658) = reinterpret_cast<void *>(::getpeername);
TS2_OWNED_STATIC(void *, d9a65c) = reinterpret_cast<void *>(::getsockname);
TS2_OWNED_STATIC(void *, d9a660) = reinterpret_cast<void *>(::getsockopt);
TS2_OWNED_STATIC(void *, d9a664) = reinterpret_cast<void *>(::connect);
TS2_OWNED_STATIC(void *, d9a668) = reinterpret_cast<void *>(::ioctlsocket);
TS2_OWNED_STATIC(void *, d9a66c) = reinterpret_cast<void *>(::listen);
TS2_OWNED_STATIC(void *, d9a670) = reinterpret_cast<void *>(::WSAAsyncSelect);
TS2_OWNED_STATIC(void *, d9a678) = reinterpret_cast<void *>(::shutdown);
TS2_OWNED_STATIC(void *, d9a67c) = reinterpret_cast<void *>(::setsockopt);
TS2_OWNED_STATIC(void *, d9a680) = reinterpret_cast<void *>(::send);
TS2_OWNED_STATIC(void *, d9a684) = reinterpret_cast<void *>(::inet_ntoa);
TS2_OWNED_STATIC(void *, d9a688) = reinterpret_cast<void *>(::WSAStartup);
TS2_OWNED_STATIC(void *, d9a68c) = reinterpret_cast<void *>(::WSACleanup);
TS2_OWNED_STATIC(void *, d9a690) = reinterpret_cast<void *>(::select);
TS2_OWNED_STATIC(void *, d9a694) = reinterpret_cast<void *>(::bind);
TS2_OWNED_STATIC(void *, d9a698) = reinterpret_cast<void *>(::accept);
TS2_OWNED_STATIC(void *, d9a69c) = reinterpret_cast<void *>(::__WSAFDIsSet);
TS2_OWNED_STATIC(void *, d9a6a0) = reinterpret_cast<void *>(::WSAGetLastError);
TS2_OWNED_STATIC(void *, d9a6a4) = reinterpret_cast<void *>(::gethostname);
TS2_OWNED_STATIC(void *, d9a6a8) = reinterpret_cast<void *>(::gethostbyname);
TS2_OWNED_STATIC(void *, d9a6ac) = reinterpret_cast<void *>(::socket);
TS2_OWNED_STATIC(void *, d9a6b0) = reinterpret_cast<void *>(::closesocket);
TS2_OWNED_STATIC(void *, d9a6b4) = reinterpret_cast<void *>(::inet_addr);
TS2_OWNED_STATIC(void *, d9a6b8) = reinterpret_cast<void *>(::recvfrom);
TS2_OWNED_STATIC(void *, d9a6bc) = reinterpret_cast<void *>(::sendto);
TS2_OWNED_STATIC(void *, d9a6c0) = reinterpret_cast<void *>(::recv);

// ole32
TS2_OWNED_STATIC(void *, d9a6d0) = reinterpret_cast<void *>(::CoCreateGuid);
