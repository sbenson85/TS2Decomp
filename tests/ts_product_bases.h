#pragma once
// Shared by tests/ts_product_bases.cpp and tests/ts_product_bases_parser.cpp: the routes both files run each script on,
// readable dumps of products and parsers, and a product that logs every call it gets.
//
// Routes. The same calls go through an object's own tables on
//   Original  the image's object: its constructor, its tables, its bodies;
//   Ours      our object: our constructor and our tables;
//   Hooked    the image's object (built before any patch, so it carries the image's tables) with our hooks installed over
//             the image: the image's slots and thunks lead to our adapters, as they do for the game's derived classes.
// The files add a fourth: one of the game's own derived classes, with and without the hooks.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "hook/hooks.h"
#include "ts/cTSProduct.h"
#include "ts/cTSProductParser.h"
#include "ts_string_fake.h"
#include "vt_pairs.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <random>
#include <string>
#include <vector>

namespace prodfx {

using Log = std::vector<std::string>;
using Rng = std::mt19937;

inline std::string Format(const char *format, ...)
{
    char text[1024];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    return text;
}
inline std::string Quoted(const char *text) { return text ? "\"" + std::string(text) + "\"" : std::string("null"); }

// Fails the test at the first line two logs differ in.
inline bool CompareLogs(difftest::Context &ctx, const char *what, unsigned seed, const Log &expected, const Log &actual)
{
    ++ctx.cases;
    const size_t n = expected.size() < actual.size() ? expected.size() : actual.size();
    for (size_t i = 0; i < n; ++i) {
        if (expected[i] == actual[i]) continue;
        ctx.Fail("%s, seed %u, line %zu: original [%.180s], ours [%.180s]", what, seed, i, expected[i].c_str(), actual[i].c_str());
        return false;
    }
    if (expected.size() != actual.size()) {
        ctx.Fail("%s, seed %u: %zu lines from the original, %zu from ours", what, seed, expected.size(), actual.size());
        return false;
    }
    return true;
}

// Every hook of this group installed over the image for the life of the object.
class HookedImage {
public:
    HookedImage()
    {
        for (const HookSpec *hook : RegisteredHooks()) {
            const char *const name = hook->name;
            if (std::strncmp(name, "cTSProduct_", 11) == 0 || std::strncmp(name, "cTSProduct32BitGUID", 19) == 0 ||
                std::strncmp(name, "cITSProduct32BitGUID_", 21) == 0 || std::strncmp(name, "cTSProductParser_", 17) == 0) {
                mPatches.emplace_back(hook->rva, hook->replacement);
            }
        }
    }
    size_t Count() const { return mPatches.size(); }

private:
    std::deque<shape::CodePatch> mPatches;
};
constexpr size_t kGroupHooks = 62;

// The table an object starts with, and the code in one of its slots.
inline void *const *TableOf(const void *object)
{
    void *const *table;
    std::memcpy(&table, object, sizeof(table));
    return table;
}
template <class Fn> Fn SlotOf(const void *object, unsigned slot) { return reinterpret_cast<Fn>(TableOf(object)[slot]); }

using Deleting = void *(__thiscall *)(void *object, uint32_t flags); // every class here has it in its primary slot 0
using Constructor = void *(__thiscall *)(void *memory, uint32_t mostDerived);
using Destructor = void(__thiscall *)(void *object);

// ---- the fake string tables ----

// The answers of the string tables: entries that are multiples of five are missing, those one above are empty.
inline bool AnswerString(const tsfake::Ask &ask, std::string &text)
{
    if (ask.instance % 5 == 0) return false;
    if (ask.instance % 5 != 1) text = Format("tip %x of %x in %x, type %x", ask.instance, ask.keyWord3, ask.group, ask.type);
    return true;
}
inline void LogAsks(Log &log)
{
    for (const tsfake::Ask &ask : tsfake::gAsks) {
        log.push_back(Format("asked for %x %x %x %x as %x flags %x %x", ask.type, ask.group, ask.instance, ask.keyWord3,
                             ask.interfaceId, ask.loadFlags, ask.reserved));
    }
    tsfake::gAsks.clear();
}

// ---- dumps ----

struct FaceTable {
    uint32_t rva;
    bool ownsVbptr; // the face's class has a virtual base table pointer of its own after its table
};

// The virtual base table a vbptr at `offset` leads to.
inline const int32_t *OffsetsAt(const uint8_t *object, size_t offset)
{
    const int32_t *offsets;
    std::memcpy(&offsets, object + offset, sizeof(offsets));
    return offsets;
}

// The primary table, then per virtual base: where the object's virtual base table puts it, its table, the vtordisp word
// before it and its own virtual base offsets.
inline void DumpTables(Log &log, const uint8_t *object, vtpair::Side side, size_t vbptrOffset, uint32_t primary,
                       std::initializer_list<FaceTable> faces)
{
    log.push_back(Format("table %d", vtpair::IsTableOf(vtpair::WordAt(object), side, primary)));
    const int32_t *const offsets = OffsetsAt(object, vbptrOffset);
    log.push_back(Format("own offset %d", offsets[0]));
    int i = 0;
    for (const FaceTable &face : faces) {
        const size_t at = vbptrOffset + offsets[++i];
        log.push_back(Format("face %d at %zx: table %d, vtordisp %x", i, at,
                             vtpair::IsTableOf(vtpair::WordAt(object, at), side, face.rva), vtpair::WordAt(object, at - 4)));
        if (face.ownsVbptr) {
            const int32_t *const own = OffsetsAt(object, at + 4);
            log.push_back(Format("  own offsets %d %d", own[0], own[1]));
        }
    }
}

// The members of a cTSProduct as bytes in memory, whichever side built it.
struct ProductView {
    uint32_t table, vbptr, refCount;
    cRZString keyText, name, description, buildTip, fileName;
    uint32_t price;
    uint32_t scoreScale, scoreBase; // the floats' bits
    uint8_t visible, pad[3];
    cRZString subsort;
    std::map<uint32_t, cTSProduct::ResourceId> thumbnails;
    std::map<uint32_t, cTSProduct::CatalogText> texts;
    std::map<uint32_t, cRZString> tips;
    uint8_t deprecated, substitute, sortsFirst, pad2;
    uint32_t sortValue;
};
struct GuidView {
    ProductView product;
    uint32_t guid, defaultGuid;
    uint8_t hasDefaultGuid;
};
static_assert(offsetof(GuidView, guid) == 0xfc);
static_assert(offsetof(ProductView, subsort) == 0xbc && offsetof(ProductView, sortValue) == 0xf8);

inline std::string TextOf(const cRZString &text) { return Format("%u:", text.mRefCount) + Quoted(text.mString.c_str()); }

inline void DumpProductMembers(Log &log, const void *object)
{
    const ProductView &p = *static_cast<const ProductView *>(object);
    log.push_back(Format("refs %u price %u score %x %x flags %u %u %u %u sort %x", p.refCount, p.price, p.scoreScale, p.scoreBase,
                         p.visible, p.deprecated, p.substitute, p.sortsFirst, p.sortValue));
    for (const cRZString *text : {&p.keyText, &p.name, &p.description, &p.buildTip, &p.fileName, &p.subsort}) {
        log.push_back(TextOf(*text));
    }
    for (const auto &[variant, id] : p.thumbnails) log.push_back(Format("thumbnail %x: %x %x", variant, id.mGroup, id.mInstance));
    for (const auto &[variant, text] : p.texts) {
        log.push_back(Format("text %x: %u ", variant, text.mPrice) + TextOf(text.mName) + TextOf(text.mDescription));
    }
    for (const auto &[variant, tip] : p.tips) log.push_back(Format("tip %x: ", variant) + TextOf(tip));
}

inline void DumpGuidMembers(Log &log, const void *object)
{
    const GuidView &p = *static_cast<const GuidView *>(object);
    log.push_back(Format("guid %x default %x has %u", p.guid, p.defaultGuid, p.hasDefaultGuid));
}

inline void DumpProductTables(Log &log, const void *object, vtpair::Side side)
{
    DumpTables(log, static_cast<const uint8_t *>(object), side, 4, cTSProduct::kPrimaryVTable,
               {{cTSProduct::kRootVTable, false}, {cTSProduct::kProductVTable, true}});
}
inline void DumpGuidTables(Log &log, const void *object, vtpair::Side side)
{
    DumpTables(log, static_cast<const uint8_t *>(object), side, 4, cTSProduct32BitGUID::kPrimaryVTable,
               {{cTSProduct32BitGUID::kRootVTable, false},
                {cTSProduct32BitGUID::kProductVTable, true},
                {cTSProduct32BitGUID::kGuidVTable, true}});
}

// ---- a product that logs every call ----

inline Log gCalls;

// Runs the real bodies (ours, on both sides) after logging: what a function under test does to a product or reads from it
// shows as the same lines in the same order. It has a member of its own, so its virtual bases are not where a whole
// cTSProduct32BitGUID has them.
class LoggingProduct : public cTSProduct32BitGUID {
    using Base = cTSProduct32BitGUID;

public:
    explicit LoggingProduct(uint32_t tag) : mTag(tag) {}
    ~LoggingProduct() override { Note("destroyed"); }

    bool mAnswersProduct = true;    // to QueryInterface for cITSProduct

    void Note(const std::string &call) const { gCalls.push_back(Format("%u.", mTag) + call); }
    uint32_t Tag() const { return mTag; }

    void SetVariantBuildTipText(uint32_t v, const char *t) override { Note(Format("SetVariantBuildTipText %x ", v) + Quoted(t)); Base::SetVariantBuildTipText(v, t); }
    void SetBuildTipText(const char *t) override { Note("SetBuildTipText " + Quoted(t)); Base::SetBuildTipText(t); }
    void CopyTo(cTSProduct *target) override { Note("CopyTo"); Base::CopyTo(target); }
    void CopyTo(cTSProduct32BitGUID *target) override { Note("CopyTo (guid)"); Base::CopyTo(target); }
    void SetKeyText(const char *t) override { Note("SetKeyText " + Quoted(t)); Base::SetKeyText(t); }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Note(Format("QueryInterface %x, out %s", iid, out && !*out ? "clear" : "not clear"));
        if (iid == cITSProduct::kIid && !mAnswersProduct) return false;
        return Base::QueryInterface(iid, out);
    }
    uint32_t AddRef() override { const uint32_t n = Base::AddRef(); Note(Format("AddRef %u", n)); return n; }
    uint32_t Release() override { Note("Release"); return Base::Release(); }

    void SetCatalogText(const char *n, const char *d, uint32_t p) override { Note("SetCatalogText " + Quoted(n) + Quoted(d) + Format(" %x", p)); Base::SetCatalogText(n, d, p); }
    void SetVisibleInCatalog(bool v) override { Note(Format("SetVisibleInCatalog %d", v)); Base::SetVisibleInCatalog(v); }
    void SetSubsort(const char *t) override { Note("SetSubsort " + Quoted(t)); Base::SetSubsort(t); }
    void SetThumbnailResource(uint32_t v, uint32_t g, uint32_t i) override { Note(Format("SetThumbnailResource %x %x %x", v, g, i)); Base::SetThumbnailResource(v, g, i); }
    void SetVariantCatalogText(uint32_t v, const char *n, const char *d, uint32_t p) override { Note(Format("SetVariantCatalogText %x %x ", v, p) + Quoted(n) + Quoted(d)); Base::SetVariantCatalogText(v, n, d, p); }
    void SetDeprecated(bool v) override { Note(Format("SetDeprecated %d", v)); Base::SetDeprecated(v); }
    void SetSubstitute(bool v) override { Note(Format("SetSubstitute %d", v)); Base::SetSubstitute(v); }
    void SetSortsFirst(bool v) override { Note(Format("SetSortsFirst %d", v)); Base::SetSortsFirst(v); }
    void SetVariantBuildTip(uint32_t v, uint32_t t) override { Note(Format("SetVariantBuildTip %x %x", v, t)); Base::SetVariantBuildTip(v, t); }
    void SetBuildTip(uint32_t t) override { Note(Format("SetBuildTip %x", t)); Base::SetBuildTip(t); }
    void SetBuildTipFromTable(uint32_t t, uint32_t e) override { Note(Format("SetBuildTipFromTable %x %x", t, e)); Base::SetBuildTipFromTable(t, e); }
    void SetScoreScale(float v) override { Note(Format("SetScoreScale %a", v)); Base::SetScoreScale(v); }
    void SetScoreBase(float v) override { Note(Format("SetScoreBase %a", v)); Base::SetScoreBase(v); }
    void AppendBuildTipsToDescriptions() override { Note("AppendBuildTipsToDescriptions"); Base::AppendBuildTipsToDescriptions(); }
    void SetFileName(const char *t) override { Note("SetFileName " + Quoted(t)); Base::SetFileName(t); }
    void SetSortValue(uint32_t v) override { Note(Format("SetSortValue %x", v)); Base::SetSortValue(v); }
    void SetPrice(uint32_t v) override { Note(Format("SetPrice %x", v)); Base::SetPrice(v); }
    const char *GetKeyText() override { Note("GetKeyText"); return Base::GetKeyText(); }
    const char *GetNameText() override { Note("GetNameText"); return Base::GetNameText(); }
    const char *GetDescription() override { Note("GetDescription"); return Base::GetDescription(); }
    uint32_t GetPrice() override { Note("GetPrice"); return Base::GetPrice(); }
    float GetScoreScale() override { Note("GetScoreScale"); return Base::GetScoreScale(); }
    float GetScoreBase() override { Note("GetScoreBase"); return Base::GetScoreBase(); }
    bool IsVisibleInCatalog() override { Note("IsVisibleInCatalog"); return Base::IsVisibleInCatalog(); }
    const char *GetSubsort() override { Note("GetSubsort"); return Base::GetSubsort(); }
    bool GetThumbnailResource(uint32_t v, uint32_t *g, uint32_t *i) override { Note("GetThumbnailResource"); return Base::GetThumbnailResource(v, g, i); }
    bool GetVariantCatalogText(uint32_t v, const char **n, const char **d, uint32_t *p) override { Note("GetVariantCatalogText"); return Base::GetVariantCatalogText(v, n, d, p); }
    bool IsDeprecated() override { Note("IsDeprecated"); return Base::IsDeprecated(); }
    bool IsSubstitute() override { Note("IsSubstitute"); return Base::IsSubstitute(); }
    bool SortsFirst() override { Note("SortsFirst"); return Base::SortsFirst(); }
    const char *GetVariantBuildTip(uint32_t v) override { Note("GetVariantBuildTip"); return Base::GetVariantBuildTip(v); }
    const char *GetBuildTip() override { Note("GetBuildTip"); return Base::GetBuildTip(); }
    bool BuildTipExists(uint32_t t) override { Note("BuildTipExists"); return Base::BuildTipExists(t); }
    const char *GetFileName() override { Note("GetFileName"); return Base::GetFileName(); }
    bool GetSortValue(uint32_t *v) override { Note("GetSortValue"); return Base::GetSortValue(v); }

    void SetGuid(uint32_t v) override { Note(Format("SetGuid %x", v)); Base::SetGuid(v); }
    void SetDefaultGuid(uint32_t v) override { Note(Format("SetDefaultGuid %x", v)); Base::SetDefaultGuid(v); }
    uint32_t GetGuid() override { Note("GetGuid"); return Base::GetGuid(); }
    uint32_t GetDefaultGuid() override { Note("GetDefaultGuid"); return Base::GetDefaultGuid(); }
    bool HasDefaultGuid() override { Note("HasDefaultGuid"); return Base::HasDefaultGuid(); }

private:
    uint32_t mTag;
};

// ---- random calls on a product, through its tables ----

inline std::string RandomText(Rng &rng)
{
    static const char kLetters[] = "abc XYZ019%_\xc3\xa9";
    std::string text(rng() % 4 == 0 ? 0 : rng() % 45, ' ');
    for (char &c : text) c = kLetters[rng() % (sizeof(kLetters) - 1)];
    return text;
}
inline uint32_t RandomWord(Rng &rng)
{
    static const uint32_t kEdges[] = {0, 1, 0x7fffffff, 0x80000000, 0xfffffffe, 0xffffffff};
    const uint32_t which = rng() % 12;
    return which < 6 ? kEdges[which] : rng();
}
inline float RandomFloat(Rng &rng)
{
    static const float kValues[] = {0.0f, -0.0f, 1.0f, -2.5f, 1e30f, 0.1f};
    return kValues[rng() % 6];
}

constexpr unsigned kProductCalls = 41, kGuidCalls = 5;

// Call number `call` with arguments from `rng`; what it returned and wrote goes to the log.
inline void CallProduct(Log &log, cTSProduct *p, unsigned call, Rng &rng)
{
    const std::string a = RandomText(rng), b = RandomText(rng);
    const uint32_t variant = rng() % 4 == 0 ? RandomWord(rng) : rng() % 4;
    const uint32_t x = RandomWord(rng), y = RandomWord(rng);
    const bool flag = rng() % 2 != 0;
    const bool nullFirst = rng() % 4 == 0, nullSecond = rng() % 4 == 0, nullThird = rng() % 4 == 0;
    std::string line = Format("call %u: ", call);
    switch (call) {
    case 0: p->SetCatalogText(a.c_str(), b.c_str(), x); break;
    case 1: p->SetVisibleInCatalog(flag); break;
    case 2: p->SetSubsort(a.c_str()); break;
    case 3: p->SetThumbnailResource(variant, x, y); break;
    case 4: p->SetVariantCatalogText(variant, a.c_str(), b.c_str(), x); break;
    case 5: p->SetDeprecated(flag); break;
    case 6: p->SetSubstitute(flag); break;
    case 7: p->SetSortsFirst(flag); break;
    case 8: p->SetVariantBuildTip(variant, x); break;
    case 9: p->SetBuildTip(x); break;
    case 10: p->SetBuildTipFromTable(x, y); break;
    case 11: p->SetScoreScale(RandomFloat(rng)); break;
    case 12: p->SetScoreBase(RandomFloat(rng)); break;
    case 13: p->AppendBuildTipsToDescriptions(); break;
    case 14: p->SetFileName(a.c_str()); break;
    case 15: p->SetSortValue(x); break;
    case 16: p->SetPrice(x); break;
    case 17: line += Quoted(p->GetKeyText()); break;
    case 18: line += Quoted(p->GetNameText()); break;
    case 19: line += Quoted(p->GetDescription()); break;
    case 20: line += Format("%x", p->GetPrice()); break;
    case 21: line += Format("%a", p->GetScoreScale()); break;
    case 22: line += Format("%a", p->GetScoreBase()); break;
    case 23: line += Format("%d", p->IsVisibleInCatalog()); break;
    case 24: line += Quoted(p->GetSubsort()); break;
    case 25: {
        uint32_t group = 0x11, instance = 0x22;
        const bool found = p->GetThumbnailResource(variant, nullFirst ? nullptr : &group, nullSecond ? nullptr : &instance);
        line += Format("%d %x %x", found, group, instance);
        break;
    }
    case 26: {
        const char *name = "untouched", *description = "untouched";
        uint32_t price = 0x33;
        const bool found = p->GetVariantCatalogText(variant, nullFirst ? nullptr : &name, nullSecond ? nullptr : &description,
                                                    nullThird ? nullptr : &price);
        line += Format("%d %x ", found, price) + Quoted(name) + Quoted(description);
        break;
    }
    case 27: line += Format("%d", p->IsDeprecated()); break;
    case 28: line += Format("%d", p->IsSubstitute()); break;
    case 29: line += Format("%d", p->SortsFirst()); break;
    case 30: line += Quoted(p->GetVariantBuildTip(variant)); break;
    case 31: line += Quoted(p->GetBuildTip()); break;
    case 32: line += Format("%d", p->BuildTipExists(x)); break;
    case 33: line += Quoted(p->GetFileName()); break;
    case 34: {
        uint32_t value = 0x44;
        const bool has = p->GetSortValue(&value);
        line += Format("%d %x", has, value);
        break;
    }
    case 35: p->SetVariantBuildTipText(variant, a.c_str()); break;
    case 36: p->SetBuildTipText(a.c_str()); break;
    case 37: p->SetKeyText(a.c_str()); break;
    case 38: {
        static const uint32_t kIids[] = {1, cITSProduct::kIid, cITSProduct32BitGUID::kIid, 0, 2, 0x5adba5e2, 0x5adba5e4};
        const uint32_t iid = kIids[rng() % 7];
        void *const untouched = p;
        void *out = untouched;
        const bool answered = p->QueryInterface(iid, nullFirst ? nullptr : &out);
        // The face as its distance from the object.
        line += Format("%x: %d at %x", iid, answered,
                       static_cast<unsigned>(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(p)));
        if (answered) line += Format(", then %u", p->Release());
        break;
    }
    case 39: line += Format("%u", p->AddRef()); break;
    case 40: // never the last reference: the scripts keep one
        if (p->AddRef() > 2) line += Format("%u ", p->Release());
        line += Format("%u", p->Release());
        break;
    default: break;
    }
    log.push_back(line);
}

inline void CallGuid(Log &log, cITSProduct32BitGUID *p, unsigned call, Rng &rng)
{
    const uint32_t x = RandomWord(rng);
    std::string line = Format("guid call %u: ", call);
    switch (call) {
    case 0: p->SetGuid(x); break;
    case 1: p->SetDefaultGuid(x); break;
    case 2: line += Format("%x", p->GetGuid()); break;
    case 3: line += Format("%x", p->GetDefaultGuid()); break;
    case 4: line += Format("%d", p->HasDefaultGuid()); break;
    default: break;
    }
    log.push_back(line);
}

} // namespace prodfx
