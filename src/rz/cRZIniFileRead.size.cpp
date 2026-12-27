// cRZIniFile construction, destruction and the value read (slot 6), with the string helpers the read uses.
// See cRZIniFile.h for the layout; slots 2, 4, 7, 11, 16 and the adapters are in cRZIniFile.size.cpp.
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZIniFileTables.h"

#include <cstring>
#include <map>
#include <new>

// Names for the compiler's symbols, for the hook rows (cRZIniFile.h).
#pragma comment(linker, "/alternatename:_ts2_cRZIniFile_vftable=??_7cRZIniFile@@6B@")
#pragma comment(linker, "/alternatename:_cRZIniFile_Constructor=??0cRZIniFile@@QAE@ABVcIGZString@@@Z")
#pragma comment(linker, "/alternatename:_cRZIniFile_DefaultConstructor=??0cRZIniFile@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZIniFile_FileConstructor=??0cRZIniFile@@QAE@PAVcIGZFile@@@Z")
#pragma comment(linker, "/alternatename:_cRZIniFile_Destructor=??1cRZIniFile@@UAE@XZ")

namespace {

using rzini::IniKey;
using rzini::SecondTable;
using rzini::SectionTable;

const cRZString &AsRZ(const cIGZString &s)
{
    return *reinterpret_cast<const cRZString *>(&s);
}

// 0x14205a: assign through (data, size), and not at all to itself.
void AssignString(std::string &dst, const std::string &src)
{
    if (&dst != &src) dst.assign(src.c_str(), src.size());
}

constexpr const char kBlanks[] = " \t"; // 0xda2624

constexpr int32_t kReadBuffer = 0x1000; // the file's read buffer; no write buffer

// A cRZFile without a path, as its interface. The game checks the allocation (dead with a throwing new).
cIGZFile *NewFile()
{
    return new cRZFile;
}

} // namespace

// 0x1ad11d.
void rzini::TrimLeading(cRZString &text)
{
    std::string &s = text.mString;
    s.erase(0, s.find_first_not_of(kBlanks, 0));
}

// 0x1ad307: find_last_not_of from the end; +1 wraps to 0 (erase everything) when there is none.
void rzini::TrimTrailing(cRZString &text)
{
    std::string &s = text.mString;
    s.erase(s.find_last_not_of(kBlanks, std::string::npos) + 1);
}

// 0x1ad83c.
void rzini::TrimBoth(cRZString &text)
{
    TrimLeading(text);
    TrimTrailing(text);
}

void cRZIniStringHelpers::TrimLeading() { rzini::TrimLeading(*reinterpret_cast<cRZString *>(this)); }
void cRZIniStringHelpers::TrimTrailing() { rzini::TrimTrailing(*reinterpret_cast<cRZString *>(this)); }
void cRZIniStringHelpers::TrimBoth() { rzini::TrimBoth(*reinterpret_cast<cRZString *>(this)); }

// 0x1ad555.
void rzini::SplitOff(cRZString &text, const char *delimiter, cRZString &prefix)
{
    const size_t length = delimiter ? std::strlen(delimiter) : 0;
    if (length == 0) {
        prefix.mString.assign(text.mString);
        return;
    }
    const size_t found = text.mString.find(delimiter, 0, length);
    if (found == std::string::npos) {
        prefix.mString.clear();
        return;
    }
    // Like the original, the piece is cut into a temporary and copied to `prefix` (the test sees the allocations).
    const cRZString piece(text, 0, static_cast<uint32_t>(found));
    text.mString.erase(0, found + length);
    prefix.mString.assign(piece.mString);
}

cRZString *cRZIniStringHelpers::SplitOff(cRZString *out, const char *delimiter)
{
    out->Construct();
    rzini::SplitOff(*reinterpret_cast<cRZString *>(this), delimiter, *out);
    return out;
}

// 0x9c5d11. The game allocates the file with operator new(0x9c) and does not check for failure.
cRZIniFile::cRZIniFile(const cIGZString &path) : mPath(AsRZ(path), 0, 0xffffffff)
{
    mFile = new cRZFile(path);
    mFile->AddRef();
    mFile->SetBuffering(kReadBuffer, 0);
}

// 0x9c5df3.
cRZIniFile::cRZIniFile() : mOpenForWrite(false)
{
    mFile = NewFile();
    mFile->AddRef();
    mFile->SetBuffering(kReadBuffer, 0);
}

// 0x9c5d85.
cRZIniFile::cRZIniFile(cIGZFile *file)
{
    mFile = file;
    if (!file) mFile = NewFile();
    mFile->AddRef();
    mFile->SetBuffering(kReadBuffer, 0);
}

// 0x9c5e5d. Like the original, never checks mFile for null before the first call (every constructor makes one).
// The members go after the body: the second table, the section table, the path.
cRZIniFile::~cRZIniFile()
{
    if (mFile->IsOpen()) mFile->Close();
    if (mFile) {
        mFile->Release();
        mFile = nullptr;
    }
}

cRZIniFile *cRZIniFile::Construct(const cIGZString &path)
{
    return ::new (static_cast<void *>(this)) cRZIniFile(path);
}

void cRZIniFile::Destruct()
{
    this->cRZIniFile::~cRZIniFile();
}

// 0x9c679f.
bool cRZIniFile::GetString(const cIGZString &sectionArg, const cIGZString &keyArg, cIGZString *outArg)
{
    cRZString *out = reinterpret_cast<cRZString *>(outArg);
    if (!mLoaded && !Load(false)) {
        ClearIfDisabled();
        return false;
    }

    cRZString sectionLower(AsRZ(sectionArg), 0, 0xffffffff);
    reinterpret_cast<cRZStringHelpers *>(&sectionLower)->LowerCase();
    cRZString keyLower(AsRZ(keyArg), 0, 0xffffffff);
    reinterpret_cast<cRZStringHelpers *>(&keyLower)->LowerCase();

    auto it = mSections.find(*reinterpret_cast<const IniKey *>(&sectionLower));
    const bool usable = it != mSections.end() &&
                        static_cast<uint32_t>(mFile->SeekToPosition(static_cast<int32_t>(it->second))) < mFile->Length();
    if (!usable) {
        ClearIfDisabled();
        return false;
    }

    bool result = false;
    cRZString lineKey;
    cRZString line;
    auto *lineHelpers = reinterpret_cast<cRZIniStringHelpers *>(&line);
    bool more = ReadLine(&line); // the section's own header line
    while (more) {
        more = ReadLine(&line);
        if (!more) break;
        lineHelpers->TrimLeading();
        if (line.mString.empty()) continue;
        char first = line.mString[0];
        if (first == ';') continue;
        if (first == '[') {
            line.mString.resize(0, 0);
            break;
        }
        cRZString prefix;
        lineHelpers->SplitOff(&prefix, "=");
        AssignString(lineKey.mString, prefix.mString);
        reinterpret_cast<cRZIniStringHelpers *>(&lineKey)->TrimTrailing();
        reinterpret_cast<cRZStringHelpers *>(&lineKey)->LowerCase();
        if (lineKey.mString == keyLower.mString) {
            lineHelpers->TrimBoth();
            AssignString(out->mString, line.mString);
            result = true;
            break;
        }
    }
    ClearIfDisabled();
    return result;
}
