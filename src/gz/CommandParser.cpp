#define _CRT_SECURE_NO_WARNINGS // the original uses the unchecked _vsnprintf family: so do we

#include "gz/CommandParser.h"

#include "gz/MacroDefinition.h"
#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZString.h"
#include "gz/cParserTexts.h"

#include "game/game.h"
#include "game/original.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <intrin.h>
#include <memory>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string_view>
#include <vector>

// The pool's and the table's constructor and destructor, for the hook table.
#pragma comment(linker, "/alternatename:_cp_NamePool_Constructor=??0NamePool@nGZCommandParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cp_NamePool_Destructor=??1NamePool@nGZCommandParser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cp_CommandTable_Destructor=??1CommandTable@nGZCommandParser@@QAE@XZ")

namespace nGZCommandParser {

namespace {

// The game's texts the commands use (gz/cParserTexts.h; the image's strings, so tests can compare the pointers).
constexpr const char *kWrongNumberOfArguments = ts2_rva_db59cc;
constexpr const char *kTrueString = ts2_rva_da4fac;                // set-boolean's value for true
constexpr const char *kFalseString = ts2_rva_da4af4;               // ... and for a false one
constexpr const char *kNewlineString = ts2_rva_d9e644;             // the line end the commands' output writes
constexpr const char *kIndent = ts2_rva_dfd044;                    // "   ": a trace indent step
constexpr const char *kTraceTrue = ts2_rva_da2d44;                 // "true": a traced condition's value
constexpr const char *kTraceFalse = ts2_rva_da2d3c;                // "false"
constexpr const char *kTraceBlockEnd = ts2_rva_e7e520;             // "}\n": the end of a traced condition
constexpr const char *kTraceIf = ts2_rva_e7e524;                   // "if {"
constexpr const char *kTraceElse = ts2_rva_e7e5c8;                 // "else {"
constexpr const char *kTraceEndIf = ts2_rva_e7e6bc;                // "endif\n"
constexpr const char *kTraceEndDef = ts2_rva_e7e7b0;               // "enddef\n"
constexpr const char *kSpace = ts2_rva_da4ca4;                     // " "
constexpr const char *kColonSpace = ts2_rva_da2cd8;                // ": "
constexpr const char *kPathSeparator = ts2_rva_da9e7c;             // ":" (namespace paths; the trace's line numbers)
constexpr const char *kOpenParen = ts2_rva_db12b4;                 // "("
constexpr const char *kCloseParen = ts2_rva_db12b0;                // ")"
constexpr const char *kCloseParenNewline = ts2_rva_df732c;         // ")\n"
constexpr const char *kQuote = ts2_rva_dddf9c;                     // "'"
constexpr const char *kQuoteNewline = ts2_rva_d9f86c;              // "'\n"
constexpr const char *kQuoteEqualsQuote = ts2_rva_e7eb00;          // "' = '"
constexpr const char *kAliasName = ts2_rva_daa7c8;                 // "alias"
constexpr const char *kAliasHelp = ts2_rva_e7eda0;                 // the alias command's help (index 0)
constexpr const char *kAliasLongHelp = ts2_rva_e7ee18;             // ... and its long help (index 1)
constexpr const char *kAliasHelpFormat = ts2_rva_e7eeb8;           // an alias's help: the alias text
constexpr const char *kAliasLongHelpFormat = ts2_rva_e7eec8;       // an alias's long help: its name and text
constexpr const char *kTraceAssignmentsOption = ts2_rva_e7eb68;    // "varAssignment": the trace command's options
constexpr const char *kTraceVariablesOption = ts2_rva_e7eb78;      // "varLookup"
constexpr const char *kScopeOption = ts2_rva_e7eb14;               // "scope" (also dumpparserstate's switch)
constexpr const char *kTraceConditionalsOption = ts2_rva_e7eb84;   // "conditionals"
constexpr const char *kDefinitionsOption = ts2_rva_e7eb08;         // "definitions" (also dumpparserstate's switch)
constexpr const char *kTraceInstantiationsOption = ts2_rva_e7eb94; // "instantiations"
constexpr const char *kVariablesSwitch = ts2_rva_e7eaf4;           // "variables": dumpparserstate's switch
constexpr const char *kSilentSwitch = ts2_rva_e7e818;              // "silent": undefine's switch
constexpr const char *kNoOpenBlock = ts2_rva_e7de20;               // end with no block open
constexpr const char *kBadNamespaceName = ts2_rva_e7e4b0;          // purge's name must end with ':' (the name)
constexpr const char *kVersionTooLow = ts2_rva_e7ecbc;             // the version and the lowest accepted
constexpr const char *kVersionTooHigh = ts2_rva_e7ed00;            // the version and the highest accepted
constexpr const char *kArgumentsHeader = ts2_rva_e7ec08;           // "arguments:\n"
constexpr const char *kElseWithoutIf = ts2_rva_e7e620;             // else outside a conditional
constexpr const char *kElseAfterElse = ts2_rva_e7e640;             // a second else
constexpr const char *kElseIfWithoutIf = ts2_rva_e7e58c;           // elseif outside a conditional
constexpr const char *kElseIfAfterElse = ts2_rva_e7e5b0;           // elseif after else
constexpr const char *kEndIfWithoutIf = ts2_rva_e7e698;            // endif outside a conditional
constexpr const char *kArrayCreateFormat = ts2_rva_e7e9f0;         // "%s %s(%d %d)": the create line arraycreate runs
constexpr const char *kCreateName = ts2_rva_e7e878;                // "create"
constexpr const char *kInternalBufferOverflow = ts2_rva_e7e210;    // "INTERNAL BUFFER OVERFLOW"
constexpr const char *kVector2Format = ts2_rva_e7e2f8;             // "(%g,%g)"
constexpr const char *kVector3Format = ts2_rva_e7e368;             // "(%g,%g,%g)"
constexpr const char *kVector4Format = ts2_rva_e7d48c;             // "(%g,%g,%g,%g)"
constexpr const char *kAssertFailed = ts2_rva_e7dfe8;              // assert's message (the text given)
constexpr const char *kNotDefining = ts2_rva_e7e790;               // enddef with no definition recording
constexpr const char *kUnknownDefinition = ts2_rva_e7e8a4;         // create of an unknown definition (the name)
constexpr const char *kUnbalancedDefinition = ts2_rva_e7e8c0;      // a definition's lines left a meta block open
constexpr const char *kDefinitionError = ts2_rva_e7e954;           // a line failed: error, definition, line
constexpr const char *kDefinitionFileError = ts2_rva_e7e924;       // ... with the file and line first

// Indents the trace output: one "   " for each entry of the condition stack beyond `skip`. The
// state is read again at every step. The count is unsigned: a stack with fewer than `skip` entries
// would loop for a very long time; the callers have checked the depth.
void TraceIndent(cBaseParser *const *state, uint32_t skip)
{
    uint32_t n = static_cast<uint32_t>((*state)->mConditions.size()) - skip;
    if (n == 0) return;
    uint32_t i = 0;
    do {
        (*state)->mOutput->SetRZCharStr(kIndent);
        ++i;
        n = static_cast<uint32_t>((*state)->mConditions.size()) - skip;
    } while (i < n);
}

// The trace line of a conditional: `prefix`, "true" or "false" for the innermost condition, then the line's end.
void TraceCondition(cBaseParser *state, const char *prefix)
{
    cIGZOStream *output = state->mOutput;
    const cBaseParser::Condition &last = state->mConditions.back();
    output->SetRZCharStr(prefix);
    output->SetRZCharStr(last.active == 0 ? kTraceFalse : kTraceTrue); // "false", "true"
    output->SetRZCharStr(kTraceBlockEnd);
}

} // namespace



// ---- number formatting ----------------------------------------------------------------------------

namespace {

// The text did not fit: a NUL goes at the last position used (or the first), and the result is false.
bool FormatOverflow(char *buf, int pos)
{
    int at = pos - 1;
    if (at < 0) at = 0;
    buf[at] = 0;
    return false;
}

} // namespace

bool __cdecl FormatDecimal(double value, char *buf, int size, int precision)
{
    int pos = 0, index = 0;
    if (size <= 0) return false;
    int decimalPoint = 0, sign = 0;
    const char *digits = _fcvt(value, 0x40, &decimalPoint, &sign);
    if (sign != 0) buf[pos++] = '-';
    if (1.0 > std::fabs(value)) {
        if (pos >= size) return FormatOverflow(buf, pos);
        buf[pos++] = '0';
    }
    // The digits before the decimal point.
    if (decimalPoint > 0) {
        do {
            char d = digits[index];
            if (d == 0) break;
            if (pos >= size) return FormatOverflow(buf, pos);
            buf[pos++] = d;
            ++index;
        } while (index < decimalPoint);
    }
    // The position after the last nonzero digit still to be written.
    if (digits[index] != 0) {
        int lastNonZero = index;
        for (const char *d = digits + index; *d != 0; ++d)
            if (*d != '0') lastNonZero = static_cast<int>(d - digits) + 1;
        if (lastNonZero > index && precision > 0) {
            if (pos >= size) return FormatOverflow(buf, pos);
            buf[pos++] = '.';
            // A value below 0.1: the zeros between the point and the first digit.
            if (decimalPoint < 0) {
                do {
                    if (pos >= size) return FormatOverflow(buf, pos);
                    buf[pos++] = '0';
                    ++decimalPoint;
                } while (decimalPoint < 0);
            }
            for (int written = 0; written < precision;) {
                if (index >= lastNonZero) break;
                char d = digits[index];
                if (d == 0) break;
                if (pos >= size) {
                    // Out of room in the fraction: the text is cut back to the last digit that is not
                    // a zero, and the result is false.
                    int at = pos - 1;
                    if (at < 0) at = 0;
                    for (;;) {
                        buf[at] = 0;
                        --at;
                        if (at <= 0) break;
                        if (buf[at] != '0') break;
                    }
                    return false;
                }
                buf[pos++] = d;
                ++index;
                ++written;
            }
        }
    }
    if (pos >= size) return FormatOverflow(buf, pos);
    buf[pos] = 0;
    return true;
}

bool __cdecl FormatGeneral(double value, char *buf, int size, int precision)
{
    if (value == 0.0) return FormatDecimal(value, buf, size, precision);
    int32_t exponent = static_cast<int32_t>(std::floor(std::log10(std::fabs(value))));
    if (exponent < precision && exponent >= -4) return FormatDecimal(value, buf, size, precision);
    // Scientific notation: the room kept for the exponent is its digit count, from the exponent as
    // a number (a negative one counts as one digit) plus the 'e' and the sign.
    int digitsOfExponent = 1;
    for (int32_t limit = 10; exponent >= limit; limit *= 10) ++digitsOfExponent;
    double mantissa = std::pow(10.0, static_cast<double>(-exponent)) * value;
    if (!FormatDecimal(mantissa, buf, size - digitsOfExponent - 2, precision - 1)) return false;
    char *end = buf + std::strlen(buf);
    end[0] = 'e';
    end[1] = exponent < 0 ? '-' : '+';
    int32_t magnitude = exponent < 0 ? -exponent : exponent;
    _itoa(magnitude, end + 2, 10);
    return true;
}

bool __cdecl PrintDoubles(char *out, int size, const char *fmt, ...)
{
    char *end = out + size;
    char *p = out;
    va_list ap;
    va_start(ap, fmt);
    char c = *fmt++;
    while (c != 0) {
        size_t advance;
        if (c == '%') {
            double value = va_arg(ap, double);
            ++fmt; // the conversion character
            if (!FormatGeneral(value, p, static_cast<int>(end - p), 6)) {
                va_end(ap);
                return false;
            }
            advance = std::strlen(p);
        } else {
            if (p == end) {
                va_end(ap);
                return false;
            }
            *p = c;
            advance = 1;
        }
        c = *fmt;
        p += advance;
        ++fmt;
    }
    va_end(ap);
    if (p == end) return false;
    *p = 0;
    return true;
}

// ---- name tables ----------------------------------------------------------------------------------

bool KeyRange::EntryBeforeKey(const EnumEntry *entry, uint32_t /*unused*/) const
{
    size_t keyLength = static_cast<size_t>(end - begin);
    if (entry->name.size() != keyLength) return entry->name.size() < keyLength;
    // Same length: the bytes are compared from the last one backwards, as signed chars.
    const char *e = entry->name.c_str() + entry->name.size();
    const char *k = end;
    while (e != entry->name.c_str()) {
        if (k == begin) return false;
        --e;
        --k;
        if (*k > *e) return true;
        if (*k < *e) return false;
    }
    return false;
}

bool KeyRange::KeyBeforeEntry(uint32_t /*unused*/, const EnumEntry *entry) const
{
    size_t keyLength = static_cast<size_t>(end - begin);
    if (keyLength != entry->name.size()) return keyLength < entry->name.size();
    const char *e = entry->name.c_str() + entry->name.size();
    const char *k = end;
    while (k != begin) {
        if (e == entry->name.c_str()) return false;
        --e;
        --k;
        if (*e > *k) return true;
        if (*e < *k) return false;
    }
    return false;
}

namespace {

struct EnumOrder {
    bool operator()(const EnumEntry &entry, const KeyRange &key) const { return key.EntryBeforeKey(&entry, 0); }
    bool operator()(const KeyRange &key, const EnumEntry &entry) const { return key.KeyBeforeEntry(0, &entry); }
};

} // namespace

void __cdecl FindEnumRange(EntryRange *out, const EnumEntry *first, const EnumEntry *last, const void * /*keyWord*/, KeyRange key)
{
    auto range = std::equal_range(first, last, key, EnumOrder{});
    out->first = range.first;
    out->last = range.second;
}

int32_t EnumTable::Lookup(const char *name) const
{
    KeyRange key{name + std::strlen(name), name};
    EntryRange range;
    FindEnumRange(&range, entries.data(), entries.data() + entries.size(), &name, key);
    if (range.first == range.last) throw cError("Unknown enum '%s'", name);
    return range.first->value;
}

int32_t EnumTable::LookupToken(const char *text, uint32_t length) const
{
    KeyRange key{text + length, text};
    EntryRange range;
    FindEnumRange(&range, entries.data(), entries.data() + entries.size(), &text, key);
    // ORIGINAL-BUG: the message's %s is the token's start, so it shows the rest of the text after the name too.
    if (range.first == range.last) throw cError("Unknown enum '%s'", text);
    return range.first->value;
}

bool EnumTable::TryLookup(const char *name, int32_t *out) const
{
    KeyRange key{name + std::strlen(name), name};
    EntryRange range;
    FindEnumRange(&range, entries.data(), entries.data() + entries.size(), &name, key);
    if (range.first == range.last) return false;
    *out = range.first->value;
    return true;
}

// ---- the command table of a block -----------------------------------------------------------------

namespace {


bool SameBytes(const char *a, const char *b, uint32_t length)
{
    return length == 0 || std::memcmp(a, b, length) == 0;
}

// The original moves a node in the list with a fixed order of pointer writes, inline in several
// places: `node` (whose successor is `next`) goes just before `target`. The writes are kept in
// order, since they give different lists when the nodes are next to each other.
void MoveBefore(CommandNode *node, CommandNode *next, CommandNode *target)
{
    CommandNode *before = node->prev;
    before->next = next;
    CommandNode *nextPrev = next->prev;
    nextPrev->next = target;
    CommandNode *targetPrev = target->prev;
    targetPrev->next = node;
    target->prev = nextPrev;
    next->prev = before;
    node->prev = targetPrev;
}

} // namespace

// The bucket vector is filled as the original (a vector helper, 0x15fdc0) does it: when it already
// has n elements or more they are all set to `value` and its size does not change; otherwise a block
// of exactly n elements replaces it.
void FillBuckets(std::vector<CommandNode *> &buckets, size_t n, CommandNode *value)
{
    if (buckets.size() >= n) {
        std::fill(buckets.begin(), buckets.end(), value);
        return;
    }
    std::vector<CommandNode *> fresh;
    fresh.reserve(n);
    fresh.assign(n, value);
    buckets.swap(fresh);
}

uint32_t HashName(const char *name, uint32_t length)
{
    uint32_t hash = 0;
    for (uint32_t i = 0; i < length; ++i) {
        uint32_t sum = hash + static_cast<uint32_t>(static_cast<int32_t>(static_cast<signed char>(name[i])));
        hash = sum + (sum < hash ? 1u : 0u);
    }
    return hash;
}

FindResult *CommandTable::Find(FindResult *out, const KeyView *key, uint32_t hash) const
{
    CommandNode *const *bucket = buckets.data() + 2 * (hash & mask);
    CommandNode *last = bucket[1];
    if (last == head) {
        out->position = head;
        out->found = nullptr;
        return out;
    }
    CommandNode *first = bucket[0];
    for (CommandNode *node = last;; node = node->prev) {
        if (key->length == node->keyLength && SameBytes(key->ptr, node->key, key->length)) {
            out->position = node->next;
            out->found = node;
            return out;
        }
        if (node == first) {
            out->position = node;
            out->found = nullptr;
            return out;
        }
    }
}

InsertResult *CommandTable::Insert(InsertResult *out, const KeyView *key)
{
    uint32_t hash = HashName(key->ptr, key->length);
    FindResult where;
    Find(&where, key, hash);
    if (where.found) {
        out->node = where.found;
        out->inserted = 0;
        return out;
    }
    if (size == 0xccccccc) throw std::range_error("list<T> too long");
    auto *node = static_cast<CommandNode *>(::operator new(sizeof(CommandNode)));
    node->key = key->ptr;
    node->keyLength = key->length;
    node->value = nullptr;
    CommandNode *position = where.position;
    // Grow the table first when the new node would pass the load limit: the bucket count then becomes
    // 8 times the old one (while that is below 512 and enough), or the count that is needed.
    float afterInsert = static_cast<float>(size + 1);
    if (afterInsert / static_cast<float>(bucketCount) > maxLoad) {
        float needed = static_cast<float>(std::ceil(static_cast<double>(afterInsert / maxLoad)));
        uint32_t wanted = static_cast<uint32_t>(static_cast<int64_t>(needed));
        uint32_t target = wanted > 8 ? wanted : 8;
        uint32_t request;
        if (bucketCount >= target) request = bucketCount;
        else if (bucketCount >= 0x200) request = target;
        else request = (bucketCount << 3) >= target ? (bucketCount << 3) : target;
        try {
            Rehash(request);
        } catch (...) {
            ::operator delete(node, sizeof(CommandNode));
            throw;
        }
        KeyView nodeKey{node->key, node->keyLength};
        FindResult again;
        Find(&again, &nodeKey, hash);
        position = again.position;
    }
    CommandNode *previous = position->prev;
    ++size;
    node->prev = previous;
    node->next = position;
    previous->next = node;
    position->prev = node;
    CommandNode **bucket = buckets.data() + 2 * (hash & mask);
    CommandNode *first = bucket[0];
    if (first == head) {
        bucket[0] = node;
        bucket[1] = node;
    } else if (first == position) {
        bucket[0] = node;
    } else if (bucket[1] == previous) {
        bucket[1] = node;
    }
    out->node = node;
    out->inserted = 1;
    return out;
}

void CommandTable::Rehash(uint32_t n)
{
    if (n > 0x10000000) throw std::range_error("invalid hash bucket count");
    unsigned long top;
    _BitScanReverse(&top, (n - 1) | 1);
    uint32_t count = 1u << ((top + 1) & 31); // the shift count is taken mod 32, as the x86 shift does
    CommandNode *sentinel = head;
    FillBuckets(buckets, 2 * static_cast<size_t>(count), sentinel);
    bucketCount = count;
    mask = count - 1;
    // Every node goes into the bucket of its hash; nodes with equal keys end up next to each other.
    CommandNode *node = sentinel->next;
    if (node == sentinel) return;
    do {
        CommandNode *next = node->next;
        uint32_t hash = HashName(node->key, node->keyLength);
        CommandNode **bucket = buckets.data() + 2 * (hash & mask);
        CommandNode *first = bucket[0];
        if (first == sentinel) {
            bucket[0] = node;
            bucket[1] = node;
        } else {
            CommandNode *last = bucket[1];
            if (node->keyLength == last->keyLength && SameBytes(node->key, last->key, node->keyLength)) {
                // Equal to the last node: just after it, as the new last.
                CommandNode *after = last->next;
                if (after != node) MoveBefore(node, next, after);
                bucket[1] = node;
            } else {
                // Look for an equal key from the node before the last back to the first.
                CommandNode *cursor = last;
                CommandNode *equal = nullptr;
                if (first != last) {
                    do {
                        cursor = cursor->prev;
                        if (node->keyLength == cursor->keyLength && SameBytes(node->key, cursor->key, node->keyLength)) {
                            equal = cursor;
                            break;
                        }
                    } while (cursor != first);
                }
                if (equal) {
                    MoveBefore(node, next, equal->next);
                } else {
                    MoveBefore(node, next, cursor);
                    bucket[0] = node;
                }
            }
        }
        node = next;
    } while (node != sentinel);
}

void __cdecl CommandTable::ClearNodes(void * /*unused*/, CommandNode *headNode)
{
    headNode->prev->next = nullptr;
    for (CommandNode *node = headNode->next; node;) {
        CommandNode *next = node->next;
        if (node->value) static_cast<cICommand *>(node->value)->Release();
        ::operator delete(node, sizeof(CommandNode));
        node = next;
    }
}

CommandTable::CommandTable()
    : maxLoad(1.0f), head(static_cast<CommandNode *>(::operator new(sizeof(CommandNode)))), size(0), mask(7), bucketCount(8)
{
    head->next = head;
    head->prev = head;
    try {
        buckets.assign(2 * bucketCount, head);
    } catch (...) { // a constructor that throws runs no destructor: the sentinel would leak
        ::operator delete(head, sizeof(CommandNode));
        throw;
    }
}

CommandTable::~CommandTable()
{
    // The bucket storage goes first, as in the original (callers that count frees see the same order).
    std::vector<CommandNode *>().swap(buckets);
    ClearNodes(&head, head);
    ::operator delete(head, sizeof(CommandNode));
}

void CommandTable::Clear()
{
    ClearNodes(&head, head);
    head->next = head;
    head->prev = head;
    size = 0;
    std::fill(buckets.begin(), buckets.end(), head);
}

NamePool::NamePool() : head(new Chunk), count(0), used(0x1000)
{
    head->next = head;
    head->prev = head;
}

NamePool::~NamePool()
{
    Clear();
    delete head;
}

void NamePool::Clear()
{
    while (count != 0) {
        Chunk *last = head->prev;
        delete[] last->block; // the original frees it as a scalar of one byte (harmless)
        last->prev->next = last->next;
        last->next->prev = last->prev;
        --count;
        delete last;
    }
    used = 0x1000;
}

KeyView *NamePool::Store(KeyView *out, const KeyView *key)
{
    uint32_t length = key->length;
    if (used + length > 0x1000) {
        // The original allocates the block first, then checks the list's limit and allocates the record, so a throw
        // there leaks the block; ours checks, then builds the record, so a throw leaves the pool as it was.
        if (count == 0x15555555) throw std::range_error("list<T> too long");
        std::unique_ptr<Chunk> chunk(new Chunk);
        // ORIGINAL-BUG: the original's block is always 4 KB, so a name longer than that is copied past its end (no
        // command, variable or namespace name the game's scripts use comes near it). Ours makes the block as long as
        // the name; `used` then passes 4 KB, so the next name takes a new block, as after a full one.
        chunk->block = new uint8_t[length > 0x1000 ? length : 0x1000];
        Chunk *last = head->prev;
        chunk->next = head;
        chunk->prev = last;
        head->prev = chunk.get();
        last->next = chunk.release();
        ++count;
        used = 0;
    }
    uint8_t *copy = head->prev->block + used;
    used += length;
    std::memcpy(copy, key->ptr, length);
    out->ptr = reinterpret_cast<const char *>(copy);
    out->length = length;
    return out;
}

void __cdecl FoldName(KeyView *key)
{
    char *p = const_cast<char *>(key->ptr);
    for (uint32_t i = 0; i < key->length; ++i) p[i] = static_cast<char>(p[i] & 0xdf);
}

cICommand *LookupCommand(CommandTable &table, const char *name, uint32_t length, bool fold)
{
    KeyView key{name, length};
    char folded[0x80];
    if (fold) {
        if (length >= 0x80) return nullptr;
        std::memcpy(folded, name, length);
        key.ptr = folded;
        FoldName(&key);
    }
    FindResult where;
    table.Find(&where, &key, HashName(key.ptr, key.length));
    CommandNode *node = where.found ? where.found : table.head;
    if (node == table.head) return nullptr;
    auto *command = static_cast<cICommand *>(node->value);
    // A held pointer's copy and destruction (taken, then dropped), as the original's inlined cRZAutoRefCount does.
    if (command) command->AddRef();
    if (command) command->Release();
    return command;
}

const char *__cdecl NextToken(uint32_t *length, const char *text)
{
    const std::string &separatorText = ts2_rva_107479c; // the game's separator string
    const char *separators = separatorText.c_str();
    size_t leading = std::strspn(text, separators);
    const char *token = text + leading;
    size_t tokenLength = std::strcspn(token, separators);
    *length = static_cast<uint32_t>(tokenLength);
    return tokenLength == 0 ? nullptr : token;
}

float __cdecl EvalFloatInRange(cIBaseParser *parser, const char *text, float minVal, float maxVal)
{
    const float value = parser->EvalFloat(text);
    // Match the original's comiss+ja checks (0xaf6fa8, 0xaf6fb0): NaN fails both strict comparisons and returns.
    if (value < minVal || value > maxVal) {
        throw cError("argument out of range: expecting [%g..%g], got %g", static_cast<double>(minVal),
                     static_cast<double>(maxVal), static_cast<double>(value));
    }
    return value;
}

cICommand *cBaseParser::FindCommand(const char *name, uint32_t length)
{
    // The open blocks first, innermost first, then the global commands.
    for (int32_t top = static_cast<int32_t>(mOpenBlocks.size()) - 1; top >= 0; --top) {
        if (cICommand *found = mOpenBlocks[top]->FindCommand(name, length)) return found;
    }
    return LookupCommand(mCommands, name, length, mCaseSensitive == 0);
}

bool cIfCommand::HandleLine(cIGZString *line, uint32_t /*active*/)
{
    if (mState->mConditions.back().active != 0) return true;
    const char *text = line->ToChar();
    uint32_t length;
    const char *token = NextToken(&length, text);
    if (!token) return false;
    // The words that belong to the conditional commands themselves.
    // (The original compares against each word's length kept in a global, set at start-up to its strlen.)
    static constexpr std::string_view kKeywords[] = {"if", "elseif", "else", "endif"};
    for (std::string_view keyword : kKeywords)
        if (std::string_view(token, length) == keyword) return true;
    if (cICommand *command = mState->FindCommand(token, length)) {
        cIMetaCommand *meta = nullptr;
        if (command->QueryInterface(cIMetaCommand::kIid, reinterpret_cast<void **>(&meta))) meta->Open(token + length);
        if (meta) meta->Release();
    }
    return false;
}

// ---- the throw helper -----------------------------------------------------------------------------

namespace {

// The error for a message the helpers formatted into their buffer: the text as it stands, one character short of the
// buffer's length at most, so cError's own buffer of the same size always keeps its terminating NUL.
// ORIGINAL-BUG: the original passes the formatted text to cError as its format string, with no arguments, so a '%'
// that reached the text (from an argument such as a file name, or a "%%" in the format) is read as a conversion again,
// its value taken from whatever the original's frame holds; and a text of 2048 characters or more, not terminated, is
// read on past the buffer. Ours keeps the text (cut to 2047 characters): the same message whenever it holds no '%'
// and is shorter than the buffer (the only case the game's own messages reach).
[[noreturn]] void ThrowFormatted(const char *message, size_t capacity)
{
    throw cError("%.*s", static_cast<int>(strnlen(message, capacity - 1)), message);
}

} // namespace

void __cdecl ThrowUnless(bool ok, const char *fmt, ...)
{
    if (ok) return;
    char (&message)[0x800] = ts2_rva_10f6bc8; // a 2 KB buffer in the game's data
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(message, sizeof(message), fmt, ap); // not terminated at 2048 characters or more
    va_end(ap);
    ThrowFormatted(message, sizeof(message));
}

void __cdecl ThrowIfNull(const void *p, const char *fmt, ...)
{
    if (p) return;
    char (&message)[0x800] = ts2_rva_10fa248; // ThrowUnless's twin has its own 2 KB buffer
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(message, sizeof(message), fmt, ap);
    va_end(ap);
    ThrowFormatted(message, sizeof(message));
}

// ---- name and help strings ------------------------------------------------------------------------

// Each command's name and help: the image's strings at the RVAs given (gz/cParserTexts.h).
#define NGZ_STRINGS(cls, name, help)                                                                    \
    const char *cls::GetName() { return ts2_rva_##name; }                                              \
    const char *cls::GetHelp(uint32_t) { return ts2_rva_##help; }

NGZ_STRINGS(cArrayCreateCommand, e7e9a8, e7e9b4);
NGZ_STRINGS(cAssertCommand, e7dfa0, e7dfa8);
NGZ_STRINGS(cCreateCommand, e7e878, e7e880);
NGZ_STRINGS(cDebugParserCommand, dcde40, e7eb48);
NGZ_STRINGS(cDebuggerBreakCommand, e7ec40, e7ec50);
NGZ_STRINGS(cDefineCommand, e48120, e7e6f8);
NGZ_STRINGS(cDumpParserStateCommand, e7eab8, e7eac0);
NGZ_STRINGS(cElseCommand, e7ae7c, e7e5fc);
NGZ_STRINGS(cElseIfCommand, e7e52c, e7e568);
NGZ_STRINGS(cEndCommand, dbc374, e7de10);
NGZ_STRINGS(cEndDefCommand, e7e73c, e7e770);
NGZ_STRINGS(cEndIfCommand, e7e534, e7e680);
NGZ_STRINGS(cEvalCommand, e7df44, e7df4c);
NGZ_STRINGS(cIfCommand, e7e500, e7e504);
NGZ_STRINGS(cIgnoreErrorsCommand, e7de60, e7de70);
NGZ_STRINGS(cIncludeCommand, e7dc94, e7dc9c);
NGZ_STRINGS(cListCommandsCommand, e7dec8, e7ded0);
NGZ_STRINGS(cLogCommand, e09304, e7ea74);
NGZ_STRINGS(cNamespaceCommand, e7e414, e7e420);
NGZ_STRINGS(cPurgeCommand, e7e46c, e7e474);
NGZ_STRINGS(cSetBCommand, e7e108, e7e110);
NGZ_STRINGS(cSetCCommand, e7e258, e7e260);
NGZ_STRINGS(cSetCommand, e7e02c, e7e030);
NGZ_STRINGS(cSetECommand, e7e07c, e7e088);
NGZ_STRINGS(cSetFCommand, e7e1d8, e7e1e0);
NGZ_STRINGS(cSetICommand, e7e164, e7e16c);
NGZ_STRINGS(cSetV2Command, e7e2bc, e7e2c4);
NGZ_STRINGS(cSetV3Command, e7e32c, e7e334);
NGZ_STRINGS(cSetV4Command, e7e3a0, e7e3a8);
NGZ_STRINGS(cShowArgumentsCommand, e7ebd0, e7ebe0);
NGZ_STRINGS(cSincludeCommand, e7dce4, e7dcf0);
NGZ_STRINGS(cTraceCommand, dd0b2c, e7ea2c);
NGZ_STRINGS(cUndefineCommand, e7e7e4, e7e7f0);
NGZ_STRINGS(cVersionCommand, dbc1a4, e7ec98);
NGZ_STRINGS(cWildIncludeCommand, e7dd60, e7dd70);

#undef NGZ_STRINGS

const char *cAliasCommand::GetName()
{
    return kAliasName;
}

const char *cAliasCommand::GetHelp(uint32_t index)
{
    if (index == 0) return kAliasHelp;
    if (index == 1) return kAliasLongHelp;
    return nullptr;
}

// ---- cAliasStubCommand ----------------------------------------------------------------------------

cAliasStubCommand::cAliasStubCommand(const char *name, const char *target, const char *shortHelp, const char *help)
    : mName(name), mTarget(target), mShortHelp(shortHelp), mHelp(help)
{
}

void cAliasStubCommand::SetContext(cIBaseParser *parser, void *state)
{
    mParser = parser;
    mState = state;
}

const char *cAliasStubCommand::GetName()
{
    return mName.c_str();
}

const char *cAliasStubCommand::GetHelp(uint32_t index)
{
    if (index == 0) return mShortHelp.c_str();
    if (index == 1) return mHelp.c_str();
    return nullptr;
}

void cAliasStubCommand::Execute(cIArguments *args)
{
    // The command line is the stored one with every argument after the first appended, space separated.
    std::string line(mTarget);
    int32_t count = args->Count();
    if (count > 1) {
        int32_t i = 1;
        do {
            line.append(kSpace, 1);
            const char *text = args->Argument(static_cast<uint32_t>(i));
            line.append(text, std::strlen(text));
            ++i;
            count = args->Count();
        } while (i < count);
    }
    mParser->RunLine(line.c_str());
}

// ---- Execute --------------------------------------------------------------------------------------

void cEvalCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    mParser->RunLine(a[0]);
}

void cIgnoreErrorsCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    mState->mIgnoreErrors = mParser->EvalBool(a[0]);
}

void cIncludeCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    mParser->RunFile(a[0], 1);
}

void cSincludeCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    mParser->RunFile(a[0], 3);
}

void cTraceCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    cIGZOStream *output = mState->mOutput;
    const char *const *a = args->PositionalExactly(1);
    output->SetRZCharStr(a[0]);
    output->SetRZCharStr(kNewlineString);
}

void cSetCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    mState->SetVariable(a[0], a[1]);
}

void cSetBCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    // The variable gets one of two fixed strings: the first when the parser says the text is true.
    const char *text = mParser->EvalBool(a[1]) ? kTrueString : kFalseString;
    mState->SetVariable(a[0], text);
}

void cDebugParserCommand::Execute(cIArguments *args)
{
    // Each option of the command is looked up by name; when the argument list has it, the parser is asked whether its
    // value is true, and the answer goes to the parser's trace flag of that name.
    const struct {
        const char *name; // the option name
        uint8_t &flag;    // the flag it sets
    } options[] = {
        {kTraceAssignmentsOption, mState->mTraceAssignments},  {kTraceVariablesOption, mState->mTraceVariables},
        {kScopeOption, mState->mTraceNamespaces},   {kTraceConditionalsOption, mState->mTraceConditionals},
        {kDefinitionsOption, mState->mTraceDefinitions},  {kTraceInstantiationsOption, mState->mTraceInstantiations},
    };
    for (const auto &option : options) {
        if (const char *const *value = args->TakeSwitchArgumentsExactly(option.name, 1)) option.flag = mParser->EvalBool(value[0]);
    }
    args->CheckSwitchesUsed();
}

void cDebuggerBreakCommand::Execute(cIArguments *args)
{
    // Only checks its argument count: `this` is not used.
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
}

void cEndCommand::Execute(cIArguments *args)
{
    // Closes the innermost open block.
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
    ThrowUnless(!mState->mOpenBlocks.empty(), kNoOpenBlock);
    cIBlockCommand *block = mState->mOpenBlocks.back();
    mState->mOpenBlocks.pop_back();
    block->EndBlock();
}

void cListCommandsCommand::Execute(cIArguments *args)
{
    // Each global command, then each meta command, is asked for its name and its help (index 0); the answers are not
    // used.
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
    for (CommandNode *node = mState->mCommands.head->next; node != mState->mCommands.head; node = node->next) {
        static_cast<cICommand *>(node->value)->GetName();
        static_cast<cICommand *>(node->value)->GetHelp(0);
    }
    for (void **item = mState->mMetaCommands.mFirst; item != mState->mMetaCommands.mLast; ++item) {
        static_cast<cICommand *>(*item)->GetName();
        static_cast<cICommand *>(*item)->GetHelp(0);
    }
}

void cPurgeCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(1);
    const char *name = a[0];
    // The namespace name must end with a colon (and have something before it).
    size_t length = std::strlen(name);
    ThrowUnless(length > 1 && name[length - 1] == ':', kBadNamespaceName, name);
    mState->PurgeNamespace(args->PositionalExactly(1)[0]);
}

void cNamespaceCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    mState->PushOpenBlock(this);
    mState->PushNamespace(args->PositionalExactly(1)[0]);
}

void cVersionCommand::Execute(cIArguments *args)
{
    const char *const *a = args->PositionalExactly(1);
    int32_t version = mParser->EvalInt(a[0]);
    mState->mVersion = version;
    // The parser can limit the versions it accepts.
    if (mState->mVersionRangeSet != 0) {
        if (version < mState->mLowestVersion) throw cError(kVersionTooLow, version, mState->mLowestVersion);
        if (version > mState->mHighestVersion) throw cError(kVersionTooHigh, version, mState->mHighestVersion);
    }
    args->CheckSwitchesUsed();
}

void cShowArgumentsCommand::Execute(cIArguments *args)
{
    mState->mOutput->SetRZCharStr(kArgumentsHeader);
    for (int32_t i = 0; i < args->Count(); ++i) {
        cIGZOStream *output = mState->mOutput;
        output->SetUint32(static_cast<uint32_t>(i));
        output->SetRZCharStr(kColonSpace);
        output->SetRZCharStr(args->Argument(static_cast<uint32_t>(i)));
        output->SetRZCharStr(kNewlineString);
    }
}

void cSetICommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    // The number is written over a buffer that starts as the longest 64-bit decimal text.
    char buffer[22] = "-18446744073709551616";
    _itoa(mParser->EvalInt(a[1]), buffer, 10);
    mState->SetVariable(a[0], buffer);
}

void cSetECommand::Execute(cIArguments *args)
{
    // sete name value "choice choice ...": sets the variable only when the value is one of the choices.
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(3);
    // The choices as a local cArguments (its members called directly, as the original does).
    cArguments choices;
    choices.cArguments::Parse(a[2], 0, mParser->IsCaseSensitive());
    uint32_t count;
    const char *const *list = choices.cArguments::Positional(&count, 1, 0x7fffffff);
    int32_t i = 0;
    for (; i < static_cast<int32_t>(count); ++i)
        if (std::strcmp(list[i], a[1]) == 0) break;
    ThrowUnless(i != static_cast<int32_t>(count), "Unknown enum");
    mState->SetVariable(a[0], a[1]);
}

namespace {

// A definition's parameter names, as the interface the original calls them through.
cIArguments *Parameters(cMacroDefinition *definition) { return &definition->mParameters; }

// 0xafd520 (ours, gz/MacroDefinition.cpp): std::equal_range of `name` over the definitions; `keyWord` is passed along
// and not used (as FindEnumRange's).
DefinitionRange FindDefinitions(cBaseParser *parser, const void *keyWord, const char *name)
{
    std::vector<DefinitionRef> &definitions = parser->mDefinitions.mVector;
    DefinitionRange found;
    EqualRangeDefinitions(&found, definitions.data(), definitions.data() + definitions.size(), keyWord,
                          DefinitionKey{name + std::strlen(name), name});
    return found;
}

// The name-table order (length first, then the bytes from the last one, as signed chars): true when a sorts before b.
bool NameBefore(const std::string &a, const std::string &b)
{
    if (a.size() != b.size()) return a.size() < b.size();
    const char *aBegin = a.data(), *aEnd = aBegin + a.size();
    const char *bBegin = b.data(), *bEnd = bBegin + b.size();
    while (aEnd != aBegin) {
        if (bEnd == bBegin) return false;
        signed char x = *--aEnd, y = *--bEnd;
        if (x < y) return true;
        if (x > y) return false;
    }
    return bEnd != bBegin;
}

} // namespace

void cUndefineCommand::Execute(cIArguments *args)
{
    // undefine [-quiet] name: removes a definition. Not while a definition is being run; an unknown name throws unless
    // the option is given.
    bool quiet = args->TakeSwitch(kSilentSwitch); // "silent" (the image's string: tests compare the pointer)
    args->CheckSwitchesUsed();
    ThrowUnless(mState->mPendingCalls.empty(), "Inside definition");
    const char *const *a = args->PositionalExactly(1);
    DefinitionRange found = FindDefinitions(mState, a, a[0]);
    if (found.first == found.last) {
        if (quiet) return;
        throw cError("Unknown definition %s", a[0]);
    }
    if (mState->mTraceDefinitions) {
        // Echo: the command's name, a space, the definition's name, a newline.
        cIGZOStream *output = mState->mOutput;
        output->SetRZCharStr(args->Argument(0));
        output->SetRZCharStr(kSpace);
        output->SetRZCharStr(a[0]);
        output->SetRZCharStr(kNewlineString);
    }
    // The ones after it moved down (each assignment counts the new one and releases the old), the last released.
    std::vector<DefinitionRef> &definitions = mState->mDefinitions.mVector;
    definitions.erase(definitions.begin() + (found.first - definitions.data()));
}

void cElseCommand::Execute(cIArguments *args)
{
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
    ThrowUnless(mState->mConditions.size() != 1, kElseWithoutIf);
    ThrowUnless(mState->mConditions.back().elseSeen == 0, kElseAfterElse);
    // When the enclosing text is being run, the else flips the current branch.
    if (mState->mConditions.end()[-2].active != 0) {
        cBaseParser::Condition &last = mState->mConditions.back();
        last.active = last.active == 0;
    }
    mState->mConditions.back().elseSeen = 1;
    if (mState->mTraceConditionals) {
        TraceIndent(&mState, 2);
        TraceCondition(mState, kTraceElse);
    }
}

void cElseIfCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    ThrowUnless(mState->mConditions.size() != 1, kElseIfWithoutIf);
    ThrowUnless(mState->mConditions.back().elseSeen == 0, kElseIfAfterElse);
    if (mState->mConditions.end()[-2].active != 0) {
        cBaseParser::Condition &last = mState->mConditions.back();
        last.active = last.active == 0;
    }
    if (mState->mTraceConditionals) {
        TraceIndent(&mState, 2);
        TraceCondition(mState, kTraceElse);
    }
    // The new entry: one level deeper than the last; when the last is active, the parser evaluates
    // the condition. Quirk (harmless): when the last is not active, the two padding bytes of
    // the new entry are whatever the stack held; here they are zero.
    cBaseParser::Condition entry{};
    entry.level = mState->mConditions.back().level + 1;
    if (mState->mConditions.back().active != 0) entry.active = mParser->EvalBool(args->PositionalExactly(1)[0]);
    mState->mConditions.push_back(entry);
    if (mState->mTraceConditionals) {
        TraceIndent(&mState, 2);
        TraceCondition(mState, kTraceIf);
    }
}

void cIfCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    mState->PushMetaBlock(this);
    cBaseParser::Condition entry{};
    entry.level = 1;
    // The condition is evaluated by the parser state, not by the parser the command was registered with.
    if (mState->mConditions.back().active != 0) entry.active = mState->EvalBool(args->PositionalExactly(1)[0]);
    mState->mConditions.push_back(entry);
    if (mState->mTraceConditionals) {
        TraceIndent(&mState, 2);
        TraceCondition(mState, kTraceIf);
    }
}

void cEndIfCommand::Execute(cIArguments *args)
{
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
    ThrowUnless(mState->mConditions.size() != 1, kEndIfWithoutIf);
    mState->PopMetaBlock();
    std::vector<cBaseParser::Condition> &conditions = mState->mConditions;
    conditions.resize(conditions.size() - static_cast<uint32_t>(conditions.back().level));
    if (mState->mTraceConditionals) {
        TraceIndent(&mState, 1);
        mState->mOutput->SetRZCharStr(kTraceEndIf);
    }
}

uint32_t cEndIfCommand::GetLevelOffset()
{
    return static_cast<uint32_t>(-mState->mConditions.back().level);
}

void cNamespaceCommand::EndBlock()
{
    mState->PopNamespace();
}

void cIfCommand::Open(const char * /*rest*/)
{
    mState->PushMetaBlock(this);
}

void cDefineCommand::Open(const char * /*rest*/)
{
    mState->PushMetaBlock(this);
}

void cWildIncludeCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    uint32_t count = 0;
    const char *const *a = args->Positional(&count, 1, 2);
    // One option is understood: the second argument "subfolders" (any case) makes the include recursive.
    uint32_t flags = 1;
    if (count == 2) {
        cRZString option("subfolders");
        if (option.IsEqual(a[1], false)) flags = 5;
    }
    mParser->RunFiles(a[0], flags);
}

void cArrayCreateCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    uint32_t count = static_cast<uint32_t>(mParser->EvalInt(a[1]));
    // Runs "create <name>(<index> <count>)" through the parser for each index.
    for (uint32_t i = 0; i < count; ++i) {
        cRZString command;
        command.Sprintf(kArrayCreateFormat, kCreateName, a[0], i, count);
        mParser->RunLine(command.ToChar());
    }
}

void cAliasCommand::Execute(cIArguments *args)
{
    // alias name "command line" [short help] [long help]: registers a command that runs the line with its own
    // arguments appended. The argument list writes the count back (the original passes the address of the argument
    // slot of its own frame, which holds `args`).
    uint32_t count = 0;
    const char *const *a = args->Positional(&count, 2, 4);
    cRZString shortHelp, longHelp;
    if (count > 2) shortHelp.mString.assign(a[2], std::strlen(a[2]));
    else shortHelp.Sprintf(kAliasHelpFormat, a[1]);
    if (count > 3) longHelp.mString.assign(a[3], std::strlen(a[3]));
    else longHelp.Sprintf(kAliasLongHelpFormat, a[0], a[1]);
    mParser->RegisterCommand(new cAliasStubCommand(a[0], a[1], shortHelp.ToChar(), longHelp.ToChar()));
}

namespace {

// The set-vector commands: the variable is set to the text "(x,y,...)" of the vector the parser read, formatted into
// a stack buffer of the given size.
template <size_t N, size_t BufferSize> void SetVectorText(cBaseParser *state, const char *name, const float *v, const char *format)
{
    char text[BufferSize];
    bool ok;
    if constexpr (N == 2) ok = PrintDoubles(text, BufferSize, format, double(v[0]), double(v[1]));
    else if constexpr (N == 3) ok = PrintDoubles(text, BufferSize, format, double(v[0]), double(v[1]), double(v[2]));
    else ok = PrintDoubles(text, BufferSize, format, double(v[0]), double(v[1]), double(v[2]), double(v[3]));
    if (!ok) throw cError(kInternalBufferOverflow); // "INTERNAL BUFFER OVERFLOW"
    state->SetVariable(name, text);
}

} // namespace

void cSetV2Command::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    float v[2];
    mParser->EvalVector2(v, a[1], 1);
    SetVectorText<2, 0x2c>(mState, a[0], v, kVector2Format);
}

void cSetV3Command::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    float v[3];
    mParser->EvalVector3(v, a[1], 1);
    SetVectorText<3, 0x41>(mState, a[0], v, kVector3Format);
}

void cSetV4Command::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    float v[4];
    mParser->EvalVector4(v, a[1], 1);
    SetVectorText<4, 0x55>(mState, a[0], v, kVector4Format);
}

void cSetCCommand::Execute(cIArguments *args)
{
    // Four floats like the V4 command, read as a colour.
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    float v[4];
    mParser->EvalColorRGBA(v, a[1]);
    SetVectorText<4, 0x55>(mState, a[0], v, kVector4Format);
}

void cSetFCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    char text[0x20];
    double value = mParser->EvalFloat(a[1]);
    if (!FormatGeneral(value, text, 0x20, 6)) throw cError(kInternalBufferOverflow);
    mState->SetVariable(a[0], text);
}

void cLogCommand::Execute(cIArguments *args)
{
    // The arguments are a log level (one or two before the text): the level name is looked up in
    // the game's table of log levels, which throws for a name it does not know. The result is not used.
    uint32_t count = 0;
    const char *const *a = args->Positional(&count, 1, 3);
    EnumTable &logLevels = ts2_rva_10f9a30;
    if (count == 3) logLevels.Lookup(a[1]);
    else if (count == 2) logLevels.Lookup(a[0]);
    args->CheckSwitchesUsed();
}

void cAssertCommand::Execute(cIArguments *args)
{
    args->CheckSwitchesUsed();
    if (mParser->EvalBool(args->PositionalExactly(2)[0])) return;
    throw cError(kAssertFailed, args->PositionalExactly(2)[1]);
}

// ---- definitions: enddef, create, dumpparserstate (lane HV) --------------------------------------

namespace {

// 0xafc390 (__cdecl: a held reference by value, a format, varargs) as enddef uses it: the reference is the definition
// being recorded (the by-value copy takes a reference, dropped on return). Without one, the message is formatted into
// the game's buffer 0x10f9a48 (2 KB) and a cError of that text is thrown. The message has no conversions and no
// arguments come with it, so the text is the message itself (the original formats it once more as the error's format:
// the same text, as the message has no '%').
void ThrowUnlessRecording(DefinitionRef definition, const char *message)
{
    if (definition) return;
    char (&buffer)[0x800] = ts2_rva_10f9a48;
    snprintf(buffer, sizeof(buffer), "%s", message);
    throw cError("%s", buffer);
}

} // namespace

void cEndDefCommand::Execute(cIArguments *args)
{
    // enddef: the definition being recorded is added to the parser's definitions, at its place in the name order
    // (before any of the same name), and recording stops.
    ThrowUnless(args->Count() == 1, kWrongNumberOfArguments);
    ThrowUnlessRecording(mState->mCurrentDefinition, kNotDefining);
    cMacroDefinition *definition = mState->mCurrentDefinition.Get();
    mState->PopMetaBlock();
    // The body's spare capacity is given back (a copy of exactly its size swapped in).
    std::vector<char> &body = definition->mBody;
    if (body.capacity() > body.size()) std::vector<char>(body).swap(body);
    std::vector<DefinitionRef> &definitions = mState->mDefinitions.mVector;
    const std::string &name = definition->mName;
    DefinitionRef *where = std::lower_bound(definitions.data(), definitions.data() + definitions.size(), name,
                                            [](const DefinitionRef &entry, const std::string &key) { return NameBefore(entry.Name(), key); });
    {
        DefinitionRef held(definition);
        // 0xafd3c0 (ours, gz/MacroDefinition.cpp): std::vector<DefinitionRef>::emplace(where, value).
        DefinitionRef *inserted;
        mState->mDefinitions.Insert(&inserted, where, &held);
    }
    mState->mCurrentDefinition.Reset(nullptr);
    if (mState->mTraceDefinitions) mState->mOutput->SetRZCharStr(kTraceEndDef);
}

void cCreateCommand::Execute(cIArguments *args)
{
    // create name "arguments": runs a definition's lines with its parameters bound to the arguments, in a frame of the
    // parser's definition stack. Errors from the lines come back as one error naming the definition and the line.
    args->CheckSwitchesUsed();
    const char *const *a = args->PositionalExactly(2);
    const char *name = a[0];
    DefinitionRange found = FindDefinitions(mState, a, name);
    ThrowUnless(found.first != found.last, kUnknownDefinition, name);
    if (mState->mTraceInstantiations) {
        cIGZOStream *output = mState->mOutput;
        const char *text0 = a[0], *text1 = a[1];
        output->SetRZCharStr(args->Argument(0));
        output->SetRZCharStr(kSpace);
        output->SetRZCharStr(text0);
        output->SetRZCharStr(kOpenParen);
        output->SetRZCharStr(text1);
        output->SetRZCharStr(kCloseParen);
        output->SetRZCharStr(kNewlineString);
    }
    size_t metaDepth = mState->mMetaBlocks.size();
    int32_t conditionDepth = static_cast<int32_t>(mState->mConditions.size());
    PendingCallVector &frames = mState->mPendingCalls;
    {
        PendingCall frame; // no definition, empty arguments
        frames.push_back(frame);
    }
    frames.back().held = *found.first;
    // ORIGINAL-BUG: the arguments are parsed outside the try below, so a parse error leaves the new frame on the stack
    // (the parser then counts as inside a definition until it is reset); and when a line throws, the handler does not
    // put back the file name and line the definition's lines set. Both as the original (0xaffe10; catch at 0xb00346).
    frames.back().arguments.Parse(a[1], 0, 1);
    cMacroDefinition *definition = found.first->Get();
    int32_t parameters = Parameters(definition)->Count();
    if (parameters != frames.back().arguments.Count()) {
        frames.pop_back();
        throw cError(kWrongNumberOfArguments);
    }
    int32_t lineNumber = 0, relativeLine = 0;
    std::string line;
    try {
        const char *text = definition->mBody.data();
        std::string savedFile(mState->mFileName);
        uint32_t savedLine = mState->mLine;
        if (definition->mFirstLine != 0 && &mState->mFileName != &definition->mFile) mState->mFileName.assign(definition->mFile);
        for (MacroLine *entry = definition->mLines.data(); entry != definition->mLines.data() + definition->mLines.size(); ++entry) {
            lineNumber = entry->number;
            relativeLine = lineNumber - definition->mFirstLine;
            int32_t depth = static_cast<int32_t>(mState->mConditions.size()) - conditionDepth;
            size_t length = std::strlen(text);
            const char *next = text + length;
            // A line runs when the text around it is being run, or when it is a conditional of a nesting level below
            // the one the definition was recorded at (so that the conditionals stay balanced).
            if (mState->mConditions.back().active != 0 || entry->depth < depth) {
                line.assign(text, length);
                mState->ExpandParameters(&line); // 0xb06920 (ours, gz/MacroDefinition.cpp)
                if (mState->mTraceInstantiations) {
                    cIGZOStream *output = mState->mOutput;
                    const char *expanded = line.c_str();
                    output->SetRZCharStr(kIndent);
                    output->SetUint32(static_cast<uint32_t>(relativeLine));
                    output->SetRZCharStr(kPathSeparator);
                    output->SetRZCharStr(expanded);
                    output->SetRZCharStr(kNewlineString);
                }
                if (definition->mFirstLine != 0) mState->mLine = static_cast<uint32_t>(lineNumber);
                mParser->RunLine(line.c_str());
                int32_t set = static_cast<int32_t>(mState->mCommandDepth);
                if (set >= 0) set -= conditionDepth;
                if (entry->depth == MacroLine::kNotRun || set >= 0) entry->depth = set;
            }
            text = next + 1;
        }
        if (&mState->mFileName != &savedFile) mState->mFileName.assign(savedFile);
        mState->mLine = savedLine;
        if (mState->mMetaBlocks.size() != metaDepth) throw cError(kUnbalancedDefinition);
    } catch (cError &error) {
        // (The original also builds a cRZString of the message and searches it for a text, with the result unused.)
        // The definition's place is read while the frame still holds it (the original reads it after the pop, when the
        // frame's reference may have been the last one).
        const int32_t firstLine = definition->mFirstLine;
        const std::string file = definition->mFile;
        if (!frames.empty()) frames.pop_back();
        const char *message = error.GetText();
        if (firstLine == 0) throw cError(kDefinitionError, message, a[0], relativeLine);
        throw cError(kDefinitionFileError, file.c_str(), lineNumber, message, a[0], relativeLine);
    }
    if (!frames.empty()) frames.pop_back();
}

void cDumpParserStateCommand::Execute(cIArguments *args)
{
    // dumpparserstate [-variables] [-definitions] [-scope]: writes the parser state to the output.
    if (args->TakeSwitch(kVariablesSwitch)) {
        // Every variable as 'path:name' = 'value', namespace by namespace, depth first from the global one (the
        // namespaces still to visit are a stack: the last child found is visited first). The global namespace's path
        // is empty; a child's is its parent's, ':' and its name.
        struct Pending {
            std::string path;
            ParserNamespace *scope;
        };
        std::vector<Pending> pending(1);
        pending.back().scope = &mState->mGlobalNamespace;
        while (!pending.empty()) {
            std::string path(pending.back().path);
            ParserNamespace *scope = pending.back().scope;
            pending.pop_back();
            VariableNode *variables = scope->mVariables.head;
            for (VariableNode *node = variables->next; node != variables; node = node->next) {
                std::string value(node->value);
                std::string name(node->key, node->keyLength);
                cIGZOStream *output = mState->mOutput;
                output->SetRZCharStr(kQuote);
                output->SetRZCharStr(path.c_str());
                output->SetRZCharStr(kPathSeparator);
                output->SetRZCharStr(name.c_str());
                output->SetRZCharStr(kQuoteEqualsQuote);
                output->SetRZCharStr(value.c_str());
                output->SetRZCharStr(kQuote);
                output->SetRZCharStr(kNewlineString);
            }
            CommandNode *children = scope->mCommands.head;
            for (CommandNode *node = children->next; node != children; node = node->next) {
                std::string name(node->key, node->keyLength);
                pending.push_back({path + kPathSeparator + name, static_cast<ParserNamespace *>(node->value)});
            }
        }
    }
    if (args->TakeSwitch(kDefinitionsOption)) {
        // Every definition as its name, a separator, then its parameters each after a space, and an end of line.
        const std::vector<DefinitionRef> &definitions = mState->mDefinitions.mVector;
        for (size_t i = 0; i < definitions.size(); ++i) {
            cMacroDefinition *definition = definitions[i].Get();
            mState->mOutput->SetRZCharStr(definition->mName.c_str());
            mState->mOutput->SetRZCharStr(kOpenParen);
            int32_t count = Parameters(definition)->Count();
            for (int32_t p = 0; p < count; ++p) {
                cIGZOStream *output = mState->mOutput;
                output->SetRZCharStr(kSpace);
                output->SetRZCharStr(Parameters(definition)->Argument(static_cast<uint32_t>(p)));
            }
            mState->mOutput->SetRZCharStr(kCloseParenNewline);
        }
    }
    if (args->TakeSwitch(kScopeOption)) {
        // The current namespace's path, quoted.
        const char *text = mState->mNamespacePath.c_str();
        cIGZOStream *output = mState->mOutput;
        output->SetRZCharStr(kQuote);
        output->SetRZCharStr(text);
        output->SetRZCharStr(kQuoteNewline);
    }
    args->CheckSwitchesUsed();
}

} // namespace nGZCommandParser
