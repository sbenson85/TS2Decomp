// cHitFileNameToResKeyConverter (lane 261223o): see cHitFileNameToResKeyConverter.h. The game built this module for size (/O1).
#include "audio/cHitFileNameToResKeyConverter.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "misc/HexParse.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>
#include <string_view>

namespace {

constexpr size_t kIdDigits = 8;

// The name of a file without its directory and extension.
std::string BaseName(const cIGZString &path)
{
    return cRZFileName(cRZString(path)).GetName()->ToChar();
}

bool AreHexDigits(std::string_view text)
{
    return std::all_of(text.begin(), text.end(), [](char c) { return std::strchr("0123456789abcdefABCDEF", c) != nullptr; });
}

} // namespace

// slot 0 (folded 0x234055)
bool cHitFileNameToResKeyConverter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIGZFileNameToResKeyConverter::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2 (folded 0x1f6db0)
uint32_t cHitFileNameToResKeyConverter::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// slot 3 (folded 0x1f6b00)
bool cHitFileNameToResKeyConverter::IsResourceFileName(const cIGZString *, cIGZUnknown *segment)
{
    return static_cast<cIGZPersistDBSegmentDirectoryFiles *>(segment)->GetExtensionMap() != nullptr;
}

// slot 4, 0xb2aeab
bool cHitFileNameToResKeyConverter::KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment)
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
    if (id == 0) {
        const uint64_t high = StringKeyParser::Crc32(stem.ToChar(), true);
        id = high << 32 | StringKeyParser::Crc24(stem.ToChar(), false) | 0xff000000;
    }
    key->type = type;
    key->group = directory->GetGroupID();
    key->instance = static_cast<uint32_t>(id);
    key->resource = static_cast<uint32_t>(id >> 32);
    return true;
}

// slot 7, 0xb2afec
bool cHitFileNameToResKeyConverter::EndsInId(const cIGZString *name)
{
    const std::string base = BaseName(*name);
    return base.size() >= kIdDigits && AreHexDigits(std::string_view(base).substr(base.size() - kIdDigits));
}

// slot 8, 0xb2b0a5
bool cHitFileNameToResKeyConverter::BeginsWithId(const cIGZString *name)
{
    const std::string base = BaseName(*name);
    return base.size() >= kIdDigits && AreHexDigits(std::string_view(base).substr(0, kIdDigits));
}

// slot 9, 0xb2b268
uint64_t cHitFileNameToResKeyConverter::IdFromFileName(const cIGZString *name)
{
    if (EndsInId(name)) {
        const std::string base = BaseName(*name);
        return hexparse::ParseHex32(base.c_str() + base.size() - kIdDigits);
    }
    if (BeginsWithId(name)) return hexparse::ParseHex32(BaseName(*name).substr(0, kIdDigits).c_str());
    return 0;
}

// 0xb2a7f6
cHitFileNameToResKeyConverter *__fastcall cHitFileNameToResKeyConverterAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cHitFileNameToResKeyConverter;
}
