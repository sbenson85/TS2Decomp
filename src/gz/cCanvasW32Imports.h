#pragma once
// The Win32 functions cCanvasW32 (src/gz/cCanvasW32.cpp, src/gz/cCanvasW32Proc.cpp) calls, each through the game's import
// address table slot, as the original's calls are (`call dword ptr [slot]`): iat::GetWindowRect(window, &rect) reads
// like the Win32 call it is.
//
// Why the slot and not ::GetWindowRect: in hooked builds the slot is the game's (game/import_slots.h), so the
// differential test's fakes (tests/gz_canvas_w32.cpp, tests/impfx.h, which patch the game's slots by import name) see
// our calls exactly as they see the original's; a direct call would bypass them. An image-free program defines each
// slot from its own import (standalone/owned_graphics.cpp), so there the same call is the plain Win32 one.
//
// Include after <windows.h>. Names follow the Win32 macros (GetWindowLong is GetWindowLongA here as there).
#include "game/import_slots.h"

namespace nGZGraphic4 {
namespace iat {

// USER32
inline BOOL GetWindowRect(HWND window, RECT *rect) { return ImportSlot<decltype(&::GetWindowRect), &ts2_rva_d9a4a8>()(window, rect); }
inline BOOL GetClientRect(HWND window, RECT *rect) { return ImportSlot<decltype(&::GetClientRect), &ts2_rva_d9a59c>()(window, rect); }
inline BOOL SetWindowPos(HWND window, HWND after, int x, int y, int width, int height, UINT flags)
{
    return ImportSlot<decltype(&::SetWindowPos), &ts2_rva_d9a510>()(window, after, x, y, width, height, flags);
}
inline BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint)
{
    return ImportSlot<decltype(&::MoveWindow), &ts2_rva_d9a53c>()(window, x, y, width, height, repaint);
}
inline LONG GetWindowLong(HWND window, int index) { return ImportSlot<decltype(&::GetWindowLong), &ts2_rva_d9a5d8>()(window, index); }
inline LONG SetWindowLong(HWND window, int index, LONG value)
{
    return ImportSlot<decltype(&::SetWindowLong), &ts2_rva_d9a5d4>()(window, index, value);
}
inline BOOL ShowWindow(HWND window, int command) { return ImportSlot<decltype(&::ShowWindow), &ts2_rva_d9a538>()(window, command); }
inline HWND GetDesktopWindow() { return ImportSlot<decltype(&::GetDesktopWindow), &ts2_rva_d9a5d0>()(); }
inline HWND GetActiveWindow() { return ImportSlot<decltype(&::GetActiveWindow), &ts2_rva_d9a544>()(); }
inline HWND SetActiveWindow(HWND window) { return ImportSlot<decltype(&::SetActiveWindow), &ts2_rva_d9a560>()(window); }
inline HWND GetAncestor(HWND window, UINT flags) { return ImportSlot<decltype(&::GetAncestor), &ts2_rva_d9a5c8>()(window, flags); }
inline BOOL IsIconic(HWND window) { return ImportSlot<decltype(&::IsIconic), &ts2_rva_d9a4a0>()(window); }
inline BOOL IsZoomed(HWND window) { return ImportSlot<decltype(&::IsZoomed), &ts2_rva_d9a540>()(window); }
inline BOOL ValidateRect(HWND window, const RECT *rect) { return ImportSlot<decltype(&::ValidateRect), &ts2_rva_d9a594>()(window, rect); }
inline BOOL InvalidateRect(HWND window, const RECT *rect, BOOL erase)
{
    return ImportSlot<decltype(&::InvalidateRect), &ts2_rva_d9a590>()(window, rect, erase);
}
inline BOOL UpdateWindow(HWND window) { return ImportSlot<decltype(&::UpdateWindow), &ts2_rva_d9a55c>()(window); }
inline BOOL SetWindowText(HWND window, const char *text) { return ImportSlot<decltype(&::SetWindowText), &ts2_rva_d9a598>()(window, text); }
inline BOOL ClientToScreen(HWND window, POINT *point) { return ImportSlot<decltype(&::ClientToScreen), &ts2_rva_d9a5e0>()(window, point); }
inline BOOL ScreenToClient(HWND window, POINT *point) { return ImportSlot<decltype(&::ScreenToClient), &ts2_rva_d9a49c>()(window, point); }
inline BOOL AdjustWindowRectEx(RECT *rect, DWORD style, BOOL menu, DWORD exStyle)
{
    return ImportSlot<decltype(&::AdjustWindowRectEx), &ts2_rva_d9a5a0>()(rect, style, menu, exStyle);
}
inline BOOL SystemParametersInfo(UINT action, UINT param, void *data, UINT winIni)
{
    return ImportSlot<decltype(&::SystemParametersInfo), &ts2_rva_d9a51c>()(action, param, data, winIni);
}
inline int FillRect(HDC dc, const RECT *rect, HBRUSH brush) { return ImportSlot<decltype(&::FillRect), &ts2_rva_d9a5dc>()(dc, rect, brush); }
inline HDC GetDC(HWND window) { return ImportSlot<decltype(&::GetDC), &ts2_rva_d9a518>()(window); }
inline int ReleaseDC(HWND window, HDC dc) { return ImportSlot<decltype(&::ReleaseDC), &ts2_rva_d9a514>()(window, dc); }
inline HDC BeginPaint(HWND window, PAINTSTRUCT *paint) { return ImportSlot<decltype(&::BeginPaint), &ts2_rva_d9a588>()(window, paint); }
inline BOOL EndPaint(HWND window, const PAINTSTRUCT *paint) { return ImportSlot<decltype(&::EndPaint), &ts2_rva_d9a58c>()(window, paint); }
inline HKL GetKeyboardLayout(DWORD thread) { return ImportSlot<decltype(&::GetKeyboardLayout), &ts2_rva_d9a520>()(thread); }
inline SHORT GetAsyncKeyState(int key) { return ImportSlot<decltype(&::GetAsyncKeyState), &ts2_rva_d9a548>()(key); }
inline HWND SetCapture(HWND window) { return ImportSlot<decltype(&::SetCapture), &ts2_rva_d9a54c>()(window); }
inline BOOL ReleaseCapture() { return ImportSlot<decltype(&::ReleaseCapture), &ts2_rva_d9a550>()(); }
inline ATOM RegisterClassEx(const WNDCLASSEXA *windowClass)
{
    return ImportSlot<decltype(&::RegisterClassEx), &ts2_rva_d9a52c>()(windowClass);
}
inline BOOL UnregisterClass(const char *name, HINSTANCE instance)
{
    return ImportSlot<decltype(&::UnregisterClass), &ts2_rva_d9a528>()(name, instance);
}
inline HWND CreateWindowEx(DWORD exStyle, const char *className, const char *title, DWORD style, int x, int y, int width,
                           int height, HWND parent, HMENU menu, HINSTANCE instance, void *param)
{
    return ImportSlot<decltype(&::CreateWindowEx), &ts2_rva_d9a530>()(exStyle, className, title, style, x, y, width, height,
                                                                     parent, menu, instance, param);
}
inline BOOL DestroyWindow(HWND window) { return ImportSlot<decltype(&::DestroyWindow), &ts2_rva_d9a534>()(window); }
inline LRESULT DefWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    return ImportSlot<decltype(&::DefWindowProc), &ts2_rva_d9a524>()(window, message, wParam, lParam);
}
inline UINT_PTR SetTimer(HWND window, UINT_PTR id, UINT elapse, TIMERPROC callback)
{
    return ImportSlot<decltype(&::SetTimer), &ts2_rva_d9a554>()(window, id, elapse, callback);
}
inline BOOL KillTimer(HWND window, UINT_PTR id) { return ImportSlot<decltype(&::KillTimer), &ts2_rva_d9a558>()(window, id); }
inline HICON LoadIcon(HINSTANCE instance, const char *name) { return ImportSlot<decltype(&::LoadIcon), &ts2_rva_d9a5cc>()(instance, name); }

// GDI32
inline HBRUSH CreateSolidBrush(COLORREF colour) { return ImportSlot<decltype(&::CreateSolidBrush), &ts2_rva_d9a0ac>()(colour); }
inline BOOL DeleteObject(HGDIOBJ object) { return ImportSlot<decltype(&::DeleteObject), &ts2_rva_d9a0a8>()(object); }

// KERNEL32
inline void SetLastError(DWORD error) { ImportSlot<decltype(&::SetLastError), &ts2_rva_d9a140>()(error); }
inline void Sleep(DWORD milliseconds) { ImportSlot<decltype(&::Sleep), &ts2_rva_d9a144>()(milliseconds); }
inline EXECUTION_STATE SetThreadExecutionState(EXECUTION_STATE state)
{
    return ImportSlot<decltype(&::SetThreadExecutionState), &ts2_rva_d9a14c>()(state);
}
inline int GetLocaleInfo(LCID locale, LCTYPE type, char *data, int size)
{
    return ImportSlot<decltype(&::GetLocaleInfo), &ts2_rva_d9a150>()(locale, type, data, size);
}
inline HMODULE GetModuleHandle(const char *name) { return ImportSlot<decltype(&::GetModuleHandle), &ts2_rva_d9a114>()(name); }
inline FARPROC GetProcAddress(HMODULE module, const char *name)
{
    return ImportSlot<decltype(&::GetProcAddress), &ts2_rva_d9a124>()(module, name);
}
inline BOOL EnumResourceNames(HMODULE module, const char *type, ENUMRESNAMEPROCA callback, LONG_PTR param)
{
    return ImportSlot<decltype(&::EnumResourceNames), &ts2_rva_d9a148>()(module, type, callback, param);
}

} // namespace iat
} // namespace nGZGraphic4
