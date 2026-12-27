#pragma once
#include "game/owned.h"
#include "gz/cIGZFile.h"
#include "gz/cIGZString.h"
#include "rz/cRZIniFileTables.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>

// The game's .ini reader. The game's vtable: RVA 0xe617a4 (1.18.0.187), 20 slots; RTTI gives it no bases. Object
// size 0x40.
//
// mPath is the file's path; mSections indexes each [section] header line by its lowercased name (the file offset of
// the line), mNames maps the lowercased name to the name as written; mFile is the cIGZFile the lines come from, which
// the object holds a reference to; mOpenForWrite is the mode slot 19 last opened the file in.
//
// A real class (lane 261201r): the compiler lays its vtable (`??_7cRZIniFile@@6B@`, ours in every build) and its
// constructors and destructor store it; the game's table and ours are a vtable pair to the differential tests
// (tests/vt_pairs.h). The game's constructors and destructor are hooked to ours by C names (below), the slots to
// cRZIniFileAdapters, which run the members qualified on objects built with either table. Slots 1 and 3 (the path and
// the file getters) are folded with other classes in the image and never hooked.
//
// The slots call each other through the vtable where the original does, so the subclasses (cTSIniFile, and the
// game's cHitIniFile, vtable 0xe816a0) see their own overrides.
class cRZIniFile {
public:
    static constexpr uint32_t kVTable = 0xe617a4; // the game's
    static const void *OwnVTable();               // ours: the word our constructors store
    static constexpr uint32_t kSize = 0x40;

    // 0x9c5d11: copies the path, makes the two empty tables and a cRZFile on `path` (4 KB read buffer, no write
    // buffer). mOpenForWrite is left as it was.
    explicit cRZIniFile(const cIGZString &path);
    // 0x9c5df3: an empty path and a cRZFile without one; mOpenForWrite cleared.
    cRZIniFile();
    // 0x9c5d85: reads `file` (a reference taken; null makes a cRZFile without a path); mOpenForWrite left as it was.
    explicit cRZIniFile(cIGZFile *file);
    // 0x9c5e5d: closes the file when open and releases it, then the tables and the path. Like the original, IsOpen is
    // called before the file is checked for null.
    virtual ~cRZIniFile(); // slot 0 (the deleting destructor, 0x9c5eac): flags & 1 frees the 0x40 bytes
    cRZIniFile(const cRZIniFile &) = delete;
    cRZIniFile &operator=(const cRZIniFile &) = delete;

    // Construction on raw storage, for call sites still built by hand: placement new and an explicit destructor call.
    // Out of line (one function, not inlined into each caller), so a test can stand in for it.
    cRZIniFile *Construct(const cIGZString &path);
    void Destruct();

    virtual const cIGZString *GetPath() const;  // slot 1 (folded 0x18ea60): the path
    // Slot 2, 0x9c6b06: copies the path (clearing first, slot 5, when loaded).
    virtual void SetPath(const cIGZString &path);
    virtual cIGZFile *GetFile() const;           // slot 3 (folded 0x1694c0): the file, no reference taken
    // Slot 4, 0x9c6a73: clears (slot 5), then holds `file`; null makes a cRZFile on mPath.
    virtual bool SetFile(cIGZFile *file);
    // Slot 5, 0x9c5ecb: closes the file when open, empties the section table, marks it unloaded; returns 1.
    virtual bool Clear();
    // Slot 6, 0x9c679f: the value of (section, key), lowercased for the lookup, loaded on first use (slot 17); the
    // lines come from slot 18. `out` is written (a cRZString).
    virtual bool GetString(const cIGZString &section, const cIGZString &key, cIGZString *out);
    // Slot 7, 0x9c69ab: the value (slot 6) read with sscanf "%ld".
    virtual bool GetLong(const cIGZString &section, const cIGZString &key, int32_t *value);
    // Slot 8, 0x9c66b2: up to `size` bytes hex-decoded from the value into `out`; the byte count, or 0 when there is
    // no value or it is not hex.
    virtual uint32_t GetBinary(const cIGZString &section, const cIGZString &key, void *out, uint32_t size);
    // Slot 9, 0x9c6722: the whole value hex-decoded into a new[] block put in *out; its size, or 0 (and *out null)
    // when it is not hex.
    virtual uint32_t GetBinaryAlloc(const cIGZString &section, const cIGZString &key, void **out);
    // Slot 10, 0x9c6bbc: writes "key = value" into the file (cRZIniFileWrite.size.cpp): a new file gets the section
    // and the line; an unknown section is appended with the line; in a known section the key's line is replaced, or
    // the line goes before the next section or at the end of the file. False for an empty section or key, or when
    // the file cannot be loaded or opened for writing.
    virtual bool SetString(const cIGZString &section, const cIGZString &key, const cIGZString &value);
    // Slot 11, 0x9c75f5: the decimal text through slot 10; false for an empty name.
    virtual bool SetLong(const cIGZString &section, const cIGZString &key, int32_t value);
    // Slot 12, 0x9c6b28: `size` bytes as upper-case hex through slot 10 (SetString).
    virtual bool SetBinary(const cIGZString &section, const cIGZString &key, const void *data, uint32_t size);
    // Slot 13, 0x9c5ef2: each key=value of the section, in file order, to callback(key, value, context).
    using KeyCallback = void(__cdecl *)(const cIGZString *key, const cIGZString *value, void *context);
    virtual bool ForEachKey(const cIGZString &section, KeyCallback callback, void *context);
    // Slot 14, 0x9c615f: each section's name as written, in table order, to callback(name, empty, context).
    using SectionCallback = void(__cdecl *)(const cIGZString *name, const cIGZString *unused, void *context);
    virtual bool ForEachSection(SectionCallback callback, void *context);
    // Slot 15, 0x9c6a0e: whether the section is indexed. Returns false without clearing when the file cannot be
    // loaded; otherwise a disabled file is cleared again.
    virtual bool HasSection(const cIGZString &section);
    // Slot 16, 0x9c6aec: clears (slot 5) when disabled; returns 1.
    virtual bool SetEnabled(bool enabled);
    // Slot 17, 0x9c63da: opens the file when closed (slot 19), then indexes its [section] lines.
    virtual bool Load(bool write);
    // Slot 18, 0x9c623d: the next line into `out` (without its line break; following blank lines skipped); false at
    // the end of the file.
    virtual bool ReadLine(cIGZString *out);
    // Slot 19, 0x9c65f1: opens the file for reading, or reading and writing; retries for about two seconds while it
    // exists but cannot be opened.
    virtual bool Open(bool write);

    cRZString mPath;               // 0x04
    bool mEnabled = true;          // 0x24: set by slot 16
    bool mLoaded = false;          // 0x25: the sections are indexed
    rzini::SectionTable mSections; // 0x28
    rzini::SecondTable mNames;     // 0x30: only the destructor empties it
    cIGZFile *mFile = nullptr;     // 0x38
    bool mOpenForWrite;            // 0x3c: set by slot 19 (and the default constructor)

private:
    void ClearIfDisabled();
    bool EnsureLoaded(); // loaded already, or loads now (slot 17, for reading); a failed load clears a disabled object
};

static_assert(offsetof(cRZIniFile, mPath) == 0x04, "cRZIniFile layout: the path after the vptr");
static_assert(offsetof(cRZIniFile, mEnabled) == 0x24 && offsetof(cRZIniFile, mLoaded) == 0x25, "cRZIniFile layout");
static_assert(offsetof(cRZIniFile, mSections) == 0x28 && offsetof(cRZIniFile, mNames) == 0x30, "cRZIniFile layout");
static_assert(offsetof(cRZIniFile, mFile) == 0x38 && offsetof(cRZIniFile, mOpenForWrite) == 0x3c, "cRZIniFile layout");
static_assert(sizeof(cRZIniFile) == cRZIniFile::kSize, "cRZIniFile layout");

// The constructors and destructor as C names for their hook rows (`??0` / `??1`, cRZIniFileRead.size.cpp,
// /alternatename): the game's RVAs are these functions themselves.
extern "C" const uint8_t cRZIniFile_Constructor;        // 0x9c5d11 (path)
extern "C" const uint8_t cRZIniFile_DefaultConstructor; // 0x9c5df3
extern "C" const uint8_t cRZIniFile_FileConstructor;    // 0x9c5d85
extern "C" const uint8_t cRZIniFile_Destructor;         // 0x9c5e5d

// The game's slot RVAs (src/hook/tables/cRZIniFile.cpp): `this` in ecx (an object built with the game's table or
// ours), each running the member qualified, never through the object's vtable.
struct cRZIniFileAdapters {
    using Self = cRZIniFile;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x9c5eac
    static void __fastcall SetPath(Self *self, void *, const cIGZString *path);      // 0x9c6b06
    static bool __fastcall SetFile(Self *self, void *, cIGZFile *file);              // 0x9c6a73
    static bool __fastcall Clear(Self *self);                                        // 0x9c5ecb
    static bool __fastcall GetString(Self *self, void *, const cIGZString *section, const cIGZString *key, cIGZString *out); // 0x9c679f
    static bool __fastcall GetLong(Self *self, void *, const cIGZString *section, const cIGZString *key, int32_t *value);    // 0x9c69ab
    static uint32_t __fastcall GetBinary(Self *self, void *, const cIGZString *section, const cIGZString *key, void *out, uint32_t size); // 0x9c66b2
    static uint32_t __fastcall GetBinaryAlloc(Self *self, void *, const cIGZString *section, const cIGZString *key, void **out);         // 0x9c6722
    static bool __fastcall SetString(Self *self, void *, const cIGZString *section, const cIGZString *key, const cIGZString *value);     // 0x9c6bbc
    static bool __fastcall SetLong(Self *self, void *, const cIGZString *section, const cIGZString *key, int32_t value);                 // 0x9c75f5
    static bool __fastcall SetBinary(Self *self, void *, const cIGZString *section, const cIGZString *key, const void *data, uint32_t size); // 0x9c6b28
    static bool __fastcall ForEachKey(Self *self, void *, const cIGZString *section, cRZIniFile::KeyCallback callback, void *context);      // 0x9c5ef2
    static bool __fastcall ForEachSection(Self *self, void *, cRZIniFile::SectionCallback callback, void *context);                       // 0x9c615f
    static bool __fastcall HasSection(Self *self, void *, const cIGZString *section); // 0x9c6a0e
    static bool __fastcall SetEnabled(Self *self, void *, bool enabled);              // 0x9c6aec
    static bool __fastcall Load(Self *self, void *, bool write);                      // 0x9c63da
    static bool __fastcall ReadLine(Self *self, void *, cIGZString *out);             // 0x9c623d
    static bool __fastcall Open(Self *self, void *, bool write);                      // 0x9c65f1
};

// Our vtable's address as a link-time constant: a name for `??_7cRZIniFile@@6B@` (cRZIniFileRead.size.cpp).
extern "C" const OwnedVTable ts2_cRZIniFile_vftable;
inline const void *cRZIniFile::OwnVTable() { return &ts2_cRZIniFile_vftable; }

// The hex text of the binary slots (__cdecl). 0x1afb5e: two characters per byte, high nibble first, '0'-'9',
// 'A'-'F', 'a'-'f'; anything else counts as 0 and makes the result false; `length` odd reads the character after.
bool __cdecl IniHexDecode(const char *text, uint32_t length, uint8_t *out);
// 0x1afbd7: two upper-case hex digits per byte, then a '0' (not a terminator) at out[2 * length].
void __cdecl IniHexEncode(const uint8_t *data, uint32_t length, char *out);

// The blank trims as free functions (the hooked members below forward to them; new callers use these).
namespace rzini {
void TrimLeading(cRZString &s);  // erases leading spaces and tabs
void TrimTrailing(cRZString &s); // erases trailing spaces and tabs
void TrimBoth(cRZString &s);     // both
// 0x1ad555: the text before the first `delimiter` goes to `prefix` and is erased from `text` together with the
// delimiter; no delimiter found: `prefix` is empty; a null or empty delimiter: `prefix` is a copy of the whole.
void SplitOff(cRZString &text, const char *delimiter, cRZString &prefix);
} // namespace rzini

// The string helpers GetString uses (cRZString methods in the original, not vtable slots). `this` is the
// cRZString; the struct holds no data. All __thiscall.
struct cRZIniStringHelpers {
    void TrimLeading();                                  // 0x1ad11d: erases leading spaces and tabs
    void TrimTrailing();                                 // 0x1ad307: erases trailing spaces and tabs
    void TrimBoth();                                     // 0x1ad83c: TrimLeading then TrimTrailing
    // 0x1ad555 (ret 8): the text before the first `delimiter` goes to *out and is erased from this together with
    // the delimiter; no delimiter found: *out is empty; a null or empty delimiter: *out is a copy of the whole.
    cRZString *SplitOff(cRZString *out, const char *delimiter);
};
