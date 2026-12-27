// DynamicLibraryList (src/ts/DynamicLibraryList.h).
#include "ts/DynamicLibraryList.h"

#include "app/AppInit.h"
#include "app/IniFile.h"
#include "app/ReportFinish.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cTSIniFile.h"

#include <new>

namespace {

// The option naming the directory the libraries are in.
constexpr uint32_t kOptionLibraryDirectory = 0x6bcfce93;
// "." (its first character is used) and the one-character path separator the DLLs lines put after a directory.
constexpr char kDotText[] = ".";
constexpr char kPathSeparator = '/';
// GetAppOptionText's arguments for a string option.
constexpr uint32_t kOptionAsString = 1;
constexpr uint32_t kOptionNoDefault = 0;
constexpr uint32_t kOptionAllBits = 0xffffffff;

// The cRZString helper 0x1ad622 (ret 8): the text before the first `delimiter` into `head` and removed from `text`
// with the delimiter; without one, all of `text` moves to `head` (head cleared, then the two swapped).
bool SplitAt(std::string &text, char delimiter, std::string &head)
{
    const size_t at = text.find(delimiter);
    if (at == std::string::npos) {
        head.erase(0);
        text.swap(head);
        return false;
    }
    head.assign(text, 0, at);
    text.erase(0, at + 1);
    return true;
}

// cIGZCOM::AddLibrary of the root COM director.
uint8_t AddToDirector(const cRZString &path)
{
    cIGZCOM *const com = GZCOM();
    return com->AddLibrary(*path.AsInterface());
}

} // namespace

namespace dynlib {

void __cdecl AddConfiguration(const cIGZString *key, const cIGZString *value, void *list)
{
    Text name(*key);
    cRZString val(*value);
    static_cast<DynamicLibraryList *>(list)->mConfigurations[name].s.mString = val.mString;
}

void __cdecl AddLibraryLine(const cIGZString *key, const cIGZString *value, void *list)
{
    DynamicLibraryList *const self = static_cast<DynamicLibraryList *>(list);
    uint8_t required;
    {
        cRZString word("required");
        required = key->CompareTo(*word.AsInterface(), false) == 0;
    }
    cRZString configuration(*value);
    cRZString file;
    SplitAt(configuration.mString, ',', file.mString);
    const auto found = self->mConfigurations.find(configuration.mString);
    std::string prefix;
    if (found == self->mConfigurations.end()) {
        prefix.assign(kDotText, 1);
    } else {
        prefix = found->second.s.mString;
    }
    prefix.push_back(kPathSeparator);
    file.mString = prefix + file.mString;
    cRZString full;
    cRZString directory;
    appinit::GetAppOptionText(kOptionLibraryDirectory, &directory,
                             kOptionAsString, kOptionNoDefault, kOptionAllBits);
    inifile::CombinePathString(&full, &file, &directory);
    self->Add(&full, required);
}

} // namespace dynlib

using dynlib::Library;
using dynlib::Text;

void DynamicLibraryList::Add(const cRZString *path, uint8_t required)
{
    mLibraries.push_back(Library(*path, required));
}

bool DynamicLibraryList::ReadConfiguration(const cIGZString *path, const cRZString *configuration)
{
    cTSIniFile ini(*path, configuration);
    bool found = false;
    {
        cRZString section("Configurations");
        if (ini.HasSectionPrefixed(*section.AsInterface())) {
            ini.ForEachKey(*section.AsInterface(), &dynlib::AddConfiguration, this);
        }
        section.mString.assign("DLLs");
        if (ini.HasSectionPrefixed(*section.AsInterface())) {
            found = true;
            ini.ForEachKey(*section.AsInterface(), &dynlib::AddLibraryLine, this);
        }
    }
    return found;
}

void DynamicLibraryList::RequireVersion(const cRZString *path, const cRZString *version, uint8_t required)
{
    cRZFileName fileName(*path);
    {
        cRZString name(*fileName.GetName());
        rzstring::LowerCase(name);
        if (required) {
            mVersions[Text(name)].s.mString = version->mString;
        } else {
            const auto found = mVersions.find(name.mString);
            if (found != mVersions.end()) mVersions.erase(found);
        }
    }
}

bool DynamicLibraryList::LoadAll()
{
    bool all = true;
    for (Library &library : mLibraries) {
        if (library.mLoaded) continue;
        if (!library.mRequired && !cRZFile::PathExists(*library.mPath.s.AsInterface())) continue;
        cRZFileName fileName(library.mPath.s);
        {
            cRZString name(*fileName.GetName());
            rzstring::LowerCase(name);
            const auto found = mVersions.find(name.mString);
            if (found == mVersions.end()) {
                library.mLoaded = AddToDirector(library.mPath.s);
            } else {
                alignas(appbase::cRZVersion) unsigned char versionBytes[sizeof(appbase::cRZVersion)];
                appbase::cRZVersion *const fileVersion = reinterpret_cast<appbase::cRZVersion *>(versionBytes);
                fileVersion->ConstructFromPath(&library.mPath.s);
                {
                    cRZString text;
                    fileVersion->GetFileVersion(&text);
                    if (text.IsEqual(*found->second.s.AsInterface(), true)) {
                        library.mLoaded = AddToDirector(library.mPath.s);
                    }
                }
                fileVersion->Destruct();
            }
        }
        if (library.mRequired && !library.mLoaded) all = false;
    }
    return all;
}

void DynamicLibraryList::Report() const
{
    // The original builds a "Have (NOT) Loaded " + "Required/Optional DLL " line per library in a local string and
    // drops it (the log call is compiled out of this build): nothing to do.
}

// ---- adapters ----

DynamicLibraryList *__fastcall DynamicLibraryListAdapters::Construct(void *memory, void *)
{
    return ::new (memory) DynamicLibraryList();
}

uint8_t __fastcall DynamicLibraryListAdapters::Destruct(DynamicLibraryList *self, void *)
{
    self->~DynamicLibraryList();
    return 0;
}

void __fastcall DynamicLibraryListAdapters::Add(DynamicLibraryList *self, void *, const cRZString *path, uint32_t required)
{
    self->Add(path, static_cast<uint8_t>(required));
}

bool __fastcall DynamicLibraryListAdapters::ReadConfiguration(DynamicLibraryList *self, void *, const cIGZString *path,
                                                              const cRZString *configuration)
{
    return self->ReadConfiguration(path, configuration);
}

void __fastcall DynamicLibraryListAdapters::RequireVersion(DynamicLibraryList *self, void *, const cRZString *path,
                                                           const cRZString *version, uint32_t required)
{
    self->RequireVersion(path, version, static_cast<uint8_t>(required));
}

bool __fastcall DynamicLibraryListAdapters::LoadAll(DynamicLibraryList *self, void *)
{
    return self->LoadAll();
}

void __fastcall DynamicLibraryListAdapters::Report(const DynamicLibraryList *self, void *)
{
    self->Report();
}
