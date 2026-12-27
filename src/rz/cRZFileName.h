#pragma once
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <new>

// A file path split into its parts: five cRZString members, no vtable of its own (the class has no RTTI;
// the name is inferred from its use: drive / directory / name / extension plus the assembled path).
// Built from a path by resolving it to an absolute one (inifile::ResolvePathString) and splitting that.
// The getters normalise their part in place (a drive becomes "X:", a directory gets a leading and
// trailing separator, an extension a leading dot) before handing it out.
//
//   +0x00 mDrive   "X:" or empty           +0x60 mExt    ".ext" or empty
//   +0x20 mDir     "\dir\sub\" or empty    +0x80 mFull   the whole path, rebuilt by Assemble()
//   +0x40 mName    file name without ext
//
// A plain class (no virtual methods). The constructors and the destructor are out of line, as the game's are (its
// callers call 0x1c7f30 / 0x1c7ef4 / 0x1c0eb2), and those RVAs are hooked to them by their C names below.
class cRZFileName {
public:
    cRZFileName();                                 // 0x1c7f30: five empty strings (cRZFileName.cpp)
    explicit cRZFileName(const cRZString &path);   // 0x1c7ef4: five empty strings, then Init(path)
    ~cRZFileName();                                // 0x1c0eb2: the five strings, last first
    cRZFileName(const cRZFileName &) = delete;
    cRZFileName &operator=(const cRZFileName &) = delete;

    // Construction on raw storage for the holders not yet given a real member (placement new / an explicit
    // destructor call).
    cRZFileName *Construct(const cRZString *path) { return ::new (this) cRZFileName(*path); }
    cRZFileName *ConstructEmpty() { return ::new (this) cRZFileName(); }
    void Destruct() { this->~cRZFileName(); }

    bool Init(const cRZString *path);              // 0x1c8bb8 (always true)

    cRZString *GetDrive();          // 0x1c87ba: normalises the drive (returns this)
    cRZString *GetDirectory();      // 0x1c87ac
    cRZString *GetName();           // 0x1c8800: plain accessor, shared with other classes (4 bytes, not hookable)
    cRZString *GetNameSplit();      // 0x1c8674: splits mFull into mName if mName is empty and mFull is not
    cRZString *GetExtension();      // 0x1c87ed
    cRZString *GetExtensionSplit(); // 0x1c860b: splits mFull into mExt if empty and mFull is not, then normalises

    // 0x1c898e: mFull = the parts selected by `mask` concatenated (1 drive, 2 directory, 4 name, 8
    // extension; only the low byte of the stack argument is used), each part normalised on the way.
    void Assemble(uint32_t mask);
    // 0x1c882a: Assemble(0xf), then out is constructed as a copy of mFull. Returns out. out is raw memory.
    cRZString *GetFullPath(cRZString *out);
    // 0x1c87c7: the same with Assemble(3): drive and directory only.
    cRZString *GetDrivePath(cRZString *out);
    // 0x1c8804: the same with Assemble(0xc): name and extension only.
    cRZString *GetFileName(cRZString *out);

    // 0x1c8a0e / 0x1c8a65 / 0x1c8abb / 0x1c8b12 / 0x1c8b5f: setters (always return true). `parse` splits the input via SplitInto
    // instead of assigning directly (for SetDrivePath / SetFileName the original always splits when different).
    bool SetDirectory(const cRZString *dir, bool parse = false);
    bool SetDrivePath(const cRZString *path, bool parse = false);
    bool SetExtension(const cRZString *ext, bool parse = false);
    bool SetName(const cRZString *name, bool parse = false);
    bool SetFileName(const cRZString *fileName, bool parse = false);

    // 0x1c8132 / 0x1c7faa / 0x1c8344 / 0x1c8325 / 0x1c8151 / 0x1c8365: comparisons against another cRZFileName.
    // `byParts` compares component-by-component instead of the assembled path string.
    int32_t CompareDrive(cRZFileName *other);
    int32_t CompareDirectory(cRZFileName *other);
    int32_t CompareName(cRZFileName *other);
    int32_t CompareExtension(cRZFileName *other);
    int32_t CompareDrivePath(cRZFileName *other, bool byParts);
    int32_t CompareFullPath(cRZFileName *other, bool byParts);

    // 0x1c8936: the name is not empty and the assembled path is a canonical absolute one.
    bool IsAbsoluteFile();
    // 0x1c88cd: directory not empty, name and extension empty, assembled path canonical absolute.
    bool IsAbsoluteDirectory();

    // 0x1c8644: whether the assembled path names an existing file or directory (cRZFile::PathExists).
    bool Exists();

    // 0x1c1853: changes `name` so that dir + name + ext names nothing that exists yet: "name", else "name_1", "name_2" and
    // so on ("temp" is tried first for an empty name). False, and `name` unchanged, when the directory doesn't exist.
    static bool __cdecl MakeUniqueName(cRZString *name, cRZString *dir, const cRZString *ext);

    // 0x1c86fe / 0x1c86a1 / 0x1c875f: the in-place normalisers behind the getters (__stdcall, one argument).
    static void __stdcall NormaliseDrive(cRZString *drive);
    static void __stdcall NormaliseDirectory(cRZString *dir);
    static void __stdcall NormaliseExtension(cRZString *ext);

    // 0x1c39bc: appbase::SplitPath (0x1c3a97, in app/SplitPath) on full's text, assigning each non-null part string. __cdecl.
    static void __cdecl SplitInto(const cRZString *full, cRZString *drive, cRZString *dir, cRZString *name, cRZString *ext);

    // 0x1c0f3b: replaces every '\\' and '/' in the string with `separator`, then appends `separator`
    // unless the string now ends in '\\' or '/'. __cdecl, no meaningful return value.
    static void __cdecl NormaliseSeparators(cRZString *path, char separator);

    cRZString mDrive; // +0x00
    cRZString mDir;   // +0x20
    cRZString mName;  // +0x40
    cRZString mExt;   // +0x60
    cRZString mFull;  // +0x80
};

static_assert(sizeof(cRZFileName) == 0xa0, "cRZFileName layout: five cRZStrings");
static_assert(offsetof(cRZFileName, mFull) == 0x80, "cRZFileName layout: full path at 0x80");

// The constructors and the destructor as C names for their hook rows (`??0` / `??1`, /alternatename in
// cRZFileName.cpp and cRZFileName.size.cpp): converted callers call them directly, so a hook is the same body.
extern "C" const uint8_t cRZFileName_Constructor;      // 0x1c7f30
extern "C" const uint8_t cRZFileName_ConstructorPath;  // 0x1c7ef4
extern "C" const uint8_t cRZFileName_Destructor;       // 0x1c0eb2
