#pragma once
#include "game/owned.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZString.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// cIGZFile implementation over a Win32 file handle, with optional read and write buffers.
// Original vtable: RVA 0xda42a0 (1.18.0.187), 34 slots.
//
// Two positions are tracked: mPosition is where the caller is (Position()), mFilePosition is where
// the OS file pointer is. They differ while buffered data is pending. The read buffer holds
// mReadBufferLength bytes read from file offset mReadBufferStart; the write buffer holds
// mWriteBufferLength bytes destined for offset mWriteBufferStart. Buffer sizes are 0 (unbuffered)
// or even sizes from 4 to 0x1f4000.
//
// Paths are cIGZString (UTF-8). Each path operation has two branches, as in the original: when the
// game has filled in its table of wide file functions (globals from RVA 0x10cb5e0; always on NT)
// the path goes to UTF-16 and through those pointers; otherwise it's converted to the ANSI code
// page and the ...A import is used. Paths ending in ".lnk" are opened as their shortcut target.
class cRZFile : public cIGZFile {
public:
    static constexpr uint32_t kVTable = 0xda42a0; // the game's
    // Ours: the table our constructors store (a vtable pair with 0xda42a0, tests/vt_pairs.cpp; tools/matchcheck.py ties
    // the two by the RTTI name). The game's slot RVAs are hooked through cRZFileAdapters (src/hook/tables/cRZFile.cpp).
    static const void *OwnVTable();
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_cIGZFile = 0xe0203645;
    static constexpr uint32_t kErrorNone = 0x20000000;          // after construction
    static constexpr uint32_t kErrorBusy = 0x20000001;          // from ERROR_ALREADY_EXISTS (0xb7)
    static constexpr uint32_t kErrorAccessDenied = 0x20000002;  // from ERROR_ACCESS_DENIED (5)
    static constexpr uint32_t kMaxBufferSize = 0x1f4000;

    cRZFile();                                   // 0x1c0d1d
    explicit cRZFile(const char *path);          // 0x1c0c8b (null: an empty path)
    explicit cRZFile(const cIGZString &path);    // 0x1c0c07
    // Slot 33 is the deleting destructor (0x1c0ef9); the destructor (0x1c0e6d) closes an open file.
    virtual ~cRZFile();
    cRZFile(const cRZFile &) = delete;
    cRZFile &operator=(const cRZFile &) = delete;

    bool QueryInterface(uint32_t riid, void **ppvObj) override;  // slot 0, 0x1c2aa0
    uint32_t AddRef() override;                                  // slot 1, 0x1c0f1b
    uint32_t Release() override;                                 // slot 2, 0x1c2e0b
    bool Open(uint32_t access, uint32_t creation, uint32_t sharing) override; // slot 3, 0x1c285d
    bool IsOpen() const override { return mOpen; }               // slot 4 (4-byte function shared with other classes)
    bool Close() override;                                       // slot 5, 0x1c0faa
    int32_t Position() const override;                           // slot 6, 0x1c2a93
    uint32_t Length() override;                                  // slot 7, 0x1c230b
    bool SetLength(uint32_t length) override;                    // slot 8, 0x1c3717
    int32_t SeekToBegin() override;                              // slot 9, 0x1c34d5
    int32_t SeekToEnd() override;                                // slot 10, 0x1c34df
    int32_t SeekToRelativePosition(int32_t offset) override;     // slot 11, 0x1c34f7
    int32_t SeekToPosition(int32_t position) override;           // slot 12, 0x1c34e9
    int32_t Seek(int32_t offset, uint32_t origin) override;      // slot 13, 0x1c3450 (0 begin, 1 current, 2 end)
    bool Read(void *dst, uint32_t length) override;              // slot 14, 0x1c2c6e
    bool ReadWithCount(void *dst, uint32_t &length) override;    // slot 15, 0x1c2c97
    bool Write(const void *src, uint32_t length) override;       // slot 16, 0x1c3bec
    bool WriteWithCount(const void *src, uint32_t &length) override; // slot 17, 0x1c3c15
    bool Flush() override;                                       // slot 18, 0x1c1413
    bool SysFlush() override;                                    // slot 19, 0x1c3bdd
    bool Remove() override;                                      // slot 20, 0x1c2ea2
    bool Rename(const cIGZString &newPath) override;             // slot 21, 0x1c3015 (the path changes even on failure)
    bool Exists() override;                                      // slot 22, 0x1c114e
    // Copy the other file onto this one (overwrite: replace an existing file).
    bool Copy(const cIGZString &sourcePath, uint8_t overwrite) override; // slot 24, 0x1c1122
    bool Copy(const cIGZFile *sourceFile, uint8_t overwrite) override;   // slot 23, 0x1c10d3
    void GetPath(cIGZString &out) const override;                // slot 26 (shared with other classes)
    const cIGZString *GetPath() const override { return &mPath; } // slot 25 (shared 4-byte function)
    const char *GetPathCStr() const override { return mPath.mString.c_str(); } // slot 27 (shared)
    void SetPath(const cIGZString &path) override;               // slot 29, 0x1c377a
    void SetPath(const char *path) override;                     // slot 28, 0x1c379f
    bool GetOpenModes(uint32_t *access, uint32_t *creation, uint32_t *sharing) const override; // slot 30, 0x1c1c37
    // Returns eax as the original leaves it: the `write` pointer (callers only test al).
    uintptr_t GetBuffering(int32_t *read, int32_t *write) const override; // slot 31, 0x1c1a4d
    bool SetBuffering(int32_t readSize, int32_t writeSize) override;      // slot 32, 0x1c3673

    // Helpers (non-virtual in the original).
    void ClearReadBuffer();                         // 0x1c0f8f
    void ClearWriteBuffer();                        // 0x1c0f9b
    bool FlushWriteBuffer();                        // 0x1c142b
    int32_t RawRead(void *dst, uint32_t length);    // 0x1c2bc9: ReadFile, -1 on failure
    int32_t RawSeek(int32_t offset, uint32_t origin); // 0x1c2c0a: SetFilePointer
    bool FillReadBuffer();                          // 0x1c12c1
    bool BufferedWrite(const void *src, int32_t length); // 0x1c1312
    void SetErrorFromLastError();                   // 0x1c3429

    // Static path helpers (cdecl in the original).
    static uint32_t LengthOfPath(const cIGZString &path);   // 0x1c1b8b: -1 if not found
    static bool PathExists(const cIGZString &path);         // 0x1c1242
    static bool MovePath(const cIGZString &from, const cIGZString &to); // 0x1c2f48
    static bool CopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite); // 0x1c0ff8
    // Shortcut (.lnk) targets via the shell's IShellLink. W: true and *target set if resolved.
    static bool ResolveShortcutW(const std::u16string &path, std::u16string *target); // 0x1c3235
    // A: 0 if not a .lnk path, -1 on failure, else the target's length + 1 (copied to target).
    static int32_t ResolveShortcutA(const char *path, char *target, int32_t targetSize); // 0x1c3059

    // 0x00: the vtable
    cRZString mPath;                    // 0x04
    bool mOpen = false;                 // 0x24
    bool mLengthCached = false;         // 0x25
    void *mHandle;                      // 0x28 (INVALID_HANDLE_VALUE when closed; set by the constructors)
    uint32_t mAccess = 0;               // 0x2c open modes as passed to Open (bit 1: write)
    uint32_t mCreation = 0;             // 0x30
    uint32_t mSharing = 0;              // 0x34
    uint32_t mRefCount = 0;             // 0x38
    uint32_t mError = kErrorNone;       // 0x3c
    cRZString mUnknownString;           // 0x40 (not used by any slot)
    uint32_t mCachedLength = 0;         // 0x60
    int32_t mPosition = 0;              // 0x64
    int32_t mFilePosition = 0;          // 0x68
    uint32_t mReadBufferSize = 0;       // 0x6c
    std::vector<char> mReadBuffer;      // 0x70
    int32_t mReadBufferStart = 0;       // 0x7c
    int32_t mReadBufferLength = 0;      // 0x80
    uint32_t mWriteBufferSize = 0;      // 0x84
    std::vector<char> mWriteBuffer;     // 0x88
    int32_t mWriteBufferStart = 0;      // 0x94
    int32_t mWriteBufferLength = 0;     // 0x98
};

static_assert(sizeof(cRZFile) == 0x9c, "cRZFile size");
static_assert(offsetof(cRZFile, mOpen) == 0x24 && offsetof(cRZFile, mHandle) == 0x28, "cRZFile layout");
static_assert(offsetof(cRZFile, mRefCount) == 0x38 && offsetof(cRZFile, mUnknownString) == 0x40, "cRZFile layout");
static_assert(offsetof(cRZFile, mReadBuffer) == 0x70 && offsetof(cRZFile, mWriteBuffer) == 0x88, "cRZFile layout");
static_assert(offsetof(cRZFile, mWriteBufferLength) == 0x98, "cRZFile layout");

// The constructors and destructor as C names (`??0` / `??1`, cRZFile.size.cpp, /alternatename): what a test's stand-in
// patches to intercept our callers, which construct and destroy the class directly.
extern "C" const uint8_t cRZFile_Constructor;       // 0x1c0d1d
extern "C" const uint8_t cRZFile_PathConstructor;   // 0x1c0c8b
extern "C" const uint8_t cRZFile_StringConstructor; // 0x1c0c07
extern "C" const uint8_t cRZFile_Destructor;        // 0x1c0e6d

// The game's RVAs for the constructors, the destructors and the hooked slots (src/hook/tables/cRZFile.cpp): `this` in
// ecx, each running the member qualified, never through the object's vtable (a game-built object carries the game's
// table, whose slots are these hooks: a virtual call would loop).
struct cRZFileAdapters {
    using Self = cRZFile;
    static Self *__fastcall Construct(Self *self, void *);                                 // 0x1c0d1d
    static Self *__fastcall ConstructChar(Self *self, void *, const char *path);           // 0x1c0c8b
    static Self *__fastcall ConstructString(Self *self, void *, const cIGZString &path);   // 0x1c0c07
    static void __fastcall Destructor(Self *self, void *);                                 // 0x1c0e6d
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);        // 0x1c0ef9 (ret 4)
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall Open(Self *self, void *, uint32_t access, uint32_t creation, uint32_t sharing);
    static bool __fastcall Close(Self *self, void *);
    static int32_t __fastcall Position(const Self *self, void *);
    static uint32_t __fastcall Length(Self *self, void *);
    static bool __fastcall SetLength(Self *self, void *, uint32_t length);
    static int32_t __fastcall SeekToBegin(Self *self, void *);
    static int32_t __fastcall SeekToEnd(Self *self, void *);
    static int32_t __fastcall SeekToRelativePosition(Self *self, void *, int32_t offset);
    static int32_t __fastcall SeekToPosition(Self *self, void *, int32_t position);
    static int32_t __fastcall Seek(Self *self, void *, int32_t offset, uint32_t origin);
    static bool __fastcall Read(Self *self, void *, void *dst, uint32_t length);
    static bool __fastcall ReadWithCount(Self *self, void *, void *dst, uint32_t &length);
    static bool __fastcall Write(Self *self, void *, const void *src, uint32_t length);
    static bool __fastcall WriteWithCount(Self *self, void *, const void *src, uint32_t &length);
    static bool __fastcall Flush(Self *self, void *);
    static bool __fastcall SysFlush(Self *self, void *);
    static bool __fastcall Remove(Self *self, void *);
    static bool __fastcall Rename(Self *self, void *, const cIGZString &newPath);
    static bool __fastcall Exists(Self *self, void *);
    static bool __fastcall CopyFromPath(Self *self, void *, const cIGZString &sourcePath, uint8_t overwrite);
    static bool __fastcall CopyFromFile(Self *self, void *, const cIGZFile *sourceFile, uint8_t overwrite);
    static void __fastcall GetPath(const Self *self, void *, cIGZString &out);
    static void __fastcall SetPathString(Self *self, void *, const cIGZString &path);
    static void __fastcall SetPathChar(Self *self, void *, const char *path);
    static bool __fastcall GetOpenModes(const Self *self, void *, uint32_t *access, uint32_t *creation, uint32_t *sharing);
    static uintptr_t __fastcall GetBuffering(const Self *self, void *, int32_t *read, int32_t *write);
    static bool __fastcall SetBuffering(Self *self, void *, int32_t readSize, int32_t writeSize);
};

extern "C" const OwnedVTable ts2_cRZFile_vftable;
inline const void *cRZFile::OwnVTable() { return &ts2_cRZFile_vftable; }
