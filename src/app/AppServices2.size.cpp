#include "app/AppServices2.h"

#include "app/AppServices.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "app/ExceptionReporter.h"
#include "app/SplitPath.h"
#include "gz/GZCOM.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZPropertySet.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZTextConvert.h"
#include "rz/WinApiTables.h"
#include "rz/cGZAllocatorService.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cTSGlobals.h"

#include <windows.h>

#include <cstring>
#include <cwchar>
#include <new>
#include <string>
#include <vector>

// The testing-cheats flag's function-local statics (owned.h; TestingCheatsEnabled, SetTestingCheatsEnabled): each
// function's cached property manager and its thread-safe-statics guard. Zero at load: they lie in .data past its raw
// bytes, the zero-filled tail.
TS2_OWNED_STATIC(cIGZPropertyManagerString *, 10fdfd8); // TestingCheatsEnabled's manager
TS2_OWNED_STATIC(int, 10fdfdc);                         // its guard
TS2_OWNED_STATIC(cIGZPropertyManagerString *, 10fdfe0); // SetTestingCheatsEnabled's manager
TS2_OWNED_STATIC(int, 10fdfe4);                         // its guard

// The thread-safe-statics helpers of our CRT, used on the game's guard variables (see
// src/rz/cGZAllocatorService.cpp).
extern "C" __declspec(thread) int _Init_thread_epoch;

namespace as2 {

namespace {

constexpr char kCheatsName[] = "testingCheatsEnabled";

// The function-local static of both functions: the property manager acquired once from the framework. Returns the
// cached pointer (read again after the initialisation, as the original does).
cIGZPropertyManagerString *CachedManager(int *guard, cIGZPropertyManagerString **manager)
{
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            try {
                ScopedRef ref;
                AcquireTestingService(ref);
                *manager = static_cast<cIGZPropertyManagerString *>(ref.mObject);
                ref.ReleaseObject();
            } catch (...) {
                _Init_thread_abort(guard);
                throw;
            }
            _Init_thread_footer(guard);
        }
    }
    return *manager;
}

} // namespace

// The cached allocator service of 0x1bf795 and 0x1bf84e (first use: GetAllocatorService; no handler).
static cIGZAllocatorService *CachedAllocatorService()
{
    int *guard = &ts2_rva_10c95d8;
    void **service = &ts2_rva_10c95d4;
    if (*guard > _Init_thread_epoch) {
        _Init_thread_header(guard);
        if (*guard == -1) {
            *service = GetAllocatorService();
            _Init_thread_footer(guard);
        }
    }
    return static_cast<cIGZAllocatorService *>(*service);
}

void __stdcall FreeViaAllocatorService(void *mem, uint32_t)
{
    CachedAllocatorService()->Free(mem);
}

void *__stdcall AllocateViaAllocatorService(uint32_t size, uint32_t)
{
    return CachedAllocatorService()->Allocate(size);
}

void *__stdcall Allocate20ViaAllocatorService(uint32_t count, uint32_t)
{
    return CachedAllocatorService()->Allocate(count * 20u);
}

void RawString::Assign(const char *text, uint32_t length)
{
    if (length > 0x7fffffff) std::_Xlen_string();
    if (length <= 15) {
        mSize = length;
        mCapacity = 15;
        std::memmove(mBuf, text, length);
        mBuf[length] = 0;
        return;
    }
    // std::basic_string::_Calculate_growth(length, 15, 0x7fffffff): old capacity is 15, so the old / 2
    // overflow test never fires; the new capacity is the request rounded up to 16n - 1 or 1.5 times 15,
    // whichever is larger.
    uint32_t masked = length | 15;
    uint32_t capacity = masked > 0x7fffffff ? 0x7fffffff : (masked > 22 ? masked : 22);
    char *buffer = static_cast<char *>(AllocateViaAllocatorService(capacity + 1, 0));
    mSize = length;
    mPtr = buffer;
    mCapacity = capacity;
    std::memmove(buffer, text, length);
    buffer[length] = 0;
}

void RawString::Tidy()
{
    if (mCapacity > 15) FreeViaAllocatorService(mPtr, mCapacity + 1);
    mSize = 0;
    mCapacity = 15;
    mBuf[0] = 0;
}

ScopedRef &AcquireTestingService(ScopedRef &ref)
{
    ref.mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) {
        // The result is not used.
        framework->GetSystemService(cGZPropertyManagerString::kServiceId, cIGZPropertyManagerString::kIid, &ref.mObject);
    }
    return ref;
}

// ---- file search and directory checks ----

namespace {

// The import slots (ts2_rva_d9a1f8, ts2_rva_d9a1f4), the wide directory function table (ts2_rva_10cb614: FindFirstFileW at
// +4) and the wildcard text pointer (ts2_rva_ff2478) are owned statics (AppServices2.h, rz/WinApiTables.h).
uint32_t StringLength(const cIGZString *s)
{
    return s->Strlen();
}

} // namespace

bool __cdecl ConvertStringFrom(const cIGZString *src, int32_t srcEncoding, cIGZString *dst)
{
    int32_t native = RZText::DefaultEncoding();
    if (srcEncoding != RZText::kDefault) {
        if (srcEncoding == RZText::kSystemCodePage) srcEncoding = RZText::SystemCodePage();
        if (srcEncoding != native) {
            if (srcEncoding == RZText::kUtf16) return false;
            uint32_t length = StringLength(src);
            uint32_t capacity = length * 6;
            char stackBuffer[0x200];
            char *heap = capacity < 0x200 ? nullptr : static_cast<char *>(::operator new[](capacity));
            char *buffer = heap ? heap : stackBuffer;
            buffer[0] = 0;
            bool ok = RZText::Convert(src->Data(), length, srcEncoding, buffer, &capacity, native) == length;
            dst->FromChar(buffer, capacity);
            ::operator delete[](heap);
            return ok;
        }
    }
    if (src != dst) {
        uint32_t length = StringLength(src);
        const char *text = src->ToChar();
        dst->FromChar(text, length);
    }
    return true;
}

std::u16string *__cdecl StringToUtf16(void *out, const cIGZString *src)
{
    // The string is initialised in place as the original does: 16 zeroed bytes of buffer, size 0,
    // capacity 7 (not the library constructor, which leaves the buffer alone).
    struct Raw16 {
        char16_t mBuf[8];
        uint32_t mSize;
        uint32_t mCapacity;
    };
    static_assert(sizeof(Raw16) == sizeof(std::u16string), "std::u16string layout");
    auto *raw = static_cast<Raw16 *>(out);
    std::memset(raw->mBuf, 0, sizeof(raw->mBuf));
    raw->mSize = 0;
    raw->mCapacity = 7;
    auto *result = static_cast<std::u16string *>(out);
    uint32_t units = StringLength(src) * 6;
    if (units > 0x200) {
        std::vector<short> buffer(units);
        RZText::ConvertString(*src, buffer.data(), &units, RZText::kUtf16);
        result->assign(reinterpret_cast<const char16_t *>(buffer.data()), units);
    } else {
        short buffer[0x200];
        units = 0x200;
        RZText::ConvertString(*src, buffer, &units, RZText::kUtf16);
        result->assign(reinterpret_cast<const char16_t *>(buffer), units);
    }
    return result;
}

FindNode *__cdecl FindFirst(cRZString *pattern)
{
    // No unwinding: the original has no exception frame, so nothing is cleaned up if a call throws.
    using FindFirstW = HANDLE(__stdcall *)(const wchar_t *, void *);
    using FindFirstA = HANDLE(__stdcall *)(const char *, void *);
    if (FindFirstW wide = reinterpret_cast<FindFirstW>(ts2_rva_10cb614.findFirstFile)) {
        WIN32_FIND_DATAW data; // left unset until the call fills it
        HANDLE handle;
        {
            alignas(std::u16string) char storage[sizeof(std::u16string)]; // StringToUtf16 builds the string in place
            std::u16string *text = StringToUtf16(storage, pattern->AsInterface());
            handle = wide(reinterpret_cast<const wchar_t *>(text->c_str()), &data);
            text->~basic_string();
        }
        if (handle == INVALID_HANDLE_VALUE) return nullptr;
        auto *node = new FindNode; // operator new throws, so the original's null branch is dead
        uint32_t length = static_cast<uint32_t>(std::wcslen(data.cFileName));
        ConvertBytesToString(data.cFileName, length, RZText::kUtf16, node->mName.AsInterface());
        node->mIsDirectory = (data.dwFileAttributes >> 4) & 1;
        reinterpret_cast<RZStringSlot *>(&node->mPattern.mString)->Assign(pattern->mString);
        node->mHandle = handle;
        return node;
    }
    cRZString converted;
    RZText::ConvertStringToString(*pattern->AsInterface(), *converted.AsInterface(), RZText::kSystemCodePage);
    WIN32_FIND_DATAA data;
    HANDLE handle = reinterpret_cast<FindFirstA>(ts2_rva_d9a1f8)(converted.mString.c_str(), &data);
    if (handle == INVALID_HANDLE_VALUE) return nullptr;
    auto *node = new FindNode;
    node->mName.mString.assign(data.cFileName, std::strlen(data.cFileName));
    ConvertStringFrom(node->mName.AsInterface(), RZText::kSystemCodePage, node->mName.AsInterface());
    node->mIsDirectory = (data.dwFileAttributes >> 4) & 1;
    reinterpret_cast<RZStringSlot *>(&node->mPattern.mString)->Assign(pattern->mString);
    node->mHandle = handle;
    return node;
}

void __cdecl CloseFind(FindNode *node)
{
    if (!node) return;
    if (node->mHandle != INVALID_HANDLE_VALUE) reinterpret_cast<BOOL(__stdcall *)(HANDLE)>(ts2_rva_d9a1f4)(node->mHandle);
    delete node;
}

bool __cdecl PatternMatches(cRZString *pattern)
{
    FindNode *node = FindFirst(pattern);
    if (!node) return false;
    CloseFind(node);
    return true;
}

bool __cdecl DirectoryExists(cRZString *path)
{
    cRZString copy(*path);
    std::string &text = copy.mString;
    if (text.size() == 0 || (text.back() != '\\' && text.back() != '/')) text.push_back('\\');
    text.append(ts2_rva_ff2478);
    bool found = PatternMatches(&copy);
    return found;
}

namespace {

void AssignText(cRZString &target, const char *text)
{
    target.mString.assign(text, std::strlen(text));
}

} // namespace

bool __cdecl DriveRoot(const cIGZString *path, cIGZString *root)
{
    char drive[4] = {};
    char directory[256], name[256], extension[256];
    appbase::SplitPath(path->ToChar(), drive, directory, name, extension);
    if (drive[0] == '\0') return false;
    drive[2] = '\\';
    root->FromChar(drive, 3);
    return true;
}

bool __cdecl VolumeName(const cIGZString *path, cIGZString *name)
{
    constexpr IatSlot kIatGetVolumeInformationA = &ts2_rva_d9a220;
    cRZString root;
    if (!DriveRoot(path, &root)) return false;
    char volume[MAX_PATH], fileSystem[MAX_PATH];
    DWORD serialNumber, longestComponent, flags;
    if (!ImportSlot<decltype(&::GetVolumeInformationA), kIatGetVolumeInformationA>()(
            root.ToChar(), volume, MAX_PATH, &serialNumber, &longestComponent, &flags, fileSystem, MAX_PATH)) {
        return false;
    }
    const cRZString systemName(volume);
    ConvertStringFrom(&systemName, RZText::kSystemCodePage, name);
    return true;
}

uint32_t __cdecl CopyModulePath(char *buffer, uint32_t capacity)
{
    cRZString path;
    GetModulePath(path.AsInterface());
    uint32_t size = static_cast<uint32_t>(path.mString.size());
    uint32_t result = 0;
    if (capacity > size) {
        std::memcpy(buffer, path.mString.c_str(), size);
        buffer[size] = 0;
        result = size;
    }
    return result;
}

// The shared body of the three directory setters: `directory` and `flag` are the object's fields.
bool SetDirectory(cRZString &directory, uint8_t &flag, const cIGZString *path)
{
    uint32_t length = StringLength(path);
    directory.mString.assign(path->Data(), length);
    if (!DirectoryExists(&directory)) return false;
    flag = 1;
    return true;
}

// ---- adapters ----

// ---- the testing-cheats flag (cTSGlobals's slots forward here, src/ts/cTSGlobals.size.cpp) ----

// Slot 31 (0xc2cba3). The globals object is not used. The name is built (and freed) for each call into the property set.
uint32_t TestingCheatsEnabled(cTSGlobals *, void *)
{
    if (!CachedManager(&ts2_rva_10fdfdc, &ts2_rva_10fdfd8)) return 0;
    bool known;
    {
        GZServiceString name(kCheatsName);
        known = ts2_rva_10fdfd8->GetPropertySet()->HasProperty(&name);
    }
    if (!known) return 0;
    gz::AnyBoolean value{0};
    {
        GZServiceString name(kCheatsName);
        ts2_rva_10fdfd8->GetPropertySet()->GetPropertyValue(&name, &value);
    }
    // The original returns the stored byte in al; callers read only al.
    return value.mValue;
}

// Slot 56 (0xc2c9f6). The globals object is not used.
void SetTestingCheatsEnabled(cTSGlobals *, void *, uint32_t flag)
{
    if (!CachedManager(&ts2_rva_10fdfe4, &ts2_rva_10fdfe0)) return;
    gz::AnyBoolean value{static_cast<uint8_t>(flag)};
    GZServiceString name(kCheatsName);
    ts2_rva_10fdfe0->GetPropertySet()->SetProperty(&name, &value);
}

void __fastcall AppServices2Adapters::AssignServiceString(RawString *self, void *, const char *text, uint32_t length)
{
    self->Assign(text, length);
}

void __fastcall AppServices2Adapters::TidyString(RawString *self, void *)
{
    self->Tidy();
}

ScopedRef *__fastcall AppServices2Adapters::AcquireTestingService(ScopedRef *ref, void *)
{
    return &as2::AcquireTestingService(*ref);
}

uint32_t __fastcall AppServices2Adapters::TestingCheatsEnabled(cTSGlobals *self, void *)
{
    return as2::TestingCheatsEnabled(self, nullptr);
}

void __fastcall AppServices2Adapters::SetTestingCheatsEnabled(cTSGlobals *self, void *, uint32_t value)
{
    as2::SetTestingCheatsEnabled(self, nullptr, value);
}

void __fastcall AppServices2Adapters::DestructFindNode(FindNode *self, void *)
{
    self->~FindNode();
}

} // namespace as2

// ---- cGZFileSystem's members (src/app/AppServices.h) ----

void cGZFileSystem::ResolveApplicationPaths()
{
    // ORIGINAL-BUG: a module path of 260 characters or more is not copied (CopyModulePath returns 0
    // and leaves the buffer alone), and the split then reads uninitialised stack.
    char path[0x104];
    char drive[4], directory[0x100], name[0x100], extension[0x100];
    as2::CopyModulePath(path, sizeof(path));
    appbase::SplitPath(path, drive, directory, name, extension);
    as2::AssignText(mAppDrive, drive);
    std::string &driveText = mAppDrive.mString;
    // ORIGINAL-BUG: an empty drive (a UNC path) makes this read the byte before the string's buffer.
    char last = driveText.c_str()[static_cast<ptrdiff_t>(driveText.size()) - 1];
    if (last != '\\' && last != '/') driveText.push_back('\\');
    std::string combined(drive);
    combined.append(directory, std::strlen(directory));
    reinterpret_cast<RZStringSlot *>(&mAppDirectory.mString)->Assign(combined);
    as2::AssignText(mAppName, name);
    as2::AssignText(mAppExtension, extension);
    mAppDirectorySet = 1;
}

bool cGZFileSystem::FindCDDrive()
{
    using LogicalDrivesFn = DWORD(__stdcall *)(DWORD, char *);
    using DriveTypeFn = UINT(__stdcall *)(const char *);
    constexpr IatSlot kIatGetLogicalDriveStringsA = &ts2_rva_d9a248, kIatGetDriveTypeA = &ts2_rva_d9a23c;
    bool found = false;
    int32_t count = static_cast<int32_t>(ImportSlot<LogicalDrivesFn, kIatGetLogicalDriveStringsA>()(0, nullptr));
    if (count > 0) {
        char *drives = static_cast<char *>(::operator new[](static_cast<size_t>(count) + 2));
        ImportSlot<LogicalDrivesFn, kIatGetLogicalDriveStringsA>()(static_cast<DWORD>(count) + 1, drives);
        int32_t limit = count - 1;
        int32_t at = 0;
        if (limit > 0) {
            do {
                char *drive = drives + at;
                if (*drive < 'a') *drive = static_cast<char>(*drive + ('a' - 'A')); // only the first character, as signed chars
                UINT type = ImportSlot<DriveTypeFn, kIatGetDriveTypeA>()(drive);
                if (type == DRIVE_CDROM || (*drive >= 'c' && type == DRIVE_REMOVABLE)) {
                    mCDAppDrive.mString.assign(drive); // 0x1adad0 is assign(const char *), not append
                    if (CheckCDDrive()) {
                        found = true;
                        break;
                    }
                }
                while (at < limit && drives[at] != 0) ++at;
                ++at;
            } while (at < limit);
        }
        ::operator delete[](drives);
    }
    if (!found) {
        reinterpret_cast<RZStringSlot *>(&mCDAppDrive.mString)->Assign(mAppDrive.mString);
        reinterpret_cast<RZStringSlot *>(&mCDAppDirectory.mString)->Assign(mAppDirectory.mString);
        reinterpret_cast<RZStringSlot *>(&mCDDataDirectory.mString)->Assign(mDataDirectory.mString);
        reinterpret_cast<RZStringSlot *>(&mCDPlugInDirectory.mString)->Assign(mPlugInDirectory.mString);
    }
    mCDResolved = 1;
    return found;
}

bool cGZFileSystem::SetAppDirectory(const cIGZString *path)
{
    return as2::SetDirectory(mAppDirectory, mAppDirectorySet, path);
}

bool cGZFileSystem::SetDataDirectory(const cIGZString *path)
{
    return as2::SetDirectory(mDataDirectory, mDataDirectorySet, path);
}

bool cGZFileSystem::SetPlugInDirectory(const cIGZString *path)
{
    return as2::SetDirectory(mPlugInDirectory, mPlugInDirectorySet, path);
}
