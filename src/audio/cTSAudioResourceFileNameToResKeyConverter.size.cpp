// cTSAudioResourceFileNameToResKeyConverter: see cTSAudioResourceFileNameToResKeyConverter.h. The game built this module for
// size (/O1).
#include "audio/cTSAudioResourceFileNameToResKeyConverter.h"

#include "audio/cTSAudioAmbienceProperties.h" // HashName
#include "gz/cGZPersistResourceManager.h"     // cGZPersistResourceKey
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "misc/HexParse.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"

#include <string>

namespace {

constexpr size_t kIdDigits = 8;

// The name of a file without its directory and extension.
std::string BaseName(const cIGZString &path) { return cRZFileName(cRZString(path)).GetName()->ToChar(); }

bool IsId(const std::string &text)
{
    return text.size() == kIdDigits && text.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
}

// The first and the last eight characters of a name; the whole of a shorter one.
std::string FirstDigits(const std::string &name) { return name.substr(0, kIdDigits); }
std::string LastDigits(const std::string &name) { return name.size() < kIdDigits ? name : name.substr(name.size() - kIdDigits); }

} // namespace

cTSAudioResourceFileNameToResKeyConverter::cTSAudioResourceFileNameToResKeyConverter() = default;
cTSAudioResourceFileNameToResKeyConverter::~cTSAudioResourceFileNameToResKeyConverter() = default;

cTSAudioResourceFileNameToResKeyConverter *__cdecl cTSAudioResourceFileNameToResKeyConverter::Create()
{
    return new cTSAudioResourceFileNameToResKeyConverter;
}

bool cTSAudioResourceFileNameToResKeyConverter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIGZFileNameToResKeyConverter::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSAudioResourceFileNameToResKeyConverter::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSAudioResourceFileNameToResKeyConverter::IsResourceFileName(const cIGZString *, cIGZUnknown *segment)
{
    return static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment)->GetExtensionMap() != nullptr;
}

bool cTSAudioResourceFileNameToResKeyConverter::KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key,
                                                                cIGZUnknown *segment)
{
    auto *const directory = static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment);
    cIGZPersistRESIDtoExtensionMap *const extensions = directory->GetExtensionMap();
    if (!extensions) return false;

    cRZFileName file{cRZString(*name)};
    const cRZString stem(*file.GetNameSplit());
    const cRZString extension(*file.GetExtensionSplit());
    uint32_t type;
    if (!extensions->GetTypeForExtension(extension, &type)) return false;

    uint64_t id = IdFromFileName(name);
    if (id == 0) id = audioambience::HashName(stem).Id();
    *key = {type, directory->GetGroupID(), static_cast<uint32_t>(id), static_cast<uint32_t>(id >> 32)};
    return true;
}

bool cTSAudioResourceFileNameToResKeyConverter::EndsInId(const cIGZString *name) { return IsId(LastDigits(BaseName(*name))); }

bool cTSAudioResourceFileNameToResKeyConverter::BeginsWithId(const cIGZString *name)
{
    return IsId(FirstDigits(BaseName(*name)));
}

uint64_t cTSAudioResourceFileNameToResKeyConverter::IdFromFileName(const cIGZString *name)
{
    if (EndsInId(name)) return hexparse::ParseHex32(LastDigits(BaseName(*name)).c_str());
    if (BeginsWithId(name)) return hexparse::ParseHex32(FirstDigits(BaseName(*name)).c_str());
    return 0;
}
