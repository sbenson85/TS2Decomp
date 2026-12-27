#include "rz/cRZString.h"

#include "game/game.h"
#include "game/vtable.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

// The game uses the CRT's strncmp and _strnicmp (ASCII path unless the locale was changed).
int Compare(const char *a, const char *b, uint32_t len, bool caseSensitive)
{
    return caseSensitive ? std::strncmp(a, b, len) : _strnicmp(a, b, len);
}

// Lowercases in place with the CRT's _strlwr, which (like the game's) stops at the first NUL.
void Lower(std::string &s)
{
#pragma warning(suppress : 4996) // the game uses _strlwr; _strlwr_s behaves the same but isn't what it calls
    _strlwr(s.data());
}

int32_t ToIndex(size_t pos)
{
    return pos == std::string::npos ? -1 : static_cast<int32_t>(pos);
}

} // namespace

// Our vtable under a C name (cRZString::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZString_vftable=??_7cRZString@@6B@")

cRZString::cRZString(const cIGZString &other) : mString(other.Data(), other.Strlen()), mRefCount(0) {}

bool cRZString::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kGZIID_cIGZUnknown && riid != kGZIID_cIGZString) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cRZString::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZString::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this; // slot 33 with the "delete" flag
    return 0;
}

void cRZString::FromChar(const char *src, uint32_t len)
{
    if (src) mString.assign(src, len);
    else mString.clear();
}

void cRZString::FromChar(const char *src)
{
    if (src) mString.assign(src, std::strlen(src));
    else mString.clear();
}

bool cRZString::IsEqual(const char *other, uint32_t len, bool caseSensitive) const
{
    if (len == UINT32_MAX) len = static_cast<uint32_t>(std::strlen(other));
    if (len != mString.size()) return false;
    return Compare(mString.c_str(), other, len, caseSensitive) == 0;
}

bool cRZString::IsEqual(const char *other, bool caseSensitive) const
{
    return IsEqual(other, static_cast<uint32_t>(std::strlen(other)), caseSensitive);
}

bool cRZString::IsEqual(const cIGZString *other, bool caseSensitive) const
{
    uint32_t len = other->Strlen();
    if (len != mString.size()) return false;
    return Compare(mString.c_str(), other->Data(), len, caseSensitive) == 0;
}

int32_t cRZString::CompareTo(const char *other, uint32_t len, bool caseSensitive) const
{
    if (len == UINT32_MAX) len = static_cast<uint32_t>(std::strlen(other));
    uint32_t size = static_cast<uint32_t>(mString.size());
    int result = Compare(mString.c_str(), other, len < size ? len : size, caseSensitive);
    return result != 0 ? result : static_cast<int32_t>(size - len);
}

int32_t cRZString::CompareTo(const char *other, bool caseSensitive) const
{
    return CompareTo(other, static_cast<uint32_t>(std::strlen(other)), caseSensitive);
}

int32_t cRZString::CompareTo(const cIGZString &other, bool caseSensitive) const
{
    uint32_t len = other.Strlen();
    uint32_t size = static_cast<uint32_t>(mString.size());
    int result = Compare(mString.c_str(), other.Data(), len < size ? len : size, caseSensitive);
    return result != 0 ? result : static_cast<int32_t>(size - len);
}

cRZString &cRZString::operator=(const cIGZString &other)
{
    Copy(other);
    return *this;
}

cRZString &cRZString::operator=(const char *text)
{
    mString.assign(text);
    return *this;
}

cRZString &cRZString::operator+=(const char *text)
{
    mString.append(text);
    return *this;
}

void cRZString::Copy(const cIGZString &other)
{
    uint32_t len = other.Strlen();
    const char *data = other.Data();
    FromChar(data, len);
}

void cRZString::Resize(uint32_t size)
{
    mString.resize(size, '\0');
}

cRZString *cRZString::Append(const cIGZString &other)
{
    uint32_t len = other.Strlen();
    mString.append(other.ToChar(), len);
    return this;
}

cRZString *cRZString::Append(const char *other, uint32_t len)
{
    mString.append(other, len);
    return this;
}

cRZString *cRZString::Append(const char *other)
{
    if (other) mString.append(other, std::strlen(other));
    return this;
}

cRZString *cRZString::Insert(uint32_t pos, const cIGZString &other)
{
    uint32_t len = other.Strlen();
    mString.insert(pos, other.ToChar(), len);
    return this;
}

cRZString *cRZString::Insert(uint32_t pos, const char *other, uint32_t len)
{
    mString.insert(pos, other, len);
    return this;
}

// Replaces `count` characters at `pos` with `other` read as a C string (up to its first NUL).
cRZString *cRZString::Replace(uint32_t pos, const cIGZString &other)
{
    const char *text = other.ToChar();
    uint32_t count = other.Strlen();
    mString.replace(pos, count, text);
    return this;
}

cRZString *cRZString::Replace(uint32_t pos, const char *other, uint32_t count)
{
    mString.replace(pos, count, other);
    return this;
}

cRZString *cRZString::Erase(uint32_t pos, uint32_t count)
{
    mString.erase(pos, count);
    return this;
}

// Case-sensitive searches use the needle as a C string. Case-insensitive ones search lowercased
// copies of both strings (each lowercased only up to its first NUL).
int32_t cRZString::Find(const cIGZString &other, uint32_t pos, bool caseSensitive) const
{
    if (caseSensitive) return ToIndex(mString.find(other.ToChar(), pos));
    std::string self = mString;
    uint32_t len = other.Strlen();
    std::string needle(other.Data(), len);
    Lower(self);
    Lower(needle);
    return ToIndex(self.find(needle.c_str(), pos));
}

int32_t cRZString::Find(const char *other, uint32_t pos, bool caseSensitive) const
{
    if (caseSensitive) return ToIndex(mString.find(other, pos));
    std::string self = mString;
    std::string needle(other, std::strlen(other));
    Lower(self);
    Lower(needle);
    return ToIndex(self.find(needle.c_str(), pos));
}

int32_t cRZString::RFind(const cIGZString &other, uint32_t pos, bool caseSensitive) const
{
    if (caseSensitive) return ToIndex(mString.rfind(other.ToChar(), pos));
    std::string self = mString;
    uint32_t len = other.Strlen();
    std::string needle(other.Data(), len);
    Lower(self);
    Lower(needle);
    return ToIndex(self.rfind(needle.c_str(), pos));
}

int32_t cRZString::RFind(const char *other, uint32_t pos, bool caseSensitive) const
{
    if (caseSensitive) return ToIndex(mString.rfind(other, pos));
    std::string self = mString;
    std::string needle(other, std::strlen(other));
    Lower(self);
    Lower(needle);
    return ToIndex(self.rfind(needle.c_str(), pos));
}

cRZString *cRZString::Sprintf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    SprintfVaList(fmt, args);
    va_end(args);
    return this;
}

// Uses the CRT's legacy _vsnprintf family like the game: they return -1 (not the needed length)
// when the output doesn't fit, and don't NUL-terminate output of exactly `count` characters.
cRZString *cRZString::SprintfVaList(const char *fmt, va_list args)
{
#pragma warning(push)
#pragma warning(disable : 4996) // _vsnprintf is what the game calls
    char buf[256];
    int n = _vsnprintf_l(buf, sizeof(buf), fmt, nullptr, args);
    if (n >= static_cast<int>(sizeof(buf))) {
        // Exactly 256 characters: format straight into the string.
        mString.resize(static_cast<size_t>(n) + 1, '\0');
        int r = _vsnprintf(mString.data(), mString.size(), fmt, args);
        mString.resize(static_cast<size_t>(r), '\0');
    } else if (n >= 0) {
        mString.assign(buf, static_cast<size_t>(n));
    } else {
        // Didn't fit: grow from max(1.25 * strlen(fmt), 2 * current size), doubling, below 1,000,000.
        size_t len = std::strlen(fmt);
        size_t capacity = std::max(len + (len >> 2), mString.size() * 2);
        int r = n;
        while (capacity < 1000000) {
            mString.resize(capacity, '\0');
            r = _vsnprintf(mString.data(), mString.size(), fmt, args);
            capacity *= 2;
            if (r >= 0) break;
        }
        if (r >= 0) mString.resize(static_cast<size_t>(r), '\0');
    }
#pragma warning(pop)
    return this;
}

bool cRZString::StartsWith(const char *text, uint32_t len, bool caseSensitive) const
{
    if (caseSensitive) {
        if (len > mString.size()) return false;
        return std::memcmp(mString.data(), text, len) == 0;
    }
    // The original builds two cRZString temporaries (a copy of this, and one from text/len), lowercases
    // both and compares them case-sensitively through the second one's vtable.
    cRZString self(*this, 0, 0xFFFFFFFF);
    Lower(self.mString);
    cRZString prefix;
    prefix.mString.assign(text, len);
    Lower(prefix.mString);
    return self.StartsWith(prefix, true);
}

bool cRZString::StartsWith(const cIGZString &other, bool caseSensitive) const
{
    uint32_t len = other.Strlen();
    const char *text = other.ToChar();
    return StartsWith(text, len, caseSensitive);
}

// ---- the game's RVAs (src/hook/tables/cRZString.cpp) ----

void __fastcall cRZStringAdapters::Destruct(cRZString *self)
{
    self->cRZString::~cRZString();
}

void *__fastcall cRZStringAdapters::DeletingDestructor(cRZString *self, void *, uint32_t flags)
{
    if (flags & 2) {
        // The compiler's `eh vector destructor iterator` (0x824e6f) with the destructor 0x141193: last element first.
        std::size_t *block = reinterpret_cast<std::size_t *>(self) - 1;
        for (std::size_t i = *block; i != 0;) self[--i].cRZString::~cRZString();
        if (flags & 1) ::operator delete[](block, *block * sizeof(cRZString) + sizeof(std::size_t));
        return block;
    }
    self->cRZString::~cRZString();
    if (flags & 1) ::operator delete(self, sizeof(cRZString));
    return self;
}

bool __fastcall cRZStringAdapters::QueryInterface(cRZString *self, void *, uint32_t riid, void **ppvObj)
{
    [[msvc::forceinline_calls]] return self->cRZString::QueryInterface(riid, ppvObj);
}

uint32_t __fastcall cRZStringAdapters::Release(cRZString *self)
{
    [[msvc::forceinline_calls]] return self->cRZString::Release();
}

void __fastcall cRZStringAdapters::FromCharLen(cRZString *self, void *, const char *src, uint32_t len)
{
    [[msvc::forceinline_calls]] self->cRZString::FromChar(src, len);
}

void __fastcall cRZStringAdapters::FromChar(cRZString *self, void *, const char *src)
{
    [[msvc::forceinline_calls]] self->cRZString::FromChar(src);
}

bool __fastcall cRZStringAdapters::IsEmpty(const cRZString *self)
{
    return self->cRZString::IsEmpty();
}

bool __fastcall cRZStringAdapters::IsEqualCharLen(const cRZString *self, void *, const char *other, uint32_t len, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::IsEqual(other, len, cs);
}

bool __fastcall cRZStringAdapters::IsEqualChar(const cRZString *self, void *, const char *other, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::IsEqual(other, cs);
}

bool __fastcall cRZStringAdapters::IsEqualString(const cRZString *self, void *, const cIGZString *other, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::IsEqual(other, cs);
}

int32_t __fastcall cRZStringAdapters::CompareToCharLen(const cRZString *self, void *, const char *other, uint32_t len,
                                                       bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::CompareTo(other, len, cs);
}

int32_t __fastcall cRZStringAdapters::CompareToChar(const cRZString *self, void *, const char *other, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::CompareTo(other, cs);
}

int32_t __fastcall cRZStringAdapters::CompareToString(const cRZString *self, void *, const cIGZString &other, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::CompareTo(other, cs);
}

cRZString *__fastcall cRZStringAdapters::Assign(cRZString *self, void *, const cIGZString &other)
{
    [[msvc::forceinline_calls]] return &self->cRZString::operator=(other);
}

void __fastcall cRZStringAdapters::Copy(cRZString *self, void *, const cIGZString &other)
{
    [[msvc::forceinline_calls]] self->cRZString::Copy(other);
}

void __fastcall cRZStringAdapters::Resize(cRZString *self, void *, uint32_t size)
{
    [[msvc::forceinline_calls]] self->cRZString::Resize(size);
}

cRZString *__fastcall cRZStringAdapters::AppendString(cRZString *self, void *, const cIGZString &other)
{
    [[msvc::forceinline_calls]] return self->cRZString::Append(other);
}

cRZString *__fastcall cRZStringAdapters::AppendCharLen(cRZString *self, void *, const char *other, uint32_t len)
{
    [[msvc::forceinline_calls]] return self->cRZString::Append(other, len);
}

cRZString *__fastcall cRZStringAdapters::AppendChar(cRZString *self, void *, const char *other)
{
    [[msvc::forceinline_calls]] return self->cRZString::Append(other);
}

cRZString *__fastcall cRZStringAdapters::InsertString(cRZString *self, void *, uint32_t pos, const cIGZString &other)
{
    [[msvc::forceinline_calls]] return self->cRZString::Insert(pos, other);
}

cRZString *__fastcall cRZStringAdapters::InsertCharLen(cRZString *self, void *, uint32_t pos, const char *other,
                                                       uint32_t len)
{
    [[msvc::forceinline_calls]] return self->cRZString::Insert(pos, other, len);
}

cRZString *__fastcall cRZStringAdapters::ReplaceString(cRZString *self, void *, uint32_t pos, const cIGZString &other)
{
    [[msvc::forceinline_calls]] return self->cRZString::Replace(pos, other);
}

cRZString *__fastcall cRZStringAdapters::ReplaceCharCount(cRZString *self, void *, uint32_t pos, const char *other,
                                                          uint32_t count)
{
    [[msvc::forceinline_calls]] return self->cRZString::Replace(pos, other, count);
}

cRZString *__fastcall cRZStringAdapters::Erase(cRZString *self, void *, uint32_t pos, uint32_t count)
{
    [[msvc::forceinline_calls]] return self->cRZString::Erase(pos, count);
}

int32_t __fastcall cRZStringAdapters::FindString(const cRZString *self, void *, const cIGZString &other, uint32_t pos,
                                                 bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::Find(other, pos, cs);
}

int32_t __fastcall cRZStringAdapters::FindChar(const cRZString *self, void *, const char *other, uint32_t pos, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::Find(other, pos, cs);
}

int32_t __fastcall cRZStringAdapters::RFindString(const cRZString *self, void *, const cIGZString &other, uint32_t pos,
                                                  bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::RFind(other, pos, cs);
}

int32_t __fastcall cRZStringAdapters::RFindChar(const cRZString *self, void *, const char *other, uint32_t pos, bool cs)
{
    [[msvc::forceinline_calls]] return self->cRZString::RFind(other, pos, cs);
}

// Slot 31's body (a variadic member cannot be forwarded to): formats through the string's own slot 32, as the member.
cRZString *__cdecl cRZStringAdapters::Sprintf(cRZString *self, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    self->SprintfVaList(fmt, args);
    va_end(args);
    return self;
}

cRZString *__fastcall cRZStringAdapters::SprintfVaList(cRZString *self, void *, const char *fmt, va_list args)
{
    [[msvc::forceinline_calls]] return self->cRZString::SprintfVaList(fmt, args);
}

bool cRZString::SkipPast(char separator)
{
    const size_t found = mString.find(separator, 0);
    if (found == std::string::npos) {
        mString.erase(0);
        return false;
    }
    mString.erase(0, found + 1);
    return true;
}

bool cRZString::SplitAt(char separator, cRZString &out)
{
    const size_t pos = mString.find(separator, 0);
    if (pos == std::string::npos) {
        out.mString.erase(0);
        mString.swap(out.mString);
        return false;
    }
    out.mString.assign(mString, 0, pos);
    mString.erase(0, pos + 1);
    return true;
}

bool __fastcall cRZStringAdapters::SkipPast(cRZString *self, void *, char separator)
{
    return self->SkipPast(separator);
}

bool __fastcall cRZStringAdapters::SplitAt(cRZString *self, void *, char separator, cRZString &out)
{
    return self->SplitAt(separator, out);
}

