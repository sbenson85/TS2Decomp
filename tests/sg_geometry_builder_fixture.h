#pragma once
// The fixture the whole-class geometry builder tests share (moved here from tests/sg_optimized_geometry_builder.cpp by
// lane 261127p when tests/sg_alpha_sort_builder.cpp needed the same pieces): a persist tape writer and reader, the
// world (listeners, the event manager, the type-name fakes), containers (ours on both sides) with synthetic geometry and
// a dump of them, and one builder of the side being run as its three faces. Each test file keeps its own builders'
// kinds and anything only it uses.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/cRZString.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cGeometryDataContainerClass.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace sgbfx {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;

using FactoryFn = cIGZUnknown *(__cdecl *)();

constexpr uint32_t kContainerTag = 0x6c000000;
constexpr uint32_t kBuilderTag = 0x6e000000;
constexpr uint32_t kFace = 0x2c; // the container's face in its object

inline difftest::Context *gCtx;
inline bool gOriginal;

inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline std::string TextOf(const void *str)
{
    return str ? reinterpret_cast<const cRZString *>(str)->ToChar() : std::string("<null>");
}

// ---- the containers ----
inline std::vector<cIGeometryDataContainer *> gBoxes;

// A new container (ours on both sides), as its face, counted once (the test's reference).
inline cIGeometryDataContainer *NewBox()
{
    cISGResource *r = cGeometryDataContainer::Create();
    void *out = nullptr;
    r->QueryInterface(cIGeometryDataContainer::kIid, &out);
    auto *face = static_cast<cIGeometryDataContainer *>(out);
    difftest::NotCounted quiet;
    drawfx::AddRange(reinterpret_cast<uint8_t *>(face) - kFace, cGeometryDataContainer::kSize,
                     kContainerTag | uint32_t(gBoxes.size()) << 12);
    gBoxes.push_back(face);
    return face;
}

// ---- a tape writer and reader ----
struct Token {
    char kind; // 'w' a word, 't' a text, 'i' a type-info record
    std::vector<uint32_t> words;
    std::string text;
};
inline std::vector<Token> gTape;

inline void Put(const char *kind, Token t)
{
    drawfx::Call c;
    c.note = kind;
    c.words = t.words;
    c.text = t.text;
    drawfx::gLog.push_back(std::move(c));
    difftest::NotCounted quiet;
    gTape.push_back(std::move(t));
}

#define SGBFX_BAD(n) \
    virtual uint32_t Bad##n() { drawfx::Note("bad slot " #n, n); return 0; }

struct TapeWriter {
    SGBFX_BAD(0) SGBFX_BAD(1) SGBFX_BAD(2) SGBFX_BAD(3)
    virtual uint32_t SetUint8(uint32_t v) { Put("w SetUint8", {'w', {v & 0xff}, {}}); return 1; } // 4
    SGBFX_BAD(5) SGBFX_BAD(6)
    // 7: the whole argument word noted (the caller's extension of the mode's low half shows).
    virtual uint32_t SetSint16(uint32_t v) { Put("w SetSint16", {'w', {v}, {}}); return 1; }
    SGBFX_BAD(8)
    virtual uint32_t SetSint32(uint32_t v) { Put("w SetSint32", {'w', {v}, {}}); return 1; } // 9
    virtual uint32_t SetUint32(uint32_t v) { Put("w SetUint32", {'w', {v}, {}}); return 1; } // 10
    SGBFX_BAD(11) SGBFX_BAD(12) SGBFX_BAD(13) SGBFX_BAD(14) SGBFX_BAD(15) SGBFX_BAD(16) SGBFX_BAD(17) SGBFX_BAD(18)
    SGBFX_BAD(19) SGBFX_BAD(20) SGBFX_BAD(21) SGBFX_BAD(22)
    virtual uint32_t WriteRZCharStr(const char *text) // 23
    {
        Put("w WriteRZCharStr", {'t', {}, text ? text : "<null>"});
        return 1;
    }
    SGBFX_BAD(24) SGBFX_BAD(25) SGBFX_BAD(26) SGBFX_BAD(27)
    virtual uint32_t WriteTypeInfo(const cPersistTypeInfo *info) // 28
    {
        Put("w WriteTypeInfo", {'i', {info->mTypeId, info->mVersion}, TextOf(info->mName)});
        return 1;
    }
};
inline TapeWriter gWriter;

// The reader answers from gTape in order, one token a call whatever its kind. ReadTypeInfo answers a name fake,
// counted (each noted at the end).
inline Fake gNames[4];
inline unsigned gNameAt;
struct TapeReader {
    size_t next = 0;
    const Token *Take(const char *kind)
    {
        drawfx::Note(kind, uint32_t(next));
        return next < gTape.size() ? &gTape[next++] : nullptr;
    }
    static uint32_t WordOf(const Token *t) { return t && !t->words.empty() ? t->words[0] : 0; }
    SGBFX_BAD(0) SGBFX_BAD(1) SGBFX_BAD(2) SGBFX_BAD(3)
    virtual bool GetBool() { return WordOf(Take("r GetBool")) != 0; } // 4
    SGBFX_BAD(5) SGBFX_BAD(6)
    // 7: GetSint16 answers a 16-bit value in ax; the upper half of eax carries garbage, so a caller that does not
    // extend the answer itself shows.
    virtual uint32_t GetSint16() { return (WordOf(Take("r GetSint16")) & 0xffffu) | 0x5a5a0000u; }
    SGBFX_BAD(8)
    virtual uint32_t GetSint32() { return WordOf(Take("r GetSint32")); } // 9
    virtual uint32_t GetUint32() { return WordOf(Take("r GetUint32")); } // 10
    SGBFX_BAD(11) SGBFX_BAD(12) SGBFX_BAD(13) SGBFX_BAD(14) SGBFX_BAD(15) SGBFX_BAD(16) SGBFX_BAD(17) SGBFX_BAD(18)
    SGBFX_BAD(19) SGBFX_BAD(20) SGBFX_BAD(21)
    virtual bool GetGZStr(cIGZString *str) // 22
    {
        const Token *t = Take("r GetGZStr");
        std::string text;
        {
            difftest::NotCounted quiet;
            text = t ? t->text : std::string("tail");
        }
        str->FromChar(text.c_str());
        return t != nullptr;
    }
    SGBFX_BAD(23) SGBFX_BAD(24) SGBFX_BAD(25)
    virtual bool ReadTypeInfo(cPersistTypeInfo *out) // 26
    {
        const Token *t = Take("r ReadTypeInfo");
        Fake &name = gNames[gNameAt++ % 4];
        ++name.refs;
        out->mName = reinterpret_cast<cIGZUnknown *>(&name);
        out->mTypeId = t && t->words.size() > 0 ? t->words[0] : 0;
        out->mVersion = t && t->words.size() > 1 ? t->words[1] : 0;
        return t != nullptr;
    }
};
inline TapeReader gReader;

#undef SGBFX_BAD

inline ifaces::cIGZPersistWriter *Writer() { return reinterpret_cast<ifaces::cIGZPersistWriter *>(&gWriter); }
inline ifaces::cIGZPersistReader *Reader() { return reinterpret_cast<ifaces::cIGZPersistReader *>(&gReader); }

inline void ClearTape()
{
    difftest::NotCounted quiet;
    gTape.clear();
    gReader.next = 0;
}

// ---- the world ----
struct World {
    Fake listener[2]; // ids 500, 501: connected through the manager
    Fake extra[2];    // ids 510, 511: the extra listener SetListener stores
    sgfx::Manager manager;
};
inline World w;

constexpr sgfx::RegistryStatics kBuilderRegistry{0x10f60e8, 0x10f60f0, 0x10f60f8, 0x10f6100};
constexpr uint32_t kConnectionChanged = 0x5b51e806;
inline const uint32_t kEvents[] = {sgfx::kRegistryIds[0], sgfx::kRegistryIds[1], sgfx::kRegistryIds[2], 0x5678};

// The shared part of a side's world: the sgfx pool and resources, the type-name fakes, the tape, the listeners and the
// event manager in its cell.
inline void BuildBuilderWorld(uint32_t seed, drawfx::Cells &cells)
{
    sgfx::gPool.Reset(cells);
    for (std::string &text : sgfx::gPool.texts) std::string().swap(text);
    sgfx::gResources.Reset(cells);
    sgfx::gResources.manager.Returns(9, seed % 3);
    sgfx::gResources.manager.Returns(14, (seed + 1) % 3);
    for (unsigned i = 0; i < 4; ++i) gNames[i].Reset<sgfx::kUnknown>(440 + i);
    gNameAt = 0;
    ClearTape();
    sgfx::MakeListener(w.listener[0], 500, true);
    sgfx::MakeListener(w.listener[1], 501, seed % 2 != 0);
    sgfx::MakeListener(w.extra[0], 510, true);
    sgfx::MakeListener(w.extra[1], 511, false);
    w.manager.Drop(); // the other side's
    w.manager.Use(cells, cGeometryBuilderBehaviorTraits::kEventManagerCell);
}

inline void NoteBuilderWorld()
{
    for (const Fake &l : w.listener) drawfx::Note("listener refs", {l.id, uint32_t(l.refs)});
    for (const Fake &l : w.extra) drawfx::Note("extra listener refs", {l.id, uint32_t(l.refs)});
    for (const Fake &n : gNames) drawfx::Note("type name refs", {n.id, uint32_t(n.refs)});
}

// The record GetEventAttribute copies for an unknown event: a pattern shows a wrong record address.
struct MissingRecordScope {
    static constexpr uint32_t kAt = 0x106ab04;
    uint32_t saved[6];
    nGZEvent::cEventAttribute savedOurs = nGZEvent::behavior_mt::gMissingRecord;
    MissingRecordScope()
    {
        std::memcpy(saved, GameAddress<void>(kAt), sizeof saved);
        for (uint32_t i = 0; i < 6; ++i) {
            GameAddress<uint32_t>(kAt)[i] = 0x5ec0de00 + i;
            reinterpret_cast<uint32_t *>(&nGZEvent::behavior_mt::gMissingRecord)[i] = 0x5ec0de00 + i;
        }
    }
    ~MissingRecordScope()
    {
        std::memcpy(GameAddress<void>(kAt), saved, sizeof saved);
        nGZEvent::behavior_mt::gMissingRecord = savedOurs;
    }
};

// One side's run: the containers made are released at the end (what each Release answers noted), then the world's
// references (`extra` notes the file's own), then the blocks left.
struct SideScope {
    difftest::AllocationCounter counter;
    SideScope(difftest::Context &ctx, bool original)
    {
        gCtx = &ctx;
        gOriginal = original;
        difftest::NotCounted quiet;
        gBoxes.clear();
    }
    void End(void (*extra)() = nullptr)
    {
        for (cIGeometryDataContainer *f : gBoxes) drawfx::Note("container released", f->Release());
        NoteBuilderWorld();
        if (extra) extra();
        drawfx::Note("blocks left", uint32_t(counter.Blocks()));
    }
};

// ---- the builders ----
struct Kind {
    const char *name;
    uint32_t factory;
    FactoryFn ours;
    uint32_t size;
    uint32_t face; // the cIGeometryBuilder subobject's offset (the class's own interface 8 bytes on, its vbptr at +4)
    uint32_t iid;  // the class's own interface
    uint32_t tag;  // the object's range tag (added to kBuilderTag)
    cIGeometryBuilder *(*ownBase)(void *own); // the own interface's cIGeometryBuilder (its virtual base)
};

// One builder of the side being run, as its three faces (the test holds one reference on each).
struct Builder {
    const Kind *kind = nullptr;
    cIGeometryBuilder *base = nullptr;
    cIGZPersistSerializable2 *persist = nullptr;
    void *own = nullptr; // the class's own interface (slots of its own first, its vbptr at +4)
    uint8_t *object = nullptr;

    cIGeometryBuilder *OwnBase() const { return kind->ownBase(own); }
    uint32_t Word(uint32_t off) const { return *reinterpret_cast<const uint32_t *>(object + off); }
};

inline Builder Make(const Kind &kind)
{
    Builder b;
    b.kind = &kind;
    cIGZUnknown *const made = gOriginal ? gCtx->Original<FactoryFn>(kind.factory)() : kind.ours();
    b.base = reinterpret_cast<cIGeometryBuilder *>(made);
    b.object = reinterpret_cast<uint8_t *>(made) - kind.face;
    {
        difftest::NotCounted quiet;
        drawfx::AddRange(b.object, kind.size, kBuilderTag | kind.tag);
    }
    drawfx::Note("first count", b.base->AddRef());
    void *out = nullptr;
    drawfx::Note("query persist", {uint8_t(b.base->QueryInterface(cGeometryBuilder::kIidSerializable, &out)),
                                   drawfx::Norm(P(out))});
    b.persist = static_cast<cIGZPersistSerializable2 *>(out);
    out = nullptr;
    drawfx::Note("query own", {uint8_t(b.base->QueryInterface(kind.iid, &out)), drawfx::Norm(P(out))});
    b.own = out;
    return b;
}

inline void Drop(const Builder &b)
{
    drawfx::Note("persist release", b.persist->Release());
    drawfx::Note("own release", b.OwnBase()->Release());
    drawfx::Note("last release", b.base->Release());
}

// The object's words that are not vtables: the count, the extra listener, the vbtables' entries, the vtordisps, then
// the class's own fields (`fields` adds them).
inline void NoteWords(const Builder &b, void (*fields)(const Builder &, std::vector<uint32_t> &) = nullptr)
{
    drawfx::Call c;
    c.note = "words";
    c.words = {b.Word(8), drawfx::Norm(b.Word(0x10))};
    const auto *vbtable = reinterpret_cast<const int32_t *>(b.Word(4));
    c.words.insert(c.words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    const uint32_t ownFace = b.kind->face + 8;
    const auto *ownVbtable = reinterpret_cast<const int32_t *>(b.Word(ownFace + 4));
    c.words.insert(c.words.end(), {uint32_t(ownVbtable[0]), uint32_t(ownVbtable[1])});
    c.words.push_back(b.Word(b.kind->face - 4)); // the vtordisps
    c.words.push_back(b.Word(ownFace - 4));
    if (fields) fields(b, c.words);
    drawfx::gLog.push_back(std::move(c));
}

// ---- synthetic geometry ----
constexpr uint32_t kPosition = 0x5b830781;

inline float SmallFloat(std::mt19937 &rng)
{
    const int32_t i = int32_t(rng() % 41) - 20;
    return rng() % 2 ? float(i) : float(i) * 0.25f + 0.125f;
}

// An element of `nv` values of its block format (0-3 floats of 1-4 components, 4 words; 5 none), as the linkage's next.
// `value` makes each float (SmallFloat by default).
inline void AddElement(cIGeometryDataContainer *f, uint32_t link, uint32_t identity, uint32_t repetition,
                       uint32_t block, uint32_t nv, std::mt19937 &rng, float (*value)(std::mt19937 &) = &SmallFloat)
{
    const uint32_t e = f->AddElement(identity, repetition, block, rng() % 3);
    static const uint32_t widths[] = {1, 2, 3, 4, 1};
    if (block < 5) {
        std::vector<uint32_t> data(nv * widths[block]);
        for (uint32_t &x : data) x = block == 4 ? uint32_t(rng()) : Bits(value(rng));
        f->SetElementData(e, nv, data.data(), uint32_t(data.size() * 4), nullptr, 0);
    }
    f->AddLinkageElement(link, uint16_t(e));
}

// ---- a container dumped ----
// A range's values from its cursor to its end (each as a word: `Word` makes one), then what each Release answers.
template <class T, class Fn> void NoteRangeOf(const char *label, cGeometryRange<T> &r, Fn word)
{
    drawfx::Call c;
    c.note = label;
    uint32_t n = 0;
    while (!r.mCurrent->IsEqual(r.mEnd) && n < 512) {
        word(c.words, r.mCurrent->Get());
        r.mCurrent->Next();
        ++n;
    }
    c.words.push_back(n);
    c.words.push_back(r.mCurrent->Release());
    c.words.push_back(r.mBegin->Release());
    c.words.push_back(r.mEnd->Release());
    drawfx::gLog.push_back(std::move(c));
}
inline void PutHalf(std::vector<uint32_t> &w, uint16_t v) { w.push_back(v); }
inline void PutWord(std::vector<uint32_t> &w, uint32_t v) { w.push_back(v); }
inline void PutFloat(std::vector<uint32_t> &w, float v) { w.push_back(Bits(v)); }
template <int N> void PutVector(std::vector<uint32_t> &w, const cGeometryVector<N> &v)
{
    const auto *words = reinterpret_cast<const uint32_t *>(&v);
    for (int i = 0; i < N; ++i) w.push_back(words[i]);
}

inline void Dump(cIGeometryDataContainer *f)
{
    const uint32_t nl = f->CountLinkages(), ng = f->CountGroups(), ne = f->CountElements();
    drawfx::Note("counts", {nl, ng, ne});
    for (uint32_t i = 0; i < nl; ++i) {
        cGeometryLinkageHeader h{};
        f->GetLinkageHeader(&h, i);
        drawfx::Note("linkage", {h.mIndex, h.mActiveCount, h.mReferencedSize});
        cGeometryRange<uint16_t> r;
        f->GetLinkageElements(&r, i);
        NoteRangeOf("linkage elements", r, &PutHalf);
        for (uint32_t which = 0; which < 3; ++which) {
            cGeometryRange<uint16_t> a;
            f->GetLinkageAliases(&a, i, which);
            NoteRangeOf("aliases", a, &PutHalf);
        }
    }
    for (uint32_t i = 0; i < ng; ++i) {
        cGeometryGroupInfo g{};
        f->GetGroupInfo(&g, i);
        drawfx::Note("group", {g.mIndex, g.mPrimType, g.mIndexCount, g.mLinkIndex, uint32_t(g.mDrawOrder), g.mBoneCount});
        cGeometryRange<uint16_t> r;
        f->GetGroupVertexIndices(&r, i);
        NoteRangeOf("group indices", r, &PutHalf);
    }
    for (uint32_t i = 0; i < ne; ++i) {
        cGeometryElementHeader h{};
        f->GetElementHeader(&h, i);
        drawfx::Note("element", {h.mIndex, h.mNumber, h.mIdentity, h.mRepetition, h.mBlockFormat, h.mSetFormat});
        switch (h.mBlockFormat) {
        case 0: {
            cGeometryRange<float> r;
            f->GetElementFloats(&r, i);
            NoteRangeOf("floats", r, &PutFloat);
            break;
        }
        case 1: {
            cGeometryRange<cGeometryVector<2>> r;
            f->GetElementVectors2(&r, i);
            NoteRangeOf("vectors2", r, &PutVector<2>);
            break;
        }
        case 2: {
            cGeometryRange<cGeometryVector<3>> r;
            f->GetElementVectors3(&r, i);
            NoteRangeOf("vectors3", r, &PutVector<3>);
            break;
        }
        case 3: {
            cGeometryRange<cGeometryVector<4>> r;
            f->GetElementVectors4(&r, i);
            NoteRangeOf("vectors4", r, &PutVector<4>);
            break;
        }
        case 4: {
            cGeometryRange<uint32_t> r;
            f->GetElementWords(&r, i);
            NoteRangeOf("words", r, &PutWord);
            break;
        }
        default: break;
        }
    }
}

// ---- the application's settings (lane 261127u: cProcessDeformationsBuilder::ProcessMorphDeltas) ----
// The string-keyed property service the morph pass asks for its two settings (the framework's GetSystemService, slot 5,
// for id 0x0ac1887e / iid 0x4bb0d269), as the game's property manager answers: slot 9 GetPropertyValue(key, any) writes
// the setting's value into the any (its word at +4) when it has the key. The fake notes each key and the any's word
// before the write (the caller's default); value[0] bit 0 / bit 1 say whether the max / threshold setting exists,
// value[1] / value[2] are their words, value[3] what the slot answers. Id 650.
constexpr uint32_t kSettingsService = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr drawfx::Slot kSettingsUnsettled{0, drawfx::Ret::Int, false, "", ""};
constexpr std::array<drawfx::Slot, 10> MakeSettingsSlots()
{
    std::array<drawfx::Slot, 10> s{};
    for (drawfx::Slot &x : s) x = kSettingsUnsettled;
    s[0] = {2, drawfx::Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, drawfx::Ret::Int, true, "AddRef", ""};
    s[2] = {0, drawfx::Ret::Int, true, "Release", ""};
    s[9] = {2, drawfx::Ret::Int, true, "GetPropertyValue", "W0W0"};
    return s;
}
constexpr auto kSettingsSlots = MakeSettingsSlots();
constexpr drawfx::Iface kSettings{"Settings", 10, kSettingsSlots.data(), false, drawfx::kTestTable};
inline Fake gSettings;

inline uint32_t SettingsGet(Fake &self, const uint32_t *a)
{
    const char *const key = reinterpret_cast<const ::GZServiceString *>(uintptr_t(a[0]))->c_str();
    sgfx::NoteText("setting", key);
    uint32_t *const any = reinterpret_cast<uint32_t *>(uintptr_t(a[1]));
    drawfx::Note("setting default", any[1]);
    // The counts (value[1]) and the thresholds (value[2]), for the morph and bone settings alike.
    const bool count = std::strcmp(key, "geomMaxMorphTargetDeltasPerVertex") == 0 ||
                       std::strcmp(key, "geomMaxBoneInfluencesPerVertex") == 0;
    const unsigned which = count ? 1 : 2;
    if (self.value[0] & which) any[1] = self.value[which];
    return self.value[3];
}
inline uint32_t SettingsService(Fake &self, const uint32_t *a)
{
    if (a[0] != kSettingsService || a[1] != kSettingsIid) return sgfx::detail::GetSystemService(self, a);
    ++gSettings.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gSettings;
    return 1;
}
// The allocator service the settings' keys (GZServiceString) allocate through: the image's cache 0x10c95d4 (guard
// 0x10c95d8 set, so it is not looked up), slot 3 allocates, slot 4 frees, on the test's heap (as
// sg_overlay_geometry_fakes.h's).
inline void *__fastcall SettingsAllocate(void *, void *, uint32_t size) { return ::operator new(size); }
inline void __fastcall SettingsFree(void *, void *, void *block) { ::operator delete(block); }
inline void *gSettingsAllocVT[8];
inline struct {
    void **vtable = gSettingsAllocVT;
} gSettingsAlloc;

// After BuildBuilderWorld: the settings fake reset (no settings) and offered through the framework, and the allocator
// service in its cell.
inline void InstallSettings(drawfx::Cells &cells)
{
    gSettings.Reset<kSettings>(650);
    gSettings.On(9, &SettingsGet);
    sgfx::gResources.framework.On(5, &SettingsService);
    gSettingsAllocVT[3] = reinterpret_cast<void *>(&SettingsAllocate);
    gSettingsAllocVT[4] = reinterpret_cast<void *>(&SettingsFree);
    cells.Set(0x10c95d4, &gSettingsAlloc);
    cells.Set(0x10c95d8, uint32_t(0x80000000u));
}
inline void NoteSettings() { drawfx::Note("settings refs", uint32_t(gSettings.refs)); }

} // namespace sgbfx
