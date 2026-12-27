#include "rz/cRZCmdLine.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/StringKeyParser.h"

#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

// Our vtable under a plain name (cRZCmdLine.h: ts2_cRZCmdLine_vftable).
#pragma comment(linker, "/alternatename:_ts2_cRZCmdLine_vftable=??_7cRZCmdLine@@6B@")

namespace {

// The characters the switch parsers treat as switch prefixes: slash, hyphen, backslash (the
// string at 0xda26d4).
constexpr char kSwitchPrefixes[] = "/-\\";

bool IsSpace(char c)
{
    return c == '\n' || c == '\t' || c == ' ';
}

// 0x14205a: assign through (data, size), not through operator=, and not at all to itself.
void AssignString(std::string &dst, const std::string &src)
{
    if (&dst != &src) dst.assign(src.c_str(), src.size());
}

// Whether `c` is one of the switch prefixes (the find in the original's string of prefixes, 0x1adb7f).
bool IsPrefix(const std::string &prefixes, char c)
{
    return prefixes.find(c, 0) < prefixes.size();
}

// The original calls slot 33 of the elements it destroys: the deleting destructor with
// flags 0 (destroy without freeing).
void DestroyElement(cRZString *p)
{
    p->~cRZString();
}

// A character variant pair for the single-letter switches: lower and upper case of letters, the
// character itself otherwise.
struct CaseVariants {
    char lower;
    char upper;
};

CaseVariants VariantsOf(char c)
{
    constexpr char kCaseOffset = 'a' - 'A';
    if (c >= 'A' && c <= 'Z') return {static_cast<char>(c + kCaseOffset), c};
    if (c >= 'a' && c <= 'z') return {c, static_cast<char>(c - kCaseOffset)};
    return {c, c};
}

// The quote stripping at the end of each token: if the token starts and ends with a double quote,
// the closing quote goes, then (if anything is left) the opening one. A lone quote disappears.
void StripQuotes(std::string &tok)
{
    if (tok.c_str()[0] != '"') return;
    size_t last = tok.size() - 1;
    if (tok.c_str()[last] != '"') return;
    tok.erase(last, 1);
    if (tok.size() != 0) tok.erase(0, 1);
}

} // namespace

// cRZStringVector --------------------------------------------------------------------------------

void cRZStringVector::DestroyRange(cRZString *first, cRZString *last, const void *)
{
    for (cRZString *p = first; p != last; ++p) DestroyElement(p);
}

cRZString *cRZStringVector::UninitializedCopy(const cRZString *first, const cRZString *last, cRZString *dest, const void *)
{
    // ORIGINAL-BUG: 0x1ac987 has no unwind frame: a copy that throws leaks the elements built so far.
    for (const cRZString *p = first; p != last; ++p, ++dest) dest->Construct(*p, 0, 0xffffffff);
    return dest;
}

cRZString *cRZStringVector::CopyBackward(const cRZString *first, const cRZString *last, cRZString *destEnd)
{
    while (last != first) {
        --last;
        --destEnd;
        AssignString(destEnd->mString, last->mString);
    }
    return destEnd;
}

cRZString *cRZStringVector::CopyForward(const cRZString *first, const cRZString *last, cRZString *dest)
{
    for (const cRZString *p = first; p != last; ++p, ++dest) AssignString(dest->mString, p->mString);
    return dest;
}

cRZString *cRZStringVector::CopyN(const cRZString *first, uint32_t count, cRZString *dest)
{
    for (; count != 0; --count, ++first, ++dest) AssignString(dest->mString, first->mString);
    return dest;
}

cRZString *cRZStringVector::UninitializedCopyN(const cRZString *first, uint32_t count, cRZString *dest, const void *)
{
    // ORIGINAL-BUG: 0x141a91 has no unwind frame either: a copy that throws leaks the elements built so far.
    for (; count != 0; --count, ++first, ++dest) dest->Construct(*first, 0, 0xffffffff);
    return dest;
}

void cRZStringVector::AssignCounted(const cRZString *first, uint32_t count)
{
    if (count > static_cast<uint32_t>(mEnd - mFirst)) {
        // The library's clear-and-reserve: the growth is computed from the old capacity before anything is freed.
        if (count > kMaxElements) std::_Xlength_error("vector too long");
        const uint32_t newCapacity = CalculateGrowth(count);
        Tidy();
        cRZString *block = std::allocator<cRZString>().allocate(newCapacity);
        mFirst = block;
        mLast = block;
        mEnd = block + newCapacity;
        mLast = UninitializedCopyN(first, count, mFirst, this);
        return;
    }
    const uint32_t size = static_cast<uint32_t>(mLast - mFirst);
    if (count > size) {
        for (cRZString *p = mFirst; p != mLast; ++p, ++first) AssignString(p->mString, first->mString);
        mLast = UninitializedCopyN(first, count - size, mLast, this);
        return;
    }
    cRZString *newLast = mFirst + count;
    CopyN(first, count, mFirst);
    DestroyRange(newLast, mLast, this);
    mLast = newLast;
}

uint32_t cRZStringVector::CalculateGrowth(uint32_t newSize) const
{
    uint32_t capacity = static_cast<uint32_t>(mEnd - mFirst);
    uint32_t half = capacity >> 1;
    if (capacity > kMaxElements - half) return kMaxElements;
    uint32_t grown = capacity + half;
    return grown < newSize ? newSize : grown;
}

void cRZStringVector::ChangeArray(cRZString *newFirst, uint32_t newSize, uint32_t newCapacity)
{
    if (mFirst) {
        DestroyRange(mFirst, mLast, nullptr);
        std::allocator<cRZString>().deallocate(mFirst, static_cast<size_t>(mEnd - mFirst));
    }
    mFirst = newFirst;
    mLast = newFirst + newSize;
    mEnd = newFirst + newCapacity;
}

void cRZStringVector::Tidy()
{
    if (!mFirst) return;
    DestroyRange(mFirst, mLast, nullptr);
    std::allocator<cRZString>().deallocate(mFirst, static_cast<size_t>(mEnd - mFirst));
    mFirst = nullptr;
    mLast = nullptr;
    mEnd = nullptr;
}

void cRZStringVector::Clear()
{
    if (mFirst == mLast) return;
    DestroyRange(mFirst, mLast, nullptr);
    mLast = mFirst;
}

cRZString *cRZStringVector::PushBack(const cRZString &value)
{
    cRZString *slot = mLast;
    slot->Construct(value, 0, 0xffffffff);
    mLast = slot + 1;
    return slot;
}

cRZString *cRZStringVector::EmplaceReallocate(cRZString *where, const cRZString &value)
{
    uint32_t size = static_cast<uint32_t>(Count());
    if (size == kMaxElements) std::_Xlength_error("vector too long");
    uint32_t newSize = size + 1;
    uint32_t newCapacity = CalculateGrowth(newSize);
    cRZString *newFirst = std::allocator<cRZString>().allocate(newCapacity);
    cRZString *newElem = newFirst + (where - mFirst);
    cRZString *builtFirst = newElem + 1; // [builtFirst, newElem + 1) is what the unwinder destroys
    try {
        newElem->Construct(value, 0, 0xffffffff);
        builtFirst = newElem;
        if (where == mLast) {
            UninitializedCopy(mFirst, mLast, newFirst, nullptr);
        } else {
            UninitializedCopy(mFirst, where, newFirst, nullptr);
            builtFirst = newFirst;
            UninitializedCopy(where, mLast, newElem + 1, nullptr);
        }
    } catch (...) {
        DestroyRange(builtFirst, newElem + 1, nullptr);
        std::allocator<cRZString>().deallocate(newFirst, newCapacity);
        throw;
    }
    ChangeArray(newFirst, newSize, newCapacity);
    return newElem;
}

cRZString *cRZStringVector::PushBackAny(const cRZString &value)
{
    if (mLast == mEnd) return EmplaceReallocate(mLast, value);
    return PushBack(value);
}

cRZString **cRZStringVector::Insert(cRZString **out, cRZString *where, const cRZString &value)
{
    if (mLast != mEnd) {
        if (where == mLast) {
            PushBack(value);
        } else {
            // A copy of the value first (it may be an element of this vector), then the last element is
            // copied one slot up, the elements between shift up, and the copy lands in the gap.
            // The copy is destroyed through its vtable (slot 33, flags 0), not by a destructor call.
            alignas(cRZString) unsigned char raw[sizeof(cRZString)];
            cRZString &copy = *reinterpret_cast<cRZString *>(raw);
            copy.Construct(value, 0, 0xffffffff);
            cRZString *last = mLast;
            last->Construct(*(last - 1), 0, 0xffffffff);
            mLast += 1;
            CopyBackward(where, last - 1, last);
            AssignString(where->mString, copy.mString);
            DestroyElement(&copy);
        }
        *out = where;
    } else {
        *out = EmplaceReallocate(where, value);
    }
    return out;
}

cRZString **cRZStringVector::Erase(cRZString **out, cRZString *where)
{
    CopyForward(where + 1, mLast, where);
    DestroyElement(mLast - 1);
    mLast -= 1;
    *out = where;
    return out;
}

// cRZCmdLine: construction ----------------------------------------------------------------------

cRZCmdLine::cRZCmdLine() : mRefCount(0), mArgs{nullptr, nullptr, nullptr}
{
}

cRZCmdLine::cRZCmdLine(const char *text) : mRefCount(0), mArgs{nullptr, nullptr, nullptr}, mText(text)
{
    Parse(mText, mArgs);
}

cRZCmdLine::cRZCmdLine(cIGZCmdLine *other) : mRefCount(0), mArgs{nullptr, nullptr, nullptr}
{
    // The calls go through other's vtable: GetCommandLineText (slot 5), ArgC (3), ArgV (4).
    other->GetCommandLineText(mText);
    int32_t count = other->ArgC();
    for (int32_t i = 0; i < count; ++i) {
        cRZString temp(other->ArgV(i));
        mArgs.PushBackAny(temp);
    }
}

// The original destroys mEmpty and mText before freeing the arguments; here the arguments go first (the body) and the
// two strings after (members). Separate blocks: the same end state.
cRZCmdLine::~cRZCmdLine()
{
    mArgs.Tidy();
}

// cRZCmdLine: parsing ---------------------------------------------------------------------------

void cRZCmdLine::Parse(const cRZString &text, cRZStringVector &out)
{
    cRZString tok;
    cRZString copy(text, 0, 0xffffffff);
    out.Clear();
    std::string &s = copy.mString;
    if (s.size() == 0) return;

    // Trim whitespace at both ends.
    while (s.size() != 0 && IsSpace(s.c_str()[s.size() - 1])) s.erase(s.size() - 1, 1);
    while (s.size() != 0 && IsSpace(s.c_str()[0])) s.erase(0, 1);
    if (s.size() == 0) return;

    // Split on whitespace outside double quotes (an odd number of quotes so far means inside).
    int32_t size = static_cast<int32_t>(s.size());
    uint32_t tokenStart = 0;
    uint32_t quotes = 0;
    int32_t i = 0;
    for (; i < size; ++i) {
        char c = s.c_str()[i];
        if (!IsSpace(c)) {
            if (c == '"') ++quotes;
            continue;
        }
        if (quotes & 1) continue;
        quotes = 0;
        tok.mString.assign(s.c_str() + tokenStart, i - tokenStart);
        StripQuotes(tok.mString);
        out.PushBackAny(tok);
        // Skip the rest of the whitespace run (the trimmed end guarantees a non-space follows).
        while (IsSpace(s.c_str()[i + 1])) ++i;
        tokenStart = i + 1;
    }
    tok.mString.assign(s.c_str() + tokenStart, i - tokenStart);
    StripQuotes(tok.mString);
    out.PushBackAny(tok);
}

void cRZCmdLine::RebuildText(cRZStringVector &args, cRZString &text)
{
    text.mString.erase(static_cast<size_t>(0));
    uint32_t count = static_cast<uint32_t>(args.Count());
    if (count == 0) return;
    for (uint32_t i = 0; i < count;) {
        const std::string &arg = args.mFirst[i].mString;
        bool quoted = false;
        size_t length = arg.size();
        if (length != 0) {
            for (size_t k = 0; k < length; ++k) {
                if (IsSpace(arg.c_str()[k])) {
                    text.mString.push_back('"');
                    quoted = true;
                    break;
                }
            }
        }
        text.mString.append(arg);
        if (quoted) text.mString.push_back('"');
        ++i;
        if (i < count) text.mString.push_back(' ');
    }
}

// cRZCmdLine: slots -----------------------------------------------------------------------------

bool cRZCmdLine::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != 1 && riid != kGZIID_cIGZCmdLine) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

uint32_t cRZCmdLine::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZCmdLine::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

int32_t cRZCmdLine::ArgC() const
{
    return mArgs.Count();
}

const char *cRZCmdLine::ArgV(int32_t index) const
{
    // ORIGINAL-BUG: 0x1af541 has no lower bound check: a negative index reads before the array.
    const cRZString *arg = index < mArgs.Count() ? mArgs.mFirst + index : nullptr;
    const std::string &s = arg ? arg->mString : mEmpty.mString;
    return s.c_str();
}

cRZString *cRZCmdLine::GetArgument(int32_t index) const
{
    if (index < mArgs.Count()) return mArgs.mFirst + index;
    return const_cast<cRZString *>(&mEmpty);
}

bool cRZCmdLine::GetCommandLineText(cIGZString &out) const
{
    out.Copy(*mText.AsInterface());
    return true;
}

int32_t cRZCmdLine::Find(const cIGZString &text, bool caseSensitive) const
{
    uint32_t count = static_cast<uint32_t>(mArgs.Count());
    cRZString needle(text);
    cRZString temp;
    if (!caseSensitive) rzstring::LowerCase(needle);
    if (count == 0) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const std::string &arg = mArgs.mFirst[i].mString;
        bool equal;
        if (caseSensitive) {
            equal = needle.mString == arg;
        } else {
            AssignString(temp.mString, arg);
            rzstring::LowerCase(temp);
            equal = needle.mString == temp.mString;
        }
        if (equal) return static_cast<int32_t>(i);
    }
    return -1;
}

int32_t cRZCmdLine::FindSubString(const cIGZString &text, bool caseSensitive) const
{
    uint32_t count = static_cast<uint32_t>(mArgs.Count());
    cRZString needle(text);
    cRZString temp;
    if (!caseSensitive) rzstring::LowerCase(needle);
    if (count == 0) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const std::string &arg = mArgs.mFirst[i].mString;
        // An argument matches when the position of the first occurrence is below its length, so an
        // empty needle never matches an empty argument.
        size_t position;
        size_t length;
        if (caseSensitive) {
            position = arg.find(needle.mString, 0);
            length = arg.size();
        } else {
            AssignString(temp.mString, arg);
            rzstring::LowerCase(temp);
            position = temp.mString.find(needle.mString, 0);
            length = temp.mString.size();
        }
        if (position < length) return static_cast<int32_t>(i);
    }
    return -1;
}

bool cRZCmdLine::IsSwitchPresent(const cIGZString &sw, cIGZString &param, bool trimQuotes) const
{
    if (sw.Strlen() == 0) return false;
    cRZString name(sw);
    rzstring::LowerCase(name);
    std::string prefixes(kSwitchPrefixes);
    size_t nameLength = name.mString.size();
    for (const cRZString *arg = mArgs.mFirst; arg != mArgs.mLast; ++arg) {
        const std::string &s = arg->mString;
        // "<prefix>name:value": a prefix, the name, a colon and at least one character.
        if (!IsPrefix(prefixes, s.c_str()[0])) continue;
        if (s.size() < nameLength + 3) continue;
        if (s.c_str()[nameLength + 1] != ':') continue;
        cRZString lowered(*arg, 0, 0xffffffff);
        rzstring::LowerCase(lowered);
        size_t k = 0;
        while (k < nameLength && name.mString.c_str()[k] == lowered.mString.c_str()[k + 1]) ++k;
        if (k != nameLength) continue;

        cRZString value;
        value.mString.append(s, nameLength + 2, std::string::npos);
        if (trimQuotes) {
            std::string &v = value.mString;
            char first = v.c_str()[0];
            char last = v.c_str()[v.size() - 1];
            if ((first == '"' || first == '\'') && (last == '"' || last == '\'')) {
                v.erase(0, 1);
                // ORIGINAL-BUG: a value that is a single quote character (`/name:"`) is erased by
                // the first erase, and the second erase then starts at size - 1 = -1, which throws
                // std::out_of_range.
                v.erase(v.size() - 1, 1);
            }
        }
        param.Copy(*value.AsInterface());
        return true;
    }
    return false;
}

bool cRZCmdLine::IsSwitchPresent(const cIGZString &sw) const
{
    // GetIndexOfSwitch and IsSwitchPresent are called through this's vtable, like the original.
    cRZString param;
    if (GetIndexOfSwitch(sw, 0) < 0) return IsSwitchPresent(sw, param, true);
    return true;
}

bool cRZCmdLine::IsSwitchPresent(char sw, cIGZString &param, bool trimQuotes) const
{
    std::string prefixes(kSwitchPrefixes);
    cRZString value;
    CaseVariants v = VariantsOf(sw);
    bool found = false;
    for (const cRZString *arg = mArgs.mFirst; arg != mArgs.mLast; ++arg) {
        const std::string &s = arg->mString;
        size_t length = s.size();
        if (length < 2) continue;
        if (!IsPrefix(prefixes, s.c_str()[0])) continue;
        char second = s.c_str()[1];
        if (second != v.lower && second != v.upper) continue;
        if (length == 2) {
            value.mString.resize(0, '\0');
        } else {
            const char *data = s.c_str();
            if (trimQuotes && length >= 4 && data[2] == '"' && data[length - 1] == '"') {
                if (length == 4) value.mString.resize(0, '\0');
                else value.mString.append(s, 3, length - 4);
            } else {
                value.mString.append(s, 2, length - 2);
            }
            param.Copy(*value.AsInterface());
        }
        found = true;
        break;
    }
    return found;
}

int32_t cRZCmdLine::GetIndexOfSwitch(const cIGZString &sw, int32_t start) const
{
    int32_t first = start >= 0 ? start : 0;
    if (first >= mArgs.Count()) return -1;
    std::string prefixes(kSwitchPrefixes);
    uint32_t count = static_cast<uint32_t>(mArgs.Count());
    for (uint32_t i = static_cast<uint32_t>(first); i < count; ++i) {
        const cRZString *arg = mArgs.mFirst + i;
        uint32_t length = static_cast<uint32_t>(arg->mString.size());
        if (length < 2) continue;
        if (!IsPrefix(prefixes, arg->mString.c_str()[0])) continue;
        if (sw.Strlen() != length - 1) continue;
        cRZString name(sw);
        rzstring::LowerCase(name);
        cRZString rest(*arg, 0, 0xffffffff);
        rest.mString.erase(0, 1);
        rzstring::LowerCase(rest);
        if (rest.mString.find(name.mString, 0) == 0) return static_cast<int32_t>(i);
    }
    return -1;
}

int32_t cRZCmdLine::GetIndexOfSwitch(char sw, int32_t start) const
{
    int32_t first = start >= 0 ? start : 0;
    if (first >= mArgs.Count()) return -1;
    std::string prefixes(kSwitchPrefixes);
    CaseVariants v = VariantsOf(sw);
    uint32_t count = static_cast<uint32_t>(mArgs.Count());
    for (uint32_t i = static_cast<uint32_t>(first); i < count; ++i) {
        const std::string &s = mArgs.mFirst[i].mString;
        if (s.size() != 2) continue;
        if (!IsPrefix(prefixes, s.c_str()[0])) continue;
        char second = s.c_str()[1];
        if (second == v.lower || second == v.upper) return static_cast<int32_t>(i);
    }
    return -1;
}

bool cRZCmdLine::InsertArgument(const cIGZString &arg, int32_t index)
{
    int32_t count = mArgs.Count();
    int32_t at;
    if (count == 0) {
        at = 0;
    } else if (index < 0) {
        at = 0;
    } else {
        at = index >= count ? count : index;
    }
    cRZString *begin = mArgs.mFirst;
    {
        cRZString value(arg);
        cRZString *where = begin + at;
        cRZString *result;
        mArgs.Insert(&result, where, value);
    }
    RebuildText(mArgs, mText);
    return true;
}

bool cRZCmdLine::EraseArgument(int32_t index)
{
    int32_t count = mArgs.Count();
    if (index >= count) index = count - 1;
    // ORIGINAL-BUG: with no arguments, index is -1 and the erase works on the slot before the
    // (null) array: it destroys the element at 0xffffffe0 and crashes. A negative index is not
    // clamped either.
    cRZString *result;
    mArgs.Erase(&result, mArgs.mFirst + index);
    RebuildText(mArgs, mText);
    return true;
}

// cRZCmdLine: the game's RVAs --------------------------------------------------------------------

void *__fastcall cRZCmdLineAdapters::DeletingDestructor(cRZCmdLine *self, void *, uint32_t flags)
{
    self->cRZCmdLine::~cRZCmdLine();
    if (flags & 1) ::operator delete(self, cRZCmdLine::kSize);
    return self;
}

bool __fastcall cRZCmdLineAdapters::QueryInterface(cRZCmdLine *self, void *, uint32_t riid, void **ppvObj)
{
    return self->cRZCmdLine::QueryInterface(riid, ppvObj);
}

int32_t __fastcall cRZCmdLineAdapters::ArgC(const cRZCmdLine *self)
{
    return self->cRZCmdLine::ArgC();
}

const char *__fastcall cRZCmdLineAdapters::ArgV(const cRZCmdLine *self, void *, int32_t index)
{
    return self->cRZCmdLine::ArgV(index);
}

int32_t __fastcall cRZCmdLineAdapters::Find(const cRZCmdLine *self, void *, const cIGZString &text, bool caseSensitive)
{
    return self->cRZCmdLine::Find(text, caseSensitive);
}

int32_t __fastcall cRZCmdLineAdapters::FindSubString(const cRZCmdLine *self, void *, const cIGZString &text,
                                                     bool caseSensitive)
{
    return self->cRZCmdLine::FindSubString(text, caseSensitive);
}

bool __fastcall cRZCmdLineAdapters::IsSwitchPresentValue(const cRZCmdLine *self, void *, const cIGZString &sw,
                                                         cIGZString &param, bool trimQuotes)
{
    return self->cRZCmdLine::IsSwitchPresent(sw, param, trimQuotes);
}

bool __fastcall cRZCmdLineAdapters::IsSwitchPresentName(const cRZCmdLine *self, void *, const cIGZString &sw)
{
    return self->cRZCmdLine::IsSwitchPresent(sw);
}

bool __fastcall cRZCmdLineAdapters::IsSwitchPresentChar(const cRZCmdLine *self, void *, char sw, cIGZString &param,
                                                        bool trimQuotes)
{
    return self->cRZCmdLine::IsSwitchPresent(sw, param, trimQuotes);
}

int32_t __fastcall cRZCmdLineAdapters::GetIndexOfSwitchName(const cRZCmdLine *self, void *, const cIGZString &sw,
                                                            int32_t start)
{
    return self->cRZCmdLine::GetIndexOfSwitch(sw, start);
}

int32_t __fastcall cRZCmdLineAdapters::GetIndexOfSwitchChar(const cRZCmdLine *self, void *, char sw, int32_t start)
{
    return self->cRZCmdLine::GetIndexOfSwitch(sw, start);
}

bool __fastcall cRZCmdLineAdapters::InsertArgument(cRZCmdLine *self, void *, const cIGZString &arg, int32_t index)
{
    return self->cRZCmdLine::InsertArgument(arg, index);
}

bool __fastcall cRZCmdLineAdapters::EraseArgument(cRZCmdLine *self, void *, int32_t index)
{
    return self->cRZCmdLine::EraseArgument(index);
}

cRZString *__fastcall cRZCmdLineAdapters::GetArgument(const cRZCmdLine *self, void *, int32_t index)
{
    return self->cRZCmdLine::GetArgument(index);
}
