#pragma once
// Vtable pairs: classes whose objects store our compiler's vtable where the original stores the game's.
//
// A class that owns its vtable (cRZString: its constructors store the compiler's table in every build) leaves a different word
// at its vtable offset than the original does, while every slot behind both tables runs the same code (the game's table
// runs our hooked members). The differential compare helpers therefore treat the two words as one: a word equal to our
// table ON OUR SIDE compares equal to the game's table ON THE ORIGINAL SIDE. Only that word is normalised. A word that
// is neither table still differs, our table on the original side still differs, and so does the game's table where our
// side's word is a third value.
//
// The pairs are registered in one place, tests/vt_pairs.cpp (kPairs). docs/lane/test/shape-classes.md, "Vtable pairs".
//
// Use in a compare helper (the first argument is always the original side's, the second ours):
//   vtpair::Same(orig, ours)                      one word
//   vtpair::SameWords(origVec, oursVec)           two word vectors (sizes included)
//   vtpair::FirstDiff(origVec, oursVec)           the index of the first word that differs (min size when none does)
//   vtpair::FirstDiffBytes(orig, ours, n)         byte blobs: the offset of the first byte that differs, outside a
//                                                 pair word at a 4-aligned offset from the start of the blob (n if none)
//   vtpair::IsTableOf(word, side, gameRva)        an explicit check: is `word` the table of that class on that side
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace vtpair {

enum class Side { Original, Ours };

struct Pair {
    const char *name;
    uint32_t gameRva;   // the game's table (an RVA in the image)
    uint32_t ours;      // our table's address (this build)
    uint32_t game;      // GameAddress(gameRva) (the mapped image)
};

// Registration entry for REGISTER_VT_PAIRS(kMyPairs) in any tests/*.cpp (avoids editing the shared tests/vt_pairs.cpp).
struct Entry {
    const char *name;
    uint32_t gameRva;
    const void *(*ours)();
};

void RegisterPairs(const Entry *entries, size_t count);

struct Registrar {
    Registrar(const Entry *entries, size_t count) { RegisterPairs(entries, count); }
};

#define VT_PAIR_CAT_INNER(a, b) a##b
#define VT_PAIR_CAT(a, b) VT_PAIR_CAT_INNER(a, b)
#define REGISTER_VT_PAIRS(arr)                                                                                         \
    static const ::vtpair::Registrar VT_PAIR_CAT(sVtPairReg_, __LINE__)(                                               \
        (arr), sizeof(arr) / sizeof((arr)[0]))

// The registered pairs (tests/vt_pairs.cpp plus any REGISTER_VT_PAIRS tables), resolved on first use.
const Pair *Pairs(size_t &count);

// The game's word for `ours` when `ours` is a registered table of ours, otherwise `ours` as it is.
uint32_t ToGame(uint32_t ours);
inline const void *ToGamePtr(const void *ours)
{
    return reinterpret_cast<const void *>(uintptr_t(ToGame(uint32_t(reinterpret_cast<uintptr_t>(ours)))));
}

// Whether the original side's word `orig` and our side's word `ours` are the same.
inline bool Same(uint32_t orig, uint32_t ours) { return orig == ours || ToGame(ours) == orig; }
inline bool Same(const void *orig, const void *ours)
{
    return Same(uint32_t(reinterpret_cast<uintptr_t>(orig)), uint32_t(reinterpret_cast<uintptr_t>(ours)));
}

// Whether `word`, read from `side`, is the table of the registered class whose game table is `gameRva` (0 when it is
// not registered: the check fails, never passes, so a typo shows).
bool IsTableOf(uint32_t word, Side side, uint32_t gameRva);
inline bool IsTableOf(const void *word, Side side, uint32_t gameRva)
{
    return IsTableOf(uint32_t(reinterpret_cast<uintptr_t>(word)), side, gameRva);
}

// Whether `word` is that class's table on EITHER side (the game's or ours). For capture code shared by both sides that
// is not told which side it reads, and for objects the test itself built: a narrowing of "is the game's table" (our
// table read from the original side would pass too; the original never stores it). Prefer IsTableOf where the side is
// known. A word that is neither table, or an unregistered RVA, is false.
bool IsTable(uint32_t word, uint32_t gameRva);
inline bool IsTable(const void *word, uint32_t gameRva) { return IsTable(uint32_t(reinterpret_cast<uintptr_t>(word)), gameRva); }

// A game table may be paired with more than one of ours (a render state and a subclass that the original builds with
// the state's table): IsTableOf and MirrorSlots take every one of them, OurTable the first listed (the base class's).
//
// Our table of the registered class whose game table is `gameRva` (nullptr when it is not registered). For a test that
// patches a slot of the game's table with a stand-in: it patches the same slot here too, so both sides' objects reach the
// stand-in (the original's objects through the game's table, ours through this one).
void **OurTable(uint32_t gameRva);

// For a test that has just patched slots of the game's table `image` (stand-ins it restores itself): our table's same
// slots set to what the game's holds there now, so our objects reach the same stand-ins; our words are restored when this
// goes. Only the listed slots are copied (the rest of ours keep running our members).
class MirrorSlots {
public:
    MirrorSlots(uint32_t gameRva, void *const *image, std::initializer_list<unsigned> slots = {});
    ~MirrorSlots();
    void Mirror(unsigned slot); // one more slot (a list the test builds at run time)
    MirrorSlots(const MirrorSlots &) = delete;
    MirrorSlots &operator=(const MirrorSlots &) = delete;

private:
    void *const *mImage;
    uint32_t mGameRva;
    void **mWords[96]; // the words patched, in our tables
    void *mSaved[96];
    unsigned mCount = 0;
};

// The word an object holds at `offset` (its vtable word by default), as a 32-bit value.
inline uint32_t WordAt(const void *object, size_t offset = 0)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const unsigned char *>(object) + offset, 4);
    return w;
}

// A 64-bit element (a blob of uint64_t): the same when equal, or when the high halves are equal and the low halves are a
// pair.
inline bool Same(uint64_t orig, uint64_t ours)
{
    return orig == ours || (orig >> 32 == ours >> 32 && Same(uint32_t(orig), uint32_t(ours)));
}

template <class T> bool SameElement(T orig, T ours)
{
    static_assert(sizeof(T) == 4 || sizeof(T) == 8, "vtpair compares words");
    if constexpr (sizeof(T) == 4) return Same(uint32_t(orig), uint32_t(ours));
    else return Same(uint64_t(orig), uint64_t(ours));
}

// Whether two runs of words (4- or 8-byte elements) are the same, a word at a time.
template <class V> bool SameWords(const V &orig, const V &ours)
{
    if (orig.size() != ours.size()) return false;
    for (size_t i = 0; i < orig.size(); ++i)
        if (!SameElement(orig[i], ours[i])) return false;
    return true;
}
template <class V> size_t FirstDiff(const V &orig, const V &ours)
{
    size_t i = 0;
    while (i < orig.size() && i < ours.size() && SameElement(orig[i], ours[i])) ++i;
    return i;
}

// Byte blobs (an object copied from its start): the first byte that differs, where a 4-aligned word that is a pair on
// both sides counts as the same; `n` when nothing differs.
inline size_t FirstDiffBytes(const void *orig, const void *ours, size_t n)
{
    const auto *a = static_cast<const unsigned char *>(orig);
    const auto *b = static_cast<const unsigned char *>(ours);
    for (size_t i = 0; i < n; ++i) {
        if (a[i] == b[i]) continue;
        const size_t w = i & ~size_t(3);
        if (w + 4 <= n) {
            uint32_t x, y;
            std::memcpy(&x, a + w, 4);
            std::memcpy(&y, b + w, 4);
            if (Same(x, y)) {
                i = w + 3;
                continue;
            }
        }
        return i;
    }
    return n;
}
inline bool SameBytes(const void *orig, const void *ours, size_t n) { return FirstDiffBytes(orig, ours, n) == n; }
// Two recorded byte containers (std::vector<uint8_t>, std::array...): sizes, then SameBytes.
template <typename Bytes> bool SameByteVectors(const Bytes &orig, const Bytes &ours)
{
    return orig.size() == ours.size() && SameBytes(orig.data(), ours.data(), orig.size());
}

// A copy of an object's bytes that a test records on both sides (and compares or prints later): every 4-aligned word
// that is a registered table of ours becomes the game's table it stands for. Side-agnostic, like ToGame: a narrowing
// of the recorded bytes (our table on the original side would be rewritten too; the original never stores it).
inline void ToGameWords(void *copy, size_t n)
{
    auto *b = static_cast<unsigned char *>(copy);
    for (size_t w = 0; w + 4 <= n; w += 4) {
        uint32_t x;
        std::memcpy(&x, b + w, 4);
        x = ToGame(x);
        std::memcpy(b + w, &x, 4);
    }
}

} // namespace vtpair
