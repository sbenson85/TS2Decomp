#include "rz/cRZFile.h"

#include "game/game.h"
#include "rz/RZTextConvert.h"
#include "rz/WinApiTables.h"

#include <windows.h>
#include <shobjidl.h>

#include <cstring>
#include <new>

// Our vtable under a C name (cRZFile::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZFile_vftable=??_7cRZFile@@6B@")
#pragma comment(linker, "/alternatename:_cRZFile_Constructor=??0cRZFile@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZFile_PathConstructor=??0cRZFile@@QAE@PBD@Z")
#pragma comment(linker, "/alternatename:_cRZFile_StringConstructor=??0cRZFile@@QAE@ABVcIGZString@@@Z")
#pragma comment(linker, "/alternatename:_cRZFile_Destructor=??1cRZFile@@UAE@XZ")

namespace {

HANDLE Handle(void *h)
{
    return static_cast<HANDLE>(h);
}

// SetBuffering's size rule: -1 means 0 (unbuffered), sizes are rounded down to even, 2 becomes 4,
// and anything above kMaxBufferSize (including other negative values) is capped.
uint32_t BufferSize(int32_t requested)
{
    uint32_t size = static_cast<uint32_t>(requested != -1 ? requested : 0) & ~1u;
    if (size == 2) return 4;
    return size > cRZFile::kMaxBufferSize ? cRZFile::kMaxBufferSize : size;
}

} // namespace

// Construction and destruction ------------------------------------------------------------------

// The other members start from their initializers in the header (all zero, mError kErrorNone).
cRZFile::cRZFile() : mHandle(INVALID_HANDLE_VALUE) {}

cRZFile::cRZFile(const char *path) : mHandle(INVALID_HANDLE_VALUE)
{
    if (path) mPath.mString.assign(path);
}

cRZFile::cRZFile(const cIGZString &path) : mPath(path), mHandle(INVALID_HANDLE_VALUE) {}

cRZFile::~cRZFile()
{
    if (mOpen) cRZFile::Close(); // a direct call in the original, not through the vtable
}

// cIGZUnknown ------------------------------------------------------------------------------------

bool cRZFile::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kGZIID_cIGZFile && riid != kGZIID_cIGZUnknown) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cRZFile::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZFile::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// Helpers ----------------------------------------------------------------------------------------

void cRZFile::SetErrorFromLastError()
{
    DWORD e = GetLastError();
    if (e == ERROR_ACCESS_DENIED) mError = kErrorAccessDenied;
    else if (e == ERROR_ALREADY_EXISTS) mError = kErrorBusy;
    else mError = e;
}

void cRZFile::ClearReadBuffer()
{
    mReadBufferStart = 0;
    mReadBufferLength = 0;
}

void cRZFile::ClearWriteBuffer()
{
    mWriteBufferStart = 0;
    mWriteBufferLength = 0;
}

bool cRZFile::FlushWriteBuffer()
{
    if (mWriteBufferLength == 0) return true;
    DWORD written = static_cast<DWORD>(mWriteBufferLength);
    bool ok = WriteFile(Handle(mHandle), mWriteBuffer.data(), static_cast<DWORD>(mWriteBufferLength), &written, nullptr) != 0;
    int32_t position;
    if (ok) {
        position = mFilePosition + static_cast<int32_t>(written);
        mWriteBufferLength = 0;
    } else {
        // The original records no error here (the result says it failed); it re-reads the OS position and drops the
        // buffer.
        position = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
        mWriteBufferLength = 0;
    }
    mWriteBufferStart = position;
    mFilePosition = position;
    return ok;
}

int32_t cRZFile::RawRead(void *dst, uint32_t length)
{
    DWORD read = length; // the original passes the address of its length argument
    if (ReadFile(Handle(mHandle), dst, length, &read, nullptr)) {
        mFilePosition += static_cast<int32_t>(read);
        return static_cast<int32_t>(read);
    }
    mFilePosition = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
    return -1;
}

int32_t cRZFile::RawSeek(int32_t offset, uint32_t origin)
{
    DWORD method;
    switch (origin) {
    case 0: method = FILE_BEGIN; break;
    case 1: method = FILE_CURRENT; break;
    case 2: method = FILE_END; break;
    default: return mFilePosition;
    }
    DWORD result = SetFilePointer(Handle(mHandle), offset, nullptr, method);
    if (result == INVALID_SET_FILE_POINTER) {
        mFilePosition = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
        SetErrorFromLastError();
    } else {
        mFilePosition = static_cast<int32_t>(result);
    }
    return static_cast<int32_t>(result);
}

bool cRZFile::FillReadBuffer()
{
    if (mReadBuffer.empty()) mReadBuffer.resize(mReadBufferSize);
    mReadBufferStart = mFilePosition;
    int32_t read = RawRead(mReadBuffer.data(), mReadBufferSize);
    bool ok = read >= 0;
    if (!ok) {
        mReadBufferStart = 0;
        read = 0;
    }
    mReadBufferLength = read;
    return ok;
}

bool cRZFile::BufferedWrite(const void *src, int32_t length)
{
    bool ok = true;
    if (length <= 0) return ok;
    if (mWriteBuffer.empty()) mWriteBuffer.resize(mWriteBufferSize);
    if (mWriteBufferLength == 0) mWriteBufferStart = mFilePosition;
    if (mWriteBufferLength + length <= static_cast<int32_t>(mWriteBufferSize)) {
        std::memcpy(mWriteBuffer.data() + mWriteBufferLength, src, length);
        mWriteBufferLength += length;
        return ok;
    }
    auto *p = static_cast<const char *>(src);
    while (ok) {
        int32_t chunk = static_cast<int32_t>(mWriteBufferSize) - mWriteBufferLength;
        if (chunk >= length) chunk = length;
        if (chunk != 0) {
            std::memcpy(mWriteBuffer.data() + mWriteBufferLength, p, chunk);
            mWriteBufferLength += chunk;
            p += chunk;
            length -= chunk;
        }
        if (mWriteBufferLength == static_cast<int32_t>(mWriteBufferSize)) ok = FlushWriteBuffer();
        if (length == 0) break;
    }
    return ok;
}

// cIGZFile ---------------------------------------------------------------------------------------

bool cRZFile::Close()
{
    if (!mOpen) return false;
    // ORIGINAL-BUG: a failed flush of the pending writes is ignored (and records no error), so their bytes are lost
    // while Close still answers true; a failed CloseHandle only records its error (0x1c0faa).
    FlushWriteBuffer();
    ClearReadBuffer();
    ClearWriteBuffer();
    if (!CloseHandle(Handle(mHandle))) SetErrorFromLastError();
    mHandle = INVALID_HANDLE_VALUE;
    mAccess = mCreation = mSharing = 0;
    mFilePosition = 0; // mPosition is left as it was
    mOpen = false;
    mLengthCached = false;
    return true;
}

int32_t cRZFile::Position() const
{
    return mOpen ? mPosition : -1;
}

uint32_t cRZFile::Length()
{
    if (!mOpen) return LengthOfPath(mPath);
    if (mLengthCached) return mCachedLength;
    DWORD length = GetFileSize(Handle(mHandle), nullptr);
    if (length == INVALID_FILE_SIZE) {
        SetErrorFromLastError();
        return length;
    }
    // Pending buffered writes: the caller's position counts as the end if it's further.
    if (mWriteBufferLength != 0 && length < static_cast<uint32_t>(mPosition)) length = static_cast<uint32_t>(mPosition);
    if (!(mAccess & 2)) {
        mCachedLength = length;
        mLengthCached = true;
    }
    return length;
}

bool cRZFile::SetLength(uint32_t length)
{
    if (!mOpen) return false;
    ClearReadBuffer();
    FlushWriteBuffer();
    bool ok = SetFilePointer(Handle(mHandle), static_cast<LONG>(length), nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER
        && SetEndOfFile(Handle(mHandle));
    if (!ok) SetErrorFromLastError();
    int32_t position = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
    mFilePosition = position;
    mPosition = position;
    return ok; // the cached length is not invalidated
}

int32_t cRZFile::SeekToBegin()
{
    return Seek(0, 0);
}

int32_t cRZFile::SeekToEnd()
{
    return Seek(0, 2);
}

int32_t cRZFile::SeekToRelativePosition(int32_t offset)
{
    return Seek(offset, 1);
}

int32_t cRZFile::SeekToPosition(int32_t position)
{
    return Seek(position, 0);
}

int32_t cRZFile::Seek(int32_t offset, uint32_t origin)
{
    if (!mOpen) return -1;
    // Relative seeks are relative to the caller's position, which the OS pointer may not match.
    if (origin == 1 && mFilePosition != mPosition) {
        offset += mPosition;
        origin = 0;
    }
    if (mReadBufferLength != 0 && origin != 2) {
        // With read data buffered, a seek only moves the logical position (if not negative).
        if (origin == 1) {
            origin = 0;
            offset += mPosition;
        }
        if (offset >= 0) {
            mPosition = offset;
            return offset;
        }
    } else if (origin == 1 && offset == 0) {
        return mPosition;
    }
    if (origin == 0 && offset == mPosition) return mPosition;
    FlushWriteBuffer();
    RawSeek(offset, origin);
    mPosition = mFilePosition;
    return mPosition;
}

bool cRZFile::Read(void *dst, uint32_t length)
{
    uint32_t count = length;
    if (!ReadWithCount(dst, count)) return false;
    return count == length;
}

bool cRZFile::ReadWithCount(void *dst, uint32_t &length)
{
    if (!mOpen) return false;
    if (length == 0) return true;
    if (mWriteBufferLength != 0) FlushWriteBuffer();
    uint32_t remaining = length;

    if (mReadBufferSize == 0) {
        // The count read comes back in `length` (the original passes its address as ReadFile's count).
        DWORD read = length;
        BOOL ok = ReadFile(Handle(mHandle), dst, remaining, &read, nullptr);
        length = read;
        if (ok) {
            mFilePosition += static_cast<int32_t>(length);
        } else {
            mFilePosition = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
            SetErrorFromLastError();
        }
        mPosition = mFilePosition;
        return ok != 0;
    }

    auto *out = static_cast<char *>(dst);
    bool ok = true;
    // Serve what the read buffer already holds.
    if (mPosition >= mReadBufferStart && mPosition < mReadBufferStart + mReadBufferLength) {
        int32_t offset = mPosition - mReadBufferStart;
        int32_t available = mReadBufferLength - offset;
        int32_t take = available < static_cast<int32_t>(remaining) ? available : static_cast<int32_t>(remaining);
        std::memcpy(out, mReadBuffer.data() + offset, take);
        out += take;
        remaining -= take;
        mPosition += take;
    }
    while (remaining != 0) {
        ClearReadBuffer();
        if (mFilePosition != mPosition) {
            ok = RawSeek(mPosition, 0) == mPosition;
            if (!ok) break;
        }
        if (remaining > 2 * mReadBufferSize) {
            // Large reads bypass the buffer (one ReadFile; a short read is not retried).
            int32_t read = RawRead(out, remaining);
            if (read < 0) {
                ok = false;
                break;
            }
            mPosition += read;
            remaining -= read;
            break;
        }
        ok = FillReadBuffer();
        if (!ok) break;
        int32_t take = mReadBufferLength;
        if (take == 0) break; // end of file
        if (take >= static_cast<int32_t>(remaining)) take = static_cast<int32_t>(remaining);
        std::memcpy(out, mReadBuffer.data(), take);
        out += take;
        mPosition += take;
        remaining -= take;
    }
    length -= remaining;
    return ok;
}

bool cRZFile::Write(const void *src, uint32_t length)
{
    uint32_t count = length;
    if (!WriteWithCount(src, count)) return false;
    return count == length;
}

bool cRZFile::WriteWithCount(const void *src, uint32_t &length)
{
    if (!mOpen) return false;
    if (mReadBufferLength != 0) {
        ClearReadBuffer();
        if (mPosition != mFilePosition) RawSeek(mPosition, 0);
    }
    if (mWriteBufferSize != 0) {
        bool ok = BufferedWrite(src, static_cast<int32_t>(length));
        mPosition += static_cast<int32_t>(length);
        return ok;
    }
    // The count written comes back in `length` (the original passes its address as WriteFile's count).
    DWORD written = length;
    BOOL ok = WriteFile(Handle(mHandle), src, length, &written, nullptr);
    length = written;
    if (ok) {
        mFilePosition += static_cast<int32_t>(length);
    } else {
        mFilePosition = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
        SetErrorFromLastError();
    }
    mPosition = mFilePosition;
    return ok != 0;
}

bool cRZFile::Flush()
{
    if (!mOpen) return false;
    bool ok = FlushWriteBuffer();
    mLengthCached = false;
    return ok;
}

bool cRZFile::SysFlush()
{
    return FlushFileBuffers(Handle(mHandle)) != 0;
}

void cRZFile::GetPath(cIGZString &out) const
{
    out.FromChar(mPath.mString.c_str(), static_cast<uint32_t>(mPath.mString.size()));
}

void cRZFile::SetPath(const char *path)
{
    if (path) mPath.mString.assign(path);
}

void cRZFile::SetPath(const cIGZString &path)
{
    uint32_t length = path.Strlen();
    const char *data = path.Data();
    mPath.mString.assign(data, length);
}

bool cRZFile::GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const
{
    if (!mOpen) return false;
    *access = mAccess;
    *creation = mCreation;
    *sharing = mSharing;
    return true;
}

uintptr_t cRZFile::GetBuffering(int32_t *read, int32_t *write) const
{
    *read = static_cast<int32_t>(mReadBufferSize);
    *write = static_cast<int32_t>(mWriteBufferSize);
    // ORIGINAL-BUG: 0x1c1a4d sets no result (its last `mov eax, [esp+8]` loads `write` for the store, then `ret 8`), and
    // callers test al: the result is the write pointer's word, so its low byte decides "true". Kept for those callers.
    return reinterpret_cast<uintptr_t>(write);
}

bool cRZFile::SetBuffering(int32_t readSize, int32_t writeSize)
{
    uint32_t size = BufferSize(readSize);
    if (size < mReadBufferSize) ClearReadBuffer();
    mReadBufferSize = size;
    if (!mReadBuffer.empty()) mReadBuffer.resize(size);

    size = BufferSize(writeSize);
    if (size < mWriteBufferSize) FlushWriteBuffer();
    mWriteBufferSize = size;
    if (!mWriteBuffer.empty()) mWriteBuffer.resize(size);
    return true;
}

// Paths ------------------------------------------------------------------------------------------

namespace {

// The game's table of wide file functions, filled in at startup when they're available.
template <typename Fn> Fn WideFunction(rz::Proc rz::WideFileFunctions::*field)
{
    return reinterpret_cast<Fn>(rz::WideFileTable().*field);
}
using CreateFileWFn = HANDLE(WINAPI *)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CopyFileWFn = BOOL(WINAPI *)(LPCWSTR, LPCWSTR, BOOL);
using MoveFileExWFn = BOOL(WINAPI *)(LPCWSTR, LPCWSTR, DWORD);
using FindFirstFileWFn = HANDLE(WINAPI *)(LPCWSTR, LPWIN32_FIND_DATAW);
using DeleteFileWFn = BOOL(WINAPI *)(LPCWSTR);
using GetFileAttributesWFn = DWORD(WINAPI *)(LPCWSTR);
constexpr auto kCreateFileW = &rz::WideFileFunctions::createFile;
constexpr auto kCopyFileW = &rz::WideFileFunctions::copyFile;
constexpr auto kMoveFileExW = &rz::WideFileFunctions::moveFileEx;
constexpr auto kFindFirstFileW = &rz::WideFileFunctions::findFirstFile;
constexpr auto kDeleteFileW = &rz::WideFileFunctions::deleteFile;
constexpr auto kGetFileAttributesW = &rz::WideFileFunctions::getFileAttributes;

// The UTF-16 units as the Win32 wide type (both 16 bits on Win32; copied by value, not viewed through another type).
std::wstring Wide(const std::u16string &s)
{
    return std::wstring(s.begin(), s.end());
}

// UTF-16 form of a path (the original's 0x1c2ad8 into a local).
struct WidePath {
    std::wstring str;
    explicit WidePath(const cIGZString &path) : str(Wide(RZText::ToUtf16(path))) {}
    const wchar_t *c_str() const { return str.c_str(); }
};

// ANSI form of a path: a local cRZString converted to the system code page.
struct AnsiPath {
    cRZString text;
    explicit AnsiPath(const cIGZString &path)
    {
        // ORIGINAL-BUG: a failed conversion is not noticed; the path used is what was converted before it stopped
        // (the ...A branch only, without the wide function table; 0x1c285d and the other path operations).
        RZText::ConvertStringToString(path, text, RZText::kSystemCodePage);
    }
    AnsiPath(const AnsiPath &) = delete;
    AnsiPath &operator=(const AnsiPath &) = delete;
    const char *c_str() const { return text.mString.c_str(); }
};

// COM entry points looked up in Ole32.dll by the shortcut resolvers.
struct Ole32 {
    HMODULE module = nullptr;
    HRESULT(WINAPI *coInitialize)(LPVOID) = nullptr;
    void(WINAPI *coUninitialize)() = nullptr;
    HRESULT(WINAPI *coCreateInstance)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *) = nullptr;
    bool Load()
    {
        module = LoadLibraryA("Ole32.dll");
        if (!module) return false;
        coInitialize = reinterpret_cast<decltype(coInitialize)>(GetProcAddress(module, "CoInitialize"));
        coUninitialize = reinterpret_cast<decltype(coUninitialize)>(GetProcAddress(module, "CoUninitialize"));
        coCreateInstance = reinterpret_cast<decltype(coCreateInstance)>(GetProcAddress(module, "CoCreateInstance"));
        return true;
    }
    bool Usable() const { return coInitialize && coUninitialize && coCreateInstance; }
};

// ShellLink and its interfaces, as in the game's data (RVAs 0xe47d50..0xe47d80).
constexpr GUID kClsidShellLink = {0x00021401, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
constexpr GUID kIidShellLinkW = {0x000214F9, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
constexpr GUID kIidShellLinkA = {0x000214EE, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
constexpr GUID kIidPersistFile = {0x0000010B, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

} // namespace

uint32_t cRZFile::LengthOfPath(const cIGZString &path)
{
    uint32_t length = INVALID_FILE_SIZE;
    if (auto findFirst = WideFunction<FindFirstFileWFn>(kFindFirstFileW)) {
        WIN32_FIND_DATAW data;
        HANDLE h;
        {
            WidePath wide(path);
            h = findFirst(wide.c_str(), &data);
        }
        if (h != INVALID_HANDLE_VALUE) {
            length = data.nFileSizeLow;
            FindClose(h);
        }
    } else {
        AnsiPath ansi(path);
        WIN32_FIND_DATAA data;
        HANDLE h = FindFirstFileA(ansi.c_str(), &data);
        if (h != INVALID_HANDLE_VALUE) {
            length = data.nFileSizeLow;
            FindClose(h);
        }
    }
    return length;
}

bool cRZFile::PathExists(const cIGZString &path)
{
    if (auto getAttributes = WideFunction<GetFileAttributesWFn>(kGetFileAttributesW)) {
        WidePath wide(path);
        return getAttributes(wide.c_str()) != INVALID_FILE_ATTRIBUTES;
    }
    AnsiPath ansi(path);
    return GetFileAttributesA(ansi.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool cRZFile::MovePath(const cIGZString &from, const cIGZString &to)
{
    if (auto moveEx = WideFunction<MoveFileExWFn>(kMoveFileExW)) {
        WidePath wideTo(to);
        WidePath wideFrom(from);
        return moveEx(wideFrom.c_str(), wideTo.c_str(), MOVEFILE_COPY_ALLOWED) != 0;
    }
    AnsiPath ansiFrom(from);
    AnsiPath ansiTo(to);
    return MoveFileA(ansiFrom.c_str(), ansiTo.c_str()) != 0;
}

bool cRZFile::CopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    BOOL failIfExists = overwrite ^ 1; // overwrite is a flag: 0 or 1 (as the original computes it, for other values too)
    if (auto copy = WideFunction<CopyFileWFn>(kCopyFileW)) {
        WidePath wideTo(to);
        WidePath wideFrom(from);
        return copy(wideFrom.c_str(), wideTo.c_str(), failIfExists) != 0;
    }
    AnsiPath ansiFrom(from);
    AnsiPath ansiTo(to);
    return CopyFileA(ansiFrom.c_str(), ansiTo.c_str(), failIfExists) != 0;
}

bool cRZFile::Exists()
{
    bool exists = PathExists(mPath);
    if (!exists) SetErrorFromLastError();
    return exists;
}

bool cRZFile::Remove()
{
    if (IsOpen()) Close();
    BOOL ok;
    if (auto deleteFile = WideFunction<DeleteFileWFn>(kDeleteFileW)) {
        {
            WidePath wide(mPath);
            ok = deleteFile(wide.c_str());
        }
        if (!ok) SetErrorFromLastError();
    } else {
        AnsiPath ansi(mPath);
        ok = DeleteFileA(ansi.c_str());
        if (!ok) SetErrorFromLastError();
    }
    return ok != 0;
}

bool cRZFile::Rename(const cIGZString &newPath)
{
    if (IsOpen()) Close();
    bool ok = MovePath(mPath, newPath);
    if (!ok) SetErrorFromLastError();
    // ORIGINAL-BUG: the path is changed even when the move failed, so the object names a file that is not there (0x1c3015).
    mPath = newPath;
    return ok;
}

bool cRZFile::Copy(const cIGZFile *sourceFile, uint8_t overwrite)
{
    bool ok;
    {
        cRZString sourcePath(*sourceFile->GetPath());
        ok = CopyPath(sourcePath, mPath, overwrite);
    }
    if (!ok) SetErrorFromLastError();
    return ok;
}

bool cRZFile::Copy(const cIGZString &sourcePath, uint8_t overwrite)
{
    bool ok = CopyPath(sourcePath, mPath, overwrite);
    if (!ok) SetErrorFromLastError();
    return ok;
}

bool cRZFile::ResolveShortcutW(const std::u16string &path, std::u16string *target)
{
    size_t dot = path.rfind(u'.');
    const std::wstring widePath = Wide(path);
    if (dot == std::u16string::npos || _wcsicmp(widePath.c_str() + dot, L".lnk") != 0) return false;
    bool resolved = false;
    Ole32 ole;
    if (!ole.Load()) return false;
    if (ole.Usable() && ole.coInitialize(nullptr) >= 0) {
        void *rawLink = nullptr;
        if (ole.coCreateInstance(kClsidShellLink, nullptr, CLSCTX_INPROC_SERVER, kIidShellLinkW, &rawLink) >= 0) {
            IShellLinkW *link = static_cast<IShellLinkW *>(rawLink);
            void *rawFile = nullptr;
            if (link->QueryInterface(kIidPersistFile, &rawFile) >= 0) {
                IPersistFile *file = static_cast<IPersistFile *>(rawFile);
                wchar_t buffer[MAX_PATH + 1] = {};
                WIN32_FIND_DATAW data;
                if (file->Load(widePath.c_str(), 0) >= 0 && link->Resolve(nullptr, SLR_NO_UI) >= 0
                    && link->GetPath(buffer, MAX_PATH + 1, &data, 0) == S_OK) {
                    size_t length = 0;
                    while (buffer[length]) ++length;
                    target->assign(buffer, buffer + length); // each wchar_t unit as a char16_t
                    resolved = true;
                }
                file->Release();
            }
            link->Release();
        }
        ole.coUninitialize();
    }
    FreeLibrary(ole.module);
    return resolved;
}

int32_t cRZFile::ResolveShortcutA(const char *path, char *target, int32_t targetSize)
{
    const char *dot = std::strrchr(path, '.');
    if (!dot || lstrcmpiA(dot, ".lnk") != 0) return 0;
    Ole32 ole;
    if (!ole.Load()) return -1;
    int32_t result = 0;
    if (ole.Usable() && ole.coInitialize(nullptr) >= 0) {
        void *rawLink = nullptr;
        if (ole.coCreateInstance(kClsidShellLink, nullptr, CLSCTX_INPROC_SERVER, kIidShellLinkA, &rawLink) >= 0) {
            IShellLinkA *link = static_cast<IShellLinkA *>(rawLink);
            void *rawFile = nullptr;
            if (link->QueryInterface(kIidPersistFile, &rawFile) >= 0) {
                IPersistFile *file = static_cast<IPersistFile *>(rawFile);
                int count = lstrlenA(path) + 1;
                auto *wide = static_cast<wchar_t *>(::operator new[](static_cast<size_t>(count) * 2));
                MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, path, count, wide, count);
                char buffer[MAX_PATH + 1] = {};
                WIN32_FIND_DATAA data;
                if (file->Load(wide, 0) >= 0 && link->Resolve(nullptr, SLR_NO_UI) >= 0
                    && link->GetPath(buffer, MAX_PATH + 1, &data, 0) == S_OK) {
                    result = lstrlenA(buffer) + 1;
                    if (target) lstrcpynA(target, buffer, targetSize);
                }
                file->Release();
                ::operator delete[](wide);
            }
            link->Release();
        }
        ole.coUninitialize();
    }
    FreeLibrary(ole.module);
    return result ? result : -1;
}

bool cRZFile::Open(uint32_t access, uint32_t creation, uint32_t sharing)
{
    if (IsOpen()) return true;
    DWORD desiredAccess = 0;
    if (access & 1) desiredAccess |= GENERIC_READ;
    if (access & 2) desiredAccess |= GENERIC_WRITE;
    DWORD shareMode = (sharing & 2) ? 3 : (sharing & 1);
    DWORD disposition;
    switch (creation) {
    case 0: disposition = CREATE_NEW; break;
    case 1: disposition = CREATE_ALWAYS; break;
    case 2: disposition = OPEN_EXISTING; break;
    case 3: disposition = OPEN_ALWAYS; break;
    case 4: disposition = TRUNCATE_EXISTING; break;
    default: return false;
    }

    if (auto createFile = WideFunction<CreateFileWFn>(kCreateFileW)) {
        std::u16string path = RZText::ToUtf16(mPath);
        std::u16string target;
        if (ResolveShortcutW(path, &target)) path.swap(target);
        mHandle = createFile(Wide(path).c_str(), desiredAccess, shareMode, nullptr, disposition, 0, nullptr);
    } else {
        AnsiPath ansi(mPath);
        char target[MAX_PATH];
        int32_t resolved = ResolveShortcutA(ansi.c_str(), target, MAX_PATH);
        const char *name = resolved != 0 && resolved != -1 ? target : ansi.c_str();
        mHandle = CreateFileA(name, desiredAccess, shareMode, nullptr, disposition, 0, nullptr);
    }
    if (mHandle == INVALID_HANDLE_VALUE) {
        SetErrorFromLastError();
        return false;
    }
    mOpen = true;
    // Creating over an existing file succeeds with ERROR_ALREADY_EXISTS, recorded as busy.
    // ORIGINAL-BUG: when there was no file, the success's last error (0) is recorded instead, replacing kErrorNone (0x1c285d).
    if (disposition == CREATE_ALWAYS || disposition == OPEN_ALWAYS) SetErrorFromLastError();
    mAccess = access;
    mCreation = creation;
    mSharing = sharing;
    int32_t position = static_cast<int32_t>(SetFilePointer(Handle(mHandle), 0, nullptr, FILE_CURRENT));
    mFilePosition = position;
    mPosition = position;
    ClearReadBuffer();
    ClearWriteBuffer();
    mLengthCached = false;
    return true;
}

// The game's RVAs (the header): each runs the member qualified.
using A = cRZFileAdapters;

A::Self *__fastcall A::Construct(Self *self, void *) { return ::new (self) Self(); }
A::Self *__fastcall A::ConstructChar(Self *self, void *, const char *path) { return ::new (self) Self(path); }
A::Self *__fastcall A::ConstructString(Self *self, void *, const cIGZString &path) { return ::new (self) Self(path); }
void __fastcall A::Destructor(Self *self, void *) { [[msvc::forceinline_calls]] self->Self::~Self(); }
A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, ppvObj);
}
uint32_t __fastcall A::AddRef(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::AddRef(); }
uint32_t __fastcall A::Release(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Release(); }
bool __fastcall A::Open(Self *self, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    [[msvc::forceinline_calls]] return self->Self::Open(access, creation, sharing);
}
bool __fastcall A::Close(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Close(); }
int32_t __fastcall A::Position(const Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Position(); }
uint32_t __fastcall A::Length(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Length(); }
bool __fastcall A::SetLength(Self *self, void *, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::SetLength(length);
}
int32_t __fastcall A::SeekToBegin(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::SeekToBegin(); }
int32_t __fastcall A::SeekToEnd(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::SeekToEnd(); }
int32_t __fastcall A::SeekToRelativePosition(Self *self, void *, int32_t offset)
{
    [[msvc::forceinline_calls]] return self->Self::SeekToRelativePosition(offset);
}
int32_t __fastcall A::SeekToPosition(Self *self, void *, int32_t position)
{
    [[msvc::forceinline_calls]] return self->Self::SeekToPosition(position);
}
int32_t __fastcall A::Seek(Self *self, void *, int32_t offset, uint32_t origin)
{
    [[msvc::forceinline_calls]] return self->Self::Seek(offset, origin);
}
bool __fastcall A::Read(Self *self, void *, void *dst, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::Read(dst, length);
}
bool __fastcall A::ReadWithCount(Self *self, void *, void *dst, uint32_t &length)
{
    [[msvc::forceinline_calls]] return self->Self::ReadWithCount(dst, length);
}
bool __fastcall A::Write(Self *self, void *, const void *src, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::Write(src, length);
}
bool __fastcall A::WriteWithCount(Self *self, void *, const void *src, uint32_t &length)
{
    [[msvc::forceinline_calls]] return self->Self::WriteWithCount(src, length);
}
bool __fastcall A::Flush(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Flush(); }
bool __fastcall A::SysFlush(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::SysFlush(); }
bool __fastcall A::Remove(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Remove(); }
bool __fastcall A::Rename(Self *self, void *, const cIGZString &newPath)
{
    [[msvc::forceinline_calls]] return self->Self::Rename(newPath);
}
bool __fastcall A::Exists(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Exists(); }
bool __fastcall A::CopyFromPath(Self *self, void *, const cIGZString &sourcePath, uint8_t overwrite)
{
    [[msvc::forceinline_calls]] return self->Self::Copy(sourcePath, overwrite);
}
bool __fastcall A::CopyFromFile(Self *self, void *, const cIGZFile *sourceFile, uint8_t overwrite)
{
    [[msvc::forceinline_calls]] return self->Self::Copy(sourceFile, overwrite);
}
void __fastcall A::GetPath(const Self *self, void *, cIGZString &out) { [[msvc::forceinline_calls]] self->Self::GetPath(out); }
void __fastcall A::SetPathString(Self *self, void *, const cIGZString &path)
{
    [[msvc::forceinline_calls]] self->Self::SetPath(path);
}
void __fastcall A::SetPathChar(Self *self, void *, const char *path) { [[msvc::forceinline_calls]] self->Self::SetPath(path); }
bool __fastcall A::GetOpenModes(const Self *self, void *, uint32_t *access, uint32_t *creation, uint32_t *sharing)
{
    [[msvc::forceinline_calls]] return self->Self::GetOpenModes(access, creation, sharing);
}
uintptr_t __fastcall A::GetBuffering(const Self *self, void *, int32_t *read, int32_t *write)
{
    [[msvc::forceinline_calls]] return self->Self::GetBuffering(read, write);
}
bool __fastcall A::SetBuffering(Self *self, void *, int32_t readSize, int32_t writeSize)
{
    [[msvc::forceinline_calls]] return self->Self::SetBuffering(readSize, writeSize);
}
