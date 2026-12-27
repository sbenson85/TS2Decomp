// cTSIniFile (vtable 0xeb7220): constructor 0xcb2a20, destructor 0xcb2cc0, slots 6, 13 and 20 and their adapters,
// and the token reader 0x1ad676. See cTSIniFile.h.
#include "rz/cTSIniFile.h"

#include "app/AppInit.h"
#include "gz/cIGZFrameWork.h"
#include "rz/cRZCmdLine.h"
#include "rz/Singleton_20ddfb.h"

#include <cstring>
#include <new>

// Names for the compiler's symbols, for the hook rows (cTSIniFile.h).
#pragma comment(linker, "/alternatename:_ts2_cTSIniFile_vftable=??_7cTSIniFile@@6B@")
#pragma comment(linker, "/alternatename:_cTSIniFile_Constructor=??0cTSIniFile@@QAE@ABVcIGZString@@PBVcRZString@@@Z")
#pragma comment(linker, "/alternatename:_cTSIniFile_Destructor=??1cTSIniFile@@UAE@XZ")

namespace {

constexpr char kContextSwitch[] = "iniContext";
constexpr char kGameDataDirToken[] = "%GameDataDir%"; // 0xda6370
constexpr uint32_t kGameDataDirTokenLength = 13;

const cRZString &AsRZ(const cIGZString &s)
{
    return *reinterpret_cast<const cRZString *>(&s);
}

// A cRZString holding "<prefix>-<section>", the name the prefixed lookups use (the original builds it from the
// prefix's string with _Construct and two appends; the text is all that matters).
struct PrefixedName {
    cRZString name;
    PrefixedName(const cRZString &prefix, const cRZString &section) : name(prefix, 0, 0xffffffff)
    {
        name.mString.append("-", 1);
        name.mString.append(section.mString.c_str(), section.mString.size());
    }
    PrefixedName(const PrefixedName &) = delete;
};

} // namespace

// 0x1ad676.
bool cRZStringTokenizer::NextToken(char delimiter, cRZString *out)
{
    std::string &text = reinterpret_cast<cRZString *>(this)->mString;
    for (;;) {
        size_t found = text.find(delimiter, 0);
        if (found == std::string::npos) {
            if (text.size() == 0) return false;
            out->mString.erase(0);
            out->mString.swap(text);
            return true;
        }
        size_t next = text.find_first_not_of(delimiter, found);
        if (found != 0) {
            // 0x1ada98 is the library's assign(str, off, count) here (the library match names append and assign
            // alike; the differential test shows out is replaced).
            out->mString.assign(text, 0, found);
            text.erase(0, next);
            return true;
        }
        text.erase(0, next); // leading delimiters
    }
}

// 0xcb2a20.
cTSIniFile::cTSIniFile(const cIGZString &path, const cRZString *extra) : cRZIniFile(path)
{
    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    if (extra) mPrefixes.PushBackAny(*extra);

    cRZString value;
    bool present;
    {
        cRZString name(kContextSwitch);
        present = commandLine->IsSwitchPresent(name, value, true);
    }
    if (present) {
        cRZString token;
        while (reinterpret_cast<cRZStringTokenizer *>(&value)->NextToken(';', &token)) mPrefixes.PushBackAny(token);
    }
}

// 0xcb2cc0.
cTSIniFile::~cTSIniFile()
{
    mPrefixes.Tidy();
}

cTSIniFile *cTSIniFile::Construct(const cIGZString &path, const cRZString *extra)
{
    return ::new (static_cast<void *>(this)) cTSIniFile(path, extra);
}

void cTSIniFile::Destruct()
{
    this->cTSIniFile::~cTSIniFile();
}

// 0xcb2e90.
bool cTSIniFile::GetString(const cIGZString &sectionArg, const cIGZString &keyArg, cIGZString *outArg)
{
    const cRZString &section = AsRZ(sectionArg);
    cRZString *out = reinterpret_cast<cRZString *>(outArg);
    for (cRZString *prefix = mPrefixes.mFirst; prefix != mPrefixes.mLast; ++prefix) {
        PrefixedName name(*prefix, section);
        if (!cRZIniFile::GetString(name.name, keyArg, outArg)) continue;

        // A hit: "%GameDataDir%" in the value is replaced by the application's text option (found
        // case-insensitively through the string's own Find, slot 28).
        cRZString replacement;
        bool haveText = static_cast<uint8_t>(appinit::GetAppOptionText(appinit::kOptionQueryId,&replacement, 0, 0, 0xffffffffu)) != 0;
        int32_t at = out->AsInterface()->Find(kGameDataDirToken, 0, false);
        // ORIGINAL-BUG: a replacement text that itself contains the token makes this loop run forever.
        while (at != -1 && haveText) {
            out->mString.replace(static_cast<size_t>(at), kGameDataDirTokenLength, replacement.mString.data(), replacement.mString.size());
            at = out->AsInterface()->Find(kGameDataDirToken, 0, false);
        }
        return true;
    }
    return cRZIniFile::GetString(sectionArg, keyArg, outArg);
}

// 0xcb2d00.
bool cTSIniFile::ForEachKey(const cIGZString &sectionArg, KeyCallback callback, void *context)
{
    const cRZString &section = AsRZ(sectionArg);
    for (cRZString *prefix = mPrefixes.mFirst; prefix != mPrefixes.mLast; ++prefix) {
        PrefixedName name(*prefix, section);
        if (cRZIniFile::HasSection(name.name)) return cRZIniFile::ForEachKey(name.name, callback, context);
    }
    return cRZIniFile::ForEachKey(sectionArg, callback, context);
}

// 0xcb30f0.
bool cTSIniFile::HasSectionPrefixed(const cIGZString &sectionArg)
{
    const cRZString &section = AsRZ(sectionArg);
    for (cRZString *prefix = mPrefixes.mFirst; prefix != mPrefixes.mLast; ++prefix) {
        PrefixedName name(*prefix, section);
        if (cRZIniFile::HasSection(name.name)) return true;
    }
    return cRZIniFile::HasSection(sectionArg);
}

// The adapters: each runs our member qualified, whichever table the object carries.

cTSIniFile *__fastcall cTSIniFileAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSIniFile::~cTSIniFile();
    if (flags & 1) ::operator delete(self, cTSIniFile::kSize);
    return self;
}

bool __fastcall cTSIniFileAdapters::GetString(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                              cIGZString *out)
{
    return self->cTSIniFile::GetString(*section, *key, out);
}

bool __fastcall cTSIniFileAdapters::ForEachKey(Self *self, void *, const cIGZString *section,
                                               cRZIniFile::KeyCallback callback, void *context)
{
    return self->cTSIniFile::ForEachKey(*section, callback, context);
}

bool __fastcall cTSIniFileAdapters::HasSectionPrefixed(Self *self, void *, const cIGZString *section)
{
    return self->cTSIniFile::HasSectionPrefixed(*section);
}
