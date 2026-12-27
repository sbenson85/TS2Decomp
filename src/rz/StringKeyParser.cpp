#include "rz/StringKeyParser.h"
#include "game/game.h"
#include "gz/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h" // nRZSceneGraph::cGroupNameTranslationProvider

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctype.h>
#include <string.h>

namespace {

// The parser's statics are owned (StringKeyParser.h): ts2_rva_10f51d0 and ts2_rva_10f55d0 are the CRC24 and CRC32
// tables (256 dwords each), ts2_rva_10f59d0 their built byte, ts2_rva_10f8f2c the cached service object and
// ts2_rva_10718c8 the 14-entry name table.
constexpr uint32_t kEntryCount = 14;

constexpr uint32_t kCrc24Poly = 0x1864cfb;
constexpr uint32_t kCrc24Seed = 0xb704ce;
constexpr uint32_t kCrc32Poly = 0x4c11db7;

// The 5-character resource-type suffixes the parser knows (the originals' literals sit at 0xe7ce3c, 0xdbde70, 0xe7ce44,
// 0xdbd570, 0xe71dc4, 0xe696b0, 0xe730f0, 0xdb0810, 0xdb0818, 0xe7ce4c, 0xe7ce54 and 0xe76390), each with the value
// returned when it ends the local text.
struct Keyword {
    const char *text;
    uint32_t value;
};
constexpr Keyword kKeywords[] = {
    {"_scen", 0x25232b11}, {"_cres", 0xe519c933}, {"_shpe", 0xfc6eb1f7}, {"_lght", 0x00000000},
    {"_view", 0xbca76ddc}, {"_gmnd", 0x7ba3838c}, {"_gmdc", 0xac4f8687}, {"_txmt", 0x49596978},
    {"_txtr", 0x1c4a276c}, {"_anim", 0xfb00791e}, {"_ansc", 0x499743e5}, {"_lifo", 0xed534136},
};
constexpr uint32_t kKeywordLength = 5;

using StringKeyParser::HashedText;

uint8_t *CrcTablesReady()
{
    return &ts2_rva_10f59d0;
}

// Fills both tables (0x9cbb60's body).
void FillCrcTables()
{
    // ORIGINAL-BUG: the built flag is set before the tables are written, with no lock, so a second thread hashing
    // during the first call reads a partly filled (zeroed) table and gets a wrong hash (0x9cbb60).
    *CrcTablesReady() = 1;
    uint32_t *t24 = ts2_rva_10f51d0;
    uint32_t *t32 = ts2_rva_10f55d0;
    for (uint32_t i = 0; i < 256; ++i) {
        // CRC-24, MSB first: shift in eight zero bits at the top of a 24-bit register.
        uint32_t v = i << 16;
        for (int k = 0; k < 8; ++k) {
            v <<= 1;
            if (v & 0x1000000) v ^= kCrc24Poly;
        }
        t24[i] = v;

        // CRC-32, MSB first.
        v = i << 24;
        for (int k = 0; k < 8; ++k) {
            uint32_t top = v & 0x80000000;
            v <<= 1;
            if (top) v ^= kCrc32Poly;
        }
        t32[i] = v;
    }
}

void EnsureCrcTables()
{
    if (*CrcTablesReady() == 0) FillCrcTables();
}

// The cached object ParseKey names keys through: the persist system's group-name translation face (the framework's
// GetSystemService for 0x056b906e with iid 0x2efe1873; cTSPersistSystem answers with its subobject at +0xb0).
nRZSceneGraph::cGroupNameTranslationProvider *Translator()
{
    return static_cast<nRZSceneGraph::cGroupNameTranslationProvider *>(ts2_rva_10f8f2c);
}

// The suffix test of 0x1acd83 in its case-sensitive form (shared with the lowercased path).
bool SuffixMatch(const std::string &s, const char *text, uint32_t length)
{
    uint32_t size = static_cast<uint32_t>(s.size());
    if (length > size) return false;
    for (uint32_t k = 1; k <= length; ++k) {
        if (s[size - k] != text[length - k]) return false;
    }
    return true;
}

// Compares a key with a table entry: the hash difference when they differ, else _stricmp of the texts. The
// difference cannot overflow: table hashes are CRC24 | 0xff000000, and a probe is either the same form or 0 (empty
// text), which no entry has, so it sorts after all of them and is simply not found.
int32_t CompareHashed(const HashedText *key, const HashedText *entry)
{
    if (key->hash != entry->hash) return static_cast<int32_t>(key->hash - entry->hash);
    return _stricmp(key->text, entry->text);
}

// Looks up the keyword table: the value of the first literal the local text ends with, else 0.
uint32_t KeywordValue(const cRZString &local)
{
    for (const Keyword &kw : kKeywords) {
        if (rzstring::EndsWith(local, kw.text, kKeywordLength, true)) return kw.value;
    }
    return 0;
}

} // namespace

// ---- CRC tables and hashes ---------------------------------------------------------------------

namespace StringKeyParser {

void *CrcTables::Initialize()
{
    EnsureCrcTables();
    return this;
}

uint32_t Crc24(const char *text, bool lower)
{
    EnsureCrcTables();
    const uint32_t *table = ts2_rva_10f51d0;
    uint32_t h = kCrc24Seed;
    for (const char *p = text; *p; ++p) {
        // The original sign-extends (movsx) and hands bytes 0x80-0xff to tolower as negative values, which the C
        // locale returns unchanged; lowering the unsigned byte and sign-extending it gives the same index bits.
        int c = static_cast<signed char>(*p);
        if (lower) c = static_cast<signed char>(tolower(static_cast<unsigned char>(*p)));
        uint32_t index = (h >> 16) ^ static_cast<uint32_t>(c);
        h = (h << 8) ^ table[index & 0xff];
    }
    return h & 0xffffff;
}

uint32_t Crc32(const char *text, bool lower)
{
    EnsureCrcTables();
    const uint32_t *table = ts2_rva_10f55d0;
    uint32_t h = 0xffffffff;
    for (const char *p = text; *p; ++p) {
        int c = static_cast<signed char>(*p); // as Crc24
        if (lower) c = static_cast<signed char>(tolower(static_cast<unsigned char>(*p)));
        uint32_t index = (h >> 24) ^ static_cast<uint32_t>(c);
        h = (h << 8) ^ table[index & 0xff];
    }
    return h;
}

uint32_t __cdecl Crc32OfBytes(const void *data, uint32_t size)
{
    EnsureCrcTables();
    const auto *const bytes = static_cast<const uint8_t *>(data);
    uint32_t h = 0xffffffff;
    for (uint32_t i = 0; i < size; ++i) h = h << 8 ^ ts2_rva_10f55d0[h >> 24 ^ bytes[i]];
    return h;
}

uint32_t ParseNumber(const char *text)
{
    int base = 10;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        base = 16;
        text += 2;
    }
    return static_cast<uint32_t>(strtoul(text, nullptr, base));
}

void EnsureServiceObject()
{
    void **cache = &ts2_rva_10f8f2c;
    if (*cache != nullptr) return;
    // The framework exists for the whole run (no null test, as the original).
    if (RZFramework()->GetSystemService(0x056b906e, 0x2efe1873, cache)) {
        // GetSystemService's QueryInterface took a reference; slot 1 of the face (cTSPersistSystem's Release, thunk
        // 0x1e39ab) gives it back. The cache stays a weak pointer: the persist system outlives every key parsed.
        Translator()->Release();
    }
}

int32_t CompareEntry(const void *key, const void *entry)
{
    return CompareHashed(static_cast<const HashedText *>(key), static_cast<const HashedText *>(entry));
}

bool ParseKey(Result *out, const char *key, uint32_t preset, const char *ext)
{
    cRZString local;

    const char *sep = std::strchr(key, '!');
    if (sep == nullptr) {
        out->id = 0x1c0532fa;
        local.FromChar(key);
    } else if (sep == key) {
        out->id = 0x1c0532fa;
        local.FromChar(key + 1);
    } else if (sep == key + 1 && key[0] == '*' && ext != nullptr && ext[0] != '\0') {
        // "*!text": the identifier comes from the service with the extra name (or a CRC when there is no service).
        EnsureServiceObject();
        uint32_t id;
        if (nRZSceneGraph::cGroupNameTranslationProvider *translator = Translator()) {
            id = translator->GetGroupIdForPathChars(ext);
        } else {
            id = Crc24(ext, 1) | 0x7f000000;
        }
        out->id = id;
        local.FromChar(key + 2);
    } else if (key[0] == '#') {
        // "#num!text" and "##num!text": the number is parsed from the character after the '#' (or the one after "##").
        out->id = ParseNumber(key[1] == '#' ? key + 2 : key + 1);
        local.FromChar(sep + 1);
    } else {
        // "name!text": the name is hashed (through the service when it is available).
        cRZString name;
        name.mString.assign(key, static_cast<size_t>(sep - key));
        local.FromChar(sep + 1);
        EnsureServiceObject();
        uint32_t id;
        if (nRZSceneGraph::cGroupNameTranslationProvider *translator = Translator()) {
            id = translator->GetGroupIdForPathChars(name.Data());
        } else {
            id = Crc24(name.Data(), 1) | 0x7f000000;
        }
        out->id = id;
    }

    // Common tail: hashes of the local text.
    if (local.mString.empty()) {
        out->hash24 = 0;
        out->crc32 = 0;
    } else {
        out->hash24 = Crc24(local.Data(), 1) | 0xff000000;
        out->crc32 = Crc32(local.Data(), 1);
    }

    out->value = preset != 0 ? preset : KeywordValue(local);

    HashedText probe{out->hash24, local.Data()};
    if (::bsearch(&probe, ts2_rva_10718c8, kEntryCount, sizeof(HashedText), &CompareEntry) != nullptr) {
        out->hash24 &= 0xffffff;
    }
    return true;
}

} // namespace StringKeyParser

// ---- cRZString helpers -------------------------------------------------------------------------

namespace rzstring {

void LowerCase(cRZString &s)
{
    _strlwr(&s.mString[0]);
}

void UpperCase(cRZString &s)
{
    _strupr(&s.mString[0]);
}

bool EndsWith(const cRZString &s, const char *text, uint32_t length, bool caseSensitive)
{
    if (caseSensitive) return SuffixMatch(s.mString, text, length);

    // Case-insensitive: lowercased copies of the string and of the text, compared the same way.
    cRZString lowered(s, 0, 0xFFFFFFFF);
    LowerCase(lowered);

    cRZString other;
    other.mString.assign(text, length);
    LowerCase(other);

    return SuffixMatch(lowered.mString, other.mString.c_str(), static_cast<uint32_t>(other.mString.size()));
}

} // namespace rzstring

void cRZStringHelpers::LowerCase()
{
    rzstring::LowerCase(*reinterpret_cast<cRZString *>(this));
}

void cRZStringHelpers::UpperCase()
{
    rzstring::UpperCase(*reinterpret_cast<cRZString *>(this));
}

bool cRZStringHelpers::EndsWithObject(void *other, uint8_t caseSensitive)
{
    const cIGZString *string = static_cast<const cIGZString *>(other);
    uint32_t length = string->Strlen();
    const char *data = string->ToChar();
    return EndsWith(data, length, caseSensitive);
}

bool cRZStringHelpers::EndsWith(const char *text, uint32_t length, uint8_t caseSensitive)
{
    return rzstring::EndsWith(*reinterpret_cast<const cRZString *>(this), text, length, caseSensitive != 0);
}
