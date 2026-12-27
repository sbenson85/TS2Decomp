// Differential tests for the cTSUIPropertyTable readers and loaders (src/ui/cTSUIPropertyTable.cpp):
//   0x744a5b Has, 0x744cd6 GetText, 0x744cbb GetInt, 0x744e3c GetNumber, 0x744b68 GetBool, 0x744e65 LoadFromWindow,
//   0x744e87 LoadFromChild, 0x74499a AddCaptionProperty (the VisitChildren callback).
//
// The image's helpers and ours read the same tables (the same std::unordered_map layout) and load the same fake
// windows; the answers, the texts' addresses' contents and the final tables must agree.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"

#include "gz/cIGZWin.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace A = cTSUIPropertyTableAdapters;

const char *const kKeys[] = {"alpha", "kMaxWidth", "hexval", "negative", "text", "", "missing", "Alpha"};
const char *const kValues[] = {"12", "0x1f4", "FF00ff", "-7", "some longer text past the small string", "", "3abc"};

// A window that is a bag of children captions: the three slots the property loader uses.
struct FakeWin {
    void **vptr;
    std::string caption;
    std::vector<FakeWin *> kids;
    FakeWin *byId = nullptr;
    bool nullChild = false;
    cRZString captionObject;
};

constexpr size_t kSlots = 173;
void *gVTable[kSlots];

bool __fastcall FakeVisitChildren(FakeWin *self, void *, uint32_t, cIGZWin::ChildVisitor visitor, void *context)
{
    bool last = true;
    for (FakeWin *kid : self->kids) last = visitor(reinterpret_cast<cIGZWin *>(self), 7, self->nullChild ? nullptr : kid, context);
    return last;
}
FakeWin *__fastcall FakeFind(FakeWin *self, void *, uint32_t) { return self->byId; }
cRZString *__fastcall FakeCaption(FakeWin *self, void *)
{
    self->captionObject.mString = self->caption;
    return &self->captionObject;
}

void InitFake()
{
    gVTable[37] = reinterpret_cast<void *>(&FakeVisitChildren);
    gVTable[39] = reinterpret_cast<void *>(&FakeFind);
    gVTable[89] = reinterpret_cast<void *>(&FakeCaption);
}

FakeWin *MakeWin() { auto *w = new FakeWin(); w->vptr = gVTable; return w; }

std::string Dump(const cTSUIPropertyTable &t)
{
    std::map<std::string, std::string> sorted;
    for (const auto &kv : t.mProperties) sorted[kv.first] = kv.second.ToChar();
    std::string out;
    for (const auto &kv : sorted) out += kv.first + "=" + kv.second + ";";
    return out;
}

void Fill(cTSUIPropertyTable &t, unsigned seed)
{
    for (unsigned i = 0; i < 8; ++i)
        if ((seed >> i) & 1u) t.SetProperty(kKeys[i], kValues[(seed + i) % 7]);
}

} // namespace

DIFF_TEST(UIPropertyTable_Readers, 0x744cd6)
{
    // Also covers: 0x744a5b, 0x744cbb, 0x744e3c.
    auto origHas = ctx.Original<bool(__thiscall *)(const void *, const char *)>(0x744a5b);
    auto origText = ctx.Original<const char *(__thiscall *)(const void *, const char *)>(0x744cd6);
    auto origInt = ctx.Original<int32_t(__thiscall *)(const void *, const char *)>(0x744cbb);
    auto origNum = ctx.Original<uint32_t(__thiscall *)(const void *, const char *, uint32_t)>(0x744e3c);

    const char *const probes[] = {"alpha", "kMaxWidth", "hexval", "negative", "text", "", "missing", "Alpha", "ALPHA", nullptr};
    for (unsigned seed = 0; seed < 256; ++seed) {
        cTSUIPropertyTable table;
        Fill(table, seed);
        for (const char *key : probes) {
            if (bool(origHas(&table, key)) != A::Has(&table, nullptr, key)) { ctx.Fail("Has seed=%u key=%s", seed, key ? key : "(null)"); return; }
            const char *a = origText(&table, key);
            const char *b = A::GetText(&table, nullptr, key);
            if ((a == nullptr) != (b == nullptr) || (a && std::strcmp(a, b) != 0)) { ctx.Fail("GetText seed=%u key=%s", seed, key ? key : "(null)"); return; }
            if (origInt(&table, key) != A::GetInt(&table, nullptr, key)) { ctx.Fail("GetInt seed=%u key=%s", seed, key ? key : "(null)"); return; }
            for (uint32_t hex : {0u, 1u}) {
                if (origNum(&table, key, hex) != A::GetNumber(&table, nullptr, key, hex)) { ctx.Fail("GetNumber seed=%u key=%s hex=%u", seed, key ? key : "(null)", hex); return; }
            }
        }
    }
}

DIFF_TEST(UIPropertyTable_GetBool, 0x744b68)
{
    // Only the low byte of the answer is defined.
    auto original = ctx.Original<uint32_t(__thiscall *)(const void *, const char *)>(0x744b68);
    cTSUIPropertyTable table;
    const std::pair<const char *, const char *> values[] = {
        {"lower", "true"}, {"upper", "TRUE"}, {"mixed", "tRuE"}, {"false", "false"}, {"one", "1"}, {"empty", ""},
        {"longer", "true "}, {"shorter", "tru"}, {"before", " true"}, {"", "true"}};
    for (const auto &[key, value] : values) table.SetProperty(key, value);
    for (const char *key : {"lower", "upper", "mixed", "false", "one", "empty", "longer", "shorter", "before", "", "Lower",
                            "missing", static_cast<const char *>(nullptr)}) {
        ++ctx.cases;
        const bool expected = (original(&table, key) & 0xff) != 0;
        if (expected != A::GetBool(&table, nullptr, key)) ctx.Fail("GetBool of %s: not %d", key ? key : "(null)", expected);
    }
}

DIFF_TEST(UIPropertyTable_Loaders, 0x744e65)
{
    // Also covers: 0x744e87, 0x74499a.
    InitFake();
    auto origLoad = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x744e65);
    auto origChild = ctx.Original<uint32_t(__thiscall *)(void *, void *, uint32_t)>(0x744e87);

    // The visitor callback stops the walk (false) for a missing child or a missing table.
    {
        auto origAdd = ctx.Original<uint32_t(__cdecl *)(void *, uint32_t, void *, void *)>(0x74499a);
        std::unique_ptr<FakeWin> kid(MakeWin());
        kid->caption = "k=v";
        cTSUIPropertyTable table;
        if ((origAdd(nullptr, 1, kid.get(), nullptr) & 0xff) != 0 ||
            cTSUIPropertyTable::AddCaptionProperty(nullptr, 1, kid.get(), nullptr)) { ctx.Fail("AddCaptionProperty null context"); return; }
        if ((origAdd(nullptr, 1, nullptr, &table) & 0xff) != 0 ||
            cTSUIPropertyTable::AddCaptionProperty(nullptr, 1, nullptr, &table)) { ctx.Fail("AddCaptionProperty null child"); return; }
        if (table.Has("k")) { ctx.Fail("AddCaptionProperty set a property for a null child"); return; }
    }

    const char *const captions[] = {"a=1", "b=two words", "noequals", "=empty", "k=", "x=y=z", "kMaxWidth=480", "", "dup=1", "dup=2"};
    for (unsigned seed = 0; seed < 200; ++seed) {
        std::unique_ptr<FakeWin> win(MakeWin());
        std::unique_ptr<FakeWin> bag(MakeWin());
        std::vector<std::unique_ptr<FakeWin>> kids;
        for (unsigned i = 0; i < 10; ++i) {
            if (!((seed >> (i % 8)) & 1u) && i < 8) continue;
            kids.emplace_back(MakeWin());
            kids.back()->caption = captions[i];
            bag->kids.push_back(kids.back().get());
        }
        bag->nullChild = seed % 11 == 0;
        win->byId = seed % 5 == 0 ? nullptr : bag.get();

        cTSUIPropertyTable origDirect, oursDirect, origViaChild, oursViaChild;
        const bool a = origLoad(&origDirect, bag.get()) & 0xff;
        const bool b = A::LoadFromWindow(&oursDirect, nullptr, reinterpret_cast<cIGZWin *>(bag.get()));
        if (a != b || Dump(origDirect) != Dump(oursDirect)) { ctx.Fail("LoadFromWindow seed=%u (%d/%d) [%s] vs [%s]", seed, a, b, Dump(origDirect).c_str(), Dump(oursDirect).c_str()); return; }
        if ((origLoad(&origDirect, nullptr) & 0xff) != 0 || A::LoadFromWindow(&oursDirect, nullptr, nullptr)) { ctx.Fail("LoadFromWindow null seed=%u", seed); return; }

        const bool c = origChild(&origViaChild, win.get(), 9) & 0xff;
        const bool d = A::LoadFromChild(&oursViaChild, nullptr, reinterpret_cast<cIGZWin *>(win.get()), 9);
        if (c != d || Dump(origViaChild) != Dump(oursViaChild)) { ctx.Fail("LoadFromChild seed=%u (%d/%d)", seed, c, d); return; }
        if ((origChild(&origViaChild, nullptr, 9) & 0xff) != 0 || A::LoadFromChild(&oursViaChild, nullptr, nullptr, 9)) { ctx.Fail("LoadFromChild null seed=%u", seed); return; }
    }
}

DIFF_TEST(UIPropertyTable_GetFloat, 0x744c97)
{
    auto origFloat = ctx.Original<float(__thiscall *)(const void *, const char *)>(0x744c97);
    const char *const values[] = {"0", "1.5", "-3.25", "1e-3", "2.5E2", "3.141592653589793", "abc", "", "  42.75x",
                                  "-0.0"};
    cTSUIPropertyTable table;
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        const std::string key = "f" + std::to_string(i);
        table.SetProperty(key.c_str(), values[i]);
    }
    const char *const probes[] = {"f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9", "missing", "", nullptr};
    for (const char *key : probes) {
        const float a = origFloat(&table, key);
        const float b = A::GetFloat(&table, nullptr, key);
        uint32_t ba = 0, bb = 0;
        std::memcpy(&ba, &a, 4);
        std::memcpy(&bb, &b, 4);
        ++ctx.cases;
        if (ba != bb) {
            ctx.Fail("GetFloat key=%s: orig=%g (%08x) ours=%g (%08x)", key ? key : "(null)", a, ba, b, bb);
            return;
        }
    }
}
