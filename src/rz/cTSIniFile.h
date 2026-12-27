#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cTSIniFile: the game's .ini reader with section prefixes. The game's vtable: RVA 0xeb7220 (1.18.0.187), 21 slots:
// cRZIniFile's 20 with 0 (the destructor), 6 (GetString) and 13 (ForEachKey) overridden, and a new slot 20
// (HasSectionPrefixed).
//
// Layout: cRZIniFile's 0x40 bytes, then at 0x40 a vector<cRZString> of prefixes (the type the command line also
// uses). The constructor fills the prefixes from the extra argument and from the command-line switch "iniContext" (a
// ';'-separated list). Every lookup tries "<prefix>-<section>" for each prefix, in order, before the plain section
// name.
//
// A real class (lane 261201r), paired with the game's table in the differential tests like cRZIniFile. The
// overrides call the base slots directly (qualified), like the original.
class cTSIniFile : public cRZIniFile {
public:
    static constexpr uint32_t kVTable = 0xeb7220; // the game's
    static const void *OwnVTable();               // ours
    static constexpr uint32_t kSize = 0x4c;

    // 0xcb2a20: path as for cRZIniFile; `extra`, when not null, is the first prefix.
    cTSIniFile(const cIGZString &path, const cRZString *extra);
    // 0xcb2cc0: the prefixes freed, then cRZIniFile's destructor.
    ~cTSIniFile() override; // slot 0 (the deleting destructor, 0xcb2ce0): flags & 1 frees the 0x4c bytes

    // Construction on raw storage, for call sites still built by hand (out of line, so a test can stand in for it).
    cTSIniFile *Construct(const cIGZString &path, const cRZString *extra);
    void Destruct();

    // Slot 6, 0xcb2e90: the first prefixed section with the key wins (with "%GameDataDir%" in its value replaced);
    // otherwise the plain section.
    bool GetString(const cIGZString &section, const cIGZString &key, cIGZString *out) override;
    // Slot 13, 0xcb2d00: the first prefix that has the section decides which name the base walk gets.
    bool ForEachKey(const cIGZString &section, KeyCallback callback, void *context) override;
    // Slot 20, 0xcb30f0: whether any prefixed name, or the plain one, is a section.
    virtual bool HasSectionPrefixed(const cIGZString &section);

    cRZStringVector mPrefixes{}; // 0x40
};

static_assert(sizeof(cTSIniFile) == cTSIniFile::kSize, "cTSIniFile size");
static_assert(offsetof(cTSIniFile, mPrefixes) == 0x40, "cTSIniFile layout");

// The constructor and destructor as C names for their hook rows (cTSIniFile.cpp, /alternatename).
extern "C" const uint8_t cTSIniFile_Constructor; // 0xcb2a20
extern "C" const uint8_t cTSIniFile_Destructor;  // 0xcb2cc0

// The game's slot RVAs (src/hook/tables/AppServicesBlockers.cpp), running the members qualified.
struct cTSIniFileAdapters {
    using Self = cTSIniFile;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0xcb2ce0
    static bool __fastcall GetString(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                     cIGZString *out);                                // 0xcb2e90
    static bool __fastcall ForEachKey(Self *self, void *, const cIGZString *section, cRZIniFile::KeyCallback callback,
                                      void *context);                                 // 0xcb2d00
    static bool __fastcall HasSectionPrefixed(Self *self, void *, const cIGZString *section); // 0xcb30f0
};

// Our vtable's address as a link-time constant: a name for `??_7cTSIniFile@@6B@` (cTSIniFile.cpp).
extern "C" const OwnedVTable ts2_cTSIniFile_vftable;
inline const void *cTSIniFile::OwnVTable() { return &ts2_cTSIniFile_vftable; }

// 0x1ad676 (__thiscall, ret 8; `this` is a cRZString): takes the next ';'-style token off the front of the
// string. Leading delimiters are dropped; the text up to the next delimiter is assigned to out->mString, and
// the token and the delimiter run after it are erased from the string. With no delimiter left, the rest of the
// text is moved into out (out is cleared first, and the string ends up with out's old buffer). False when
// nothing is left.
struct cRZStringTokenizer {
    bool NextToken(char delimiter, cRZString *out);
};
