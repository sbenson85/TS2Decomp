#include "rz/cRZFileName.h"

#include "app/AppServices2.h"
#include "app/IniFile.h"
#include "app/SplitPath.h"
#include "rz/cRZFile.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_cRZFileName_ConstructorPath=??0cRZFileName@@QAE@ABVcRZString@@@Z")
#pragma comment(linker, "/alternatename:_cRZFileName_Destructor=??1cRZFileName@@QAE@XZ")

namespace {

bool IsSeparator(char c)
{
    return c == '\\' || c == '/';
}

// A cRZString on the stack that is built and destroyed like the game's (Construct / Destruct).
struct Temp {
    alignas(cRZString) unsigned char raw[sizeof(cRZString)];
    cRZString *S() { return reinterpret_cast<cRZString *>(raw); }
    ~Temp() { S()->Destruct(); }
};

} // namespace

// 0x1c39bc
void __cdecl cRZFileName::SplitInto(const cRZString *full, cRZString *drive, cRZString *dir, cRZString *name, cRZString *ext)
{
    char driveBuffer[4]; // the original keeps it in the first argument's stack slot
    char dirBuffer[256], nameBuffer[256], extBuffer[256];
    appbase::SplitPath(full->mString.c_str(), driveBuffer, dirBuffer, nameBuffer, extBuffer);
    if (drive) drive->mString.assign(driveBuffer, std::strlen(driveBuffer));
    if (dir) dir->mString.assign(dirBuffer, std::strlen(dirBuffer));
    if (name) name->mString.assign(nameBuffer, std::strlen(nameBuffer));
    if (ext) ext->mString.assign(extBuffer, std::strlen(extBuffer));
}

// 0x1c7ef4
cRZFileName::cRZFileName(const cRZString &path)
{
    Init(&path);
}

// 0x1c0eb2
cRZFileName::~cRZFileName() = default;

// 0x1c8bb8
bool cRZFileName::Init(const cRZString *path)
{
    inifile::ResolvePathString(&mFull, path, nullptr);
    SplitInto(&mFull, &mDrive, &mDir, &mName, &mExt);
    return true;
}

// 0x1c86fe
void __stdcall cRZFileName::NormaliseDrive(cRZString *drive)
{
    std::string &s = drive->mString;
    if (s.empty()) return;
    if (s.size() != 2) s.resize(2, 0);
    if (!std::isalpha(static_cast<unsigned char>(s[0]))) s[0] = 'C';
    s[1] = ':';
}

// 0x1c86a1
void __stdcall cRZFileName::NormaliseDirectory(cRZString *dir)
{
    std::string &s = dir->mString;
    if (s.empty()) return;
    if (!IsSeparator(s[0])) s.insert(0, "\\", 1);
    if (!IsSeparator(s[s.size() - 1])) s.append("\\", 1);
}

// 0x1c875f (inserts through std::string::insert(pos, count, char), the library's 0x1c8c11)
void __stdcall cRZFileName::NormaliseExtension(cRZString *ext)
{
    std::string &s = ext->mString;
    if (!s.empty() && s[0] != '.') s.insert(0, 1, '.');
}

// 0x1c87ba
cRZString *cRZFileName::GetDrive()
{
    NormaliseDrive(&mDrive);
    return &mDrive;
}

// 0x1c87ac
cRZString *cRZFileName::GetDirectory()
{
    NormaliseDirectory(&mDir);
    return &mDir;
}

// 0x1c8800
cRZString *cRZFileName::GetName()
{
    return &mName;
}

// 0x1c8674
cRZString *cRZFileName::GetNameSplit()
{
    if (mName.mString.empty() && !mFull.mString.empty())
        SplitInto(&mFull, nullptr, nullptr, &mName, nullptr);
    return &mName;
}

// 0x1c87ed
cRZString *cRZFileName::GetExtension()
{
    NormaliseExtension(&mExt);
    return &mExt;
}

// 0x1c860b
cRZString *cRZFileName::GetExtensionSplit()
{
    if (mExt.mString.empty() && !mFull.mString.empty())
        SplitInto(&mFull, nullptr, nullptr, nullptr, &mExt);
    NormaliseExtension(&mExt);
    return &mExt;
}

// 0x1c898e
void cRZFileName::Assemble(uint32_t mask)
{
    std::string &full = mFull.mString;
    full.clear();
    if (mask & 1) full.append(GetDrive()->mString);
    if (mask & 2) full.append(GetDirectory()->mString);
    if (mask & 4) full.append(GetName()->mString);
    if (mask & 8) full.append(GetExtension()->mString);
}

// 0x1c882a
cRZString *cRZFileName::GetFullPath(cRZString *out)
{
    Assemble(0xf);
    out->Construct(mFull, 0, 0xFFFFFFFF);
    return out;
}

// 0x1c87c7
cRZString *cRZFileName::GetDrivePath(cRZString *out)
{
    Assemble(3);
    out->Construct(mFull, 0, 0xFFFFFFFF);
    return out;
}

// 0x1c8936
bool cRZFileName::IsAbsoluteFile()
{
    Temp full;
    GetFullPath(full.S());
    return GetName()->mString.size() != 0 && inifile::IsCanonicalAbsolutePathString(full.S());
}

// 0x1c8644
bool cRZFileName::Exists()
{
    Temp full;
    GetFullPath(full.S());
    return cRZFile::PathExists(*full.S());
}

// 0x1c1853
bool __cdecl cRZFileName::MakeUniqueName(cRZString *name, cRZString *dir, const cRZString *ext)
{
    if (!as2::DirectoryExists(dir)) return false;

    cRZString candidate(*name);
    if (candidate.IsEmpty()) candidate.mString = "temp";

    cRZFileName file;
    file.SetDrivePath(dir);
    file.SetName(&candidate);
    file.SetExtension(ext);
    for (uint32_t suffix = 1; file.Exists(); ++suffix) {
        candidate.Sprintf("%s_%u", name->ToChar(), suffix); // from the caller's name: an empty one gives "_1"
        file.SetName(&candidate);
    }
    name->mString = candidate.mString;
    return true;
}

// 0x1c88cd
bool cRZFileName::IsAbsoluteDirectory()
{
    Temp full;
    cRZString *dir = GetDirectory();
    cRZString *ext = GetExtension();
    GetFullPath(full.S());
    return dir->mString.size() != 0 && GetName()->mString.size() == 0 && ext->mString.size() == 0 &&
           inifile::IsCanonicalAbsolutePathString(full.S());
}

// 0x1c0f3b
void __cdecl cRZFileName::NormaliseSeparators(cRZString *path, char separator)
{
    std::string &s = path->mString;
    for (char &c : s) {
        if (IsSeparator(c) && c != separator) c = separator;
    }
    // The end test looks at the already replaced text, so a separator that isn't itself '\\' or '/'
    // is appended even after a replaced trailing one.
    if (s.empty() || !IsSeparator(s[s.size() - 1])) s.append(1, separator);
}

// 0x1c8804
cRZString *cRZFileName::GetFileName(cRZString *out)
{
    Assemble(0xc);
    out->Construct(mFull, 0, ~0u);
    return out;
}

// 0x1c8a65
bool cRZFileName::SetDrivePath(const cRZString *path, bool /*parse*/)
{
    Temp current;
    GetDrivePath(current.S());
    if (path->mString != current.S()->mString) {
        SplitInto(path, &mDrive, &mDir, nullptr, nullptr);
    }
    return true;
}

// 0x1c8abb
bool cRZFileName::SetExtension(const cRZString *ext, bool parse)
{
    if (ext->mString != GetExtension()->mString) {
        if (parse) {
            SplitInto(ext, nullptr, nullptr, nullptr, &mExt);
        } else {
            mExt.mString.assign(ext->mString);
            NormaliseExtension(&mExt);
        }
    }
    return true;
}

// 0x1c8b12
bool cRZFileName::SetName(const cRZString *name, bool parse)
{
    if (name->mString != GetName()->mString) {
        if (parse) {
            SplitInto(name, nullptr, nullptr, &mName, nullptr);
        } else {
            mName.mString.assign(name->mString);
        }
    }
    return true;
}

// 0x1c8a0e
bool cRZFileName::SetDirectory(const cRZString *dir, bool parse)
{
    if (dir->mString != GetDirectory()->mString) {
        if (parse) {
            SplitInto(dir, nullptr, &mDir, nullptr, nullptr);
        } else {
            mDir.mString.assign(dir->mString);
            NormaliseDirectory(&mDir);
        }
    }
    return true;
}

// 0x1c8b5f
bool cRZFileName::SetFileName(const cRZString *fileName, bool /*parse*/)
{
    Temp current;
    GetFileName(current.S());
    if (fileName->mString != current.S()->mString) {
        SplitInto(fileName, nullptr, nullptr, &mName, &mExt);
    }
    return true;
}

namespace {

uint8_t SeparatorMask(const std::string &s)
{
    uint8_t mask = (s.find('/') != std::string::npos) ? 1u : 0u;
    if (s.find('\\') != std::string::npos) mask |= 2u;
    return mask;
}

void ReplaceBackslashes(cRZString &s)
{
    for (char &c : s.mString) {
        if (c == '\\') c = '/';
    }
}

bool NeedsSeparatorNormalisation(const std::string &a, const std::string &b)
{
    const uint8_t ma = SeparatorMask(a);
    const uint8_t mb = SeparatorMask(b);
    if (ma == 0 || mb == 0) return false;
    if (ma == mb && ma != 3u) return false;
    return true;
}

} // namespace

// 0x1c8132
int32_t cRZFileName::CompareDrive(cRZFileName *other)
{
    cRZString *a = GetDrive();
    cRZString *b = other->GetDrive();
    return a->CompareTo(*b->AsInterface(), false);
}

// 0x1c7faa
int32_t cRZFileName::CompareDirectory(cRZFileName *other)
{
    cRZString *a = GetDirectory();
    cRZString *b = other->GetDirectory();
    if (!NeedsSeparatorNormalisation(a->mString, b->mString)) {
        // ORIGINAL-BUG: 0x1c7faa passes caseSensitive=true on the direct path and false on the normalised path.
        return a->CompareTo(*b->AsInterface(), true);
    }
    cRZString copyA(*GetDirectory());
    cRZString copyB(*other->GetDirectory());
    ReplaceBackslashes(copyA);
    ReplaceBackslashes(copyB);
    return copyA.CompareTo(*copyB.AsInterface(), false);
}

// 0x1c8344
int32_t cRZFileName::CompareName(cRZFileName *other)
{
    return GetName()->CompareTo(*other->GetName()->AsInterface(), false);
}

// 0x1c8325
int32_t cRZFileName::CompareExtension(cRZFileName *other)
{
    cRZString *a = GetExtension();
    cRZString *b = other->GetExtension();
    return a->CompareTo(*b->AsInterface(), false);
}

// 0x1c8151
int32_t cRZFileName::CompareDrivePath(cRZFileName *other, bool byParts)
{
    if (byParts) {
        int32_t cmp = CompareDrive(other);
        if (cmp == 0) cmp = CompareDirectory(other);
        return cmp;
    }
    Temp a, b;
    GetDrivePath(a.S());
    other->GetDrivePath(b.S());
    if (!NeedsSeparatorNormalisation(a.S()->mString, b.S()->mString)) {
        return a.S()->CompareTo(*b.S()->AsInterface(), false);
    }
    Temp normA, normB;
    GetDrivePath(normA.S());
    other->GetDrivePath(normB.S());
    ReplaceBackslashes(*normA.S());
    ReplaceBackslashes(*normB.S());
    return normA.S()->CompareTo(*normB.S()->AsInterface(), false);
}

// 0x1c8365
int32_t cRZFileName::CompareFullPath(cRZFileName *other, bool byParts)
{
    if (byParts) {
        int32_t cmp = CompareDrive(other);
        if (cmp == 0) cmp = CompareDirectory(other);
        if (cmp == 0) cmp = CompareName(other);
        if (cmp == 0) cmp = CompareExtension(other);
        return cmp;
    }
    Temp a, b;
    GetFullPath(a.S());
    other->GetFullPath(b.S());
    if (!NeedsSeparatorNormalisation(a.S()->mString, b.S()->mString)) {
        return a.S()->CompareTo(*b.S()->AsInterface(), false);
    }
    Temp normA, normB;
    GetFullPath(normA.S());
    other->GetFullPath(normB.S());
    ReplaceBackslashes(*normA.S());
    ReplaceBackslashes(*normB.S());
    return normA.S()->CompareTo(*normB.S()->AsInterface(), false);
}
