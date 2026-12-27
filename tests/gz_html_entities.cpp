// What the parser of an HTML page makes its elements with (src/gz/cHTMLDocumentEntities.size.cpp,
// cHTMLDocumentParts.size.cpp, HTMLTableElements.size.cpp, the additions to HTMLText.size.cpp): characters by name, white
// space, fonts, bullets, the tags passed over and the setters of tables.
//
// Pages are made by the image's own constructor (gz_html_fixture.h); the font system, the class factory, the buffers and
// the draw context are fakes that write down every call (gz_html_elements_fx.h). Table elements are made by the image's
// constructors and compared byte for byte.
//
// Not compared: how often a bullet's image is counted while it is made (0x97ef34 hands its one count on, ours adds one and
// drops one): the count at the end is.
//
// Narrowings:
// - 0x97f146: there is a font system: 0x97f1c0 uses the service unchecked.
// - 0x97ed75: the page has its graphics system: 0x97eeab uses it unchecked. 0x981431 sets it before anything is parsed.
// - 0x989522, 0x98939e: there is a graphics system: 0x989549 and 0x9893c8 use it unchecked.
#include "gz_html_elements_fx.h"

#include "gz/HTMLTableElements.h"
#include "gz/HTMLText.h"

using namespace htmlfx;

namespace {

const char *const kTextPieces[] = {
    "a", "word", " ", "  ", "\t", "\r", "\n", "\r\n", "\n\r", "\f", "\v", "#", "#x", "#X", "x", "\xc3\xa9", "\xe2\x82\xac",
    "\xf0\x9f\x98\x80", "\xc3", "\xa0", "\xff", ",", ";", "&",
};

template <size_t N> std::string Strung(std::mt19937 &rng, const char *const (&pieces)[N], uint32_t most)
{
    std::string out;
    for (uint32_t n = rng() % (most + 1); n; --n) out += Pick(rng, pieces);
    return out;
}

} // namespace

DIFF_TEST(cHTMLDocument_GetEntity, 0x97f2d5)
{
    const PageWorld world(ctx);
    const auto original = ctx.Original<cRZString *(__thiscall *)(cHTMLDocument *, void *, const cRZString *)>(0x97f2d5);
    Page pages[2] = {Page(ctx), Page(ctx)};
    std::vector<std::string> names = {"amp", "", "AMP", "Amp", "am", "ampx", "bogus", "#38", "Eacute", "eacute"};

    const auto ask = [&](const std::string &name) {
        const cRZString asked(name);
        alignas(cRZString) uint8_t memory[sizeof(cRZString)];
        const cRZString *const answer = original(&*pages[0], memory, &asked);
        const cRZString ours = pages[1]->GetEntity(asked);
        ++ctx.cases;
        if (static_cast<const void *>(answer) != memory || answer->mString != ours.mString) {
            ctx.Fail("%s: %s vs %s", name.c_str(), Quoted(answer->mString).c_str(), Quoted(ours.mString).c_str());
        }
        answer->~cRZString();
    };
    for (const std::string &name : names) ask(name);

    // The table itself, then every name in it.
    const auto &a = pages[0]->mEntities, &b = pages[1]->mEntities;
    if (a.size() != 100 || b.size() != a.size()) return ctx.Fail("%zu and %zu entities", a.size(), b.size());
    for (auto i = a.begin(), j = b.begin(); i != a.end(); ++i, ++j) {
        ++ctx.cases;
        if (i->first.mString != j->first.mString || i->second != j->second) {
            ctx.Fail("%s %d vs %s %d", i->first.ToChar(), i->second, j->first.ToChar(), j->second);
        }
    }
    for (const auto &[name, character] : a) ask(name.mString);
    if (b.size() != a.size()) ctx.Fail("%zu entities after asking", b.size());
}

DIFF_TEST(HTMLText_StartsWith, 0x9883c4)
{
    const auto character = ctx.Original<bool(__cdecl *)(const cRZString *, char)>(0x9883c4);
    const auto prefix = ctx.Original<bool(__cdecl *)(const cRZString *, uint32_t, const char *)>(0x9883ea);
    std::mt19937 rng(0x9883c4);
    const char *const prefixes[] = {"", "#", "#x", "#X", "a", "wor", "word", "words", "\xc3\xa9"};
    for (int i = 0; i < 20000; ++i) {
        cRZString text(Strung(rng, kTextPieces, 4));
        if (rng() % 16 == 0) text.mString.push_back('\0');
        const char first = rng() % 2 && !text.IsEmpty() ? text.mString[0] : "#x a\0\xc3"[rng() % 6];
        const char *const wanted = Pick(rng, prefixes);
        const uint32_t length = rng() % 4 ? static_cast<uint32_t>(std::strlen(wanted)) : rng() % 6;
        const bool a = character(&text, first), b = htmltext::StartsWith(text, first);
        const bool c = prefix(&text, length, wanted), d = htmltext::StartsWith(text, length, wanted);
        ++ctx.cases;
        if (a != b || c != d) ctx.Fail("%s, %02x, %u of %s: %d %d vs %d %d", Quoted(text.mString).c_str(), uint8_t(first), length, wanted, a, c, b, d);
    }
}

DIFF_TEST(HTMLText_NormalizeSpace, 0x988f38)
{
    const auto original = ctx.Original<void(__cdecl *)(cRZString *, bool)>(0x988f38);
    std::mt19937 rng(0x988f38);
    for (int i = 0; i < 20000; ++i) {
        const std::string text = Strung(rng, kTextPieces, 12);
        const bool keepSpace = rng() % 2;
        cRZString a(text), b(text);
        original(&a, keepSpace);
        htmltext::NormalizeSpace(b, keepSpace);
        ++ctx.cases;
        if (a.mString != b.mString) ctx.Fail("%s (%d): %s vs %s", Quoted(text).c_str(), keepSpace, Quoted(a.mString).c_str(), Quoted(b.mString).c_str());
    }
}

DIFF_TEST(HTMLText_PreviousPosition, 0x987ef0)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(const cRZString *, uint32_t)>(0x987ef0);
    std::mt19937 rng(0x987ef0);
    for (int i = 0; i < 20000; ++i) {
        const cRZString text(Strung(rng, kTextPieces, 8));
        const uint32_t position = rng() % (text.Strlen() + 1);
        const uint32_t a = original(&text, position), b = htmltext::PreviousPosition(text, position);
        ++ctx.cases;
        if (a != b) ctx.Fail("%s at %u: %u vs %u", Quoted(text.mString).c_str(), position, a, b);
    }
}

DIFF_TEST(cHTMLDocument_GetFont, 0x97f146)
{
    const PageWorld world(ctx);
    const FontService service;
    const auto original = ctx.Original<cIGZFont *(__thiscall *)(cHTMLDocument *, const cHTMLDocument::TextStyle *)>(0x97f146);
    const char *const faces[] = {"", "Arial", "other", "none", " Arial", ",", "none,Arial", "none,other,Arial", "Arial,", "none,",
                                 ",,other", "none,none"};
    std::mt19937 rng(0x97f146);
    uint32_t found = 0;
    for (uint32_t i = 0; i < 3000; ++i) {
        cHTMLDocument::TextStyle style{};
        style.face.mString = Pick(rng, faces);
        style.useDocumentFont = rng() % 5;
        style.size = rng() % 40;
        style.flags = rng();
        const std::string proportional = Pick(rng, faces), fixed = Pick(rng, faces);
        const bool nothingForEmpty = rng() % 4 == 0;
        const auto run = [&](bool ours) {
            Page page(ctx);
            page->mProportionalFont.face.mString = proportional;
            page->mFixedFont.face.mString = fixed;
            return drawfx::Side(
                [&] {
                    FontService::Reset();
                    gFontSys.value[0] = nothingForEmpty;
                },
                [&] {
                    cIGZFont *const font = ours ? page->GetFont(style) : original(&*page, &style);
                    if (font) ++found;
                    Note("font", drawfx::Ptr(font));
                    Note("counts", {uint32_t(gFont.refs), uint32_t(gOtherFont.refs), uint32_t(gFontSys.refs)});
                });
        };
        const auto [a, errorsA] = run(false);
        const auto [b, errorsB] = run(true);
        drawfx::Same(ctx, a, b, style.face.ToChar(), i, errorsA);
        for (const std::string &error : errorsB) ctx.Fail("ours: %s", error.c_str());
    }
    if (!found) ctx.Fail("no font found");
}

namespace {

// The class factory: buffers and draw contexts, refused as the test says.
constexpr uint32_t kMostBullets = 6;
Fake gFactory, gBulletImages[kMostBullets], gContexts[kMostBullets], gGraphics;
cGZRect gBulletBounds[kMostBullets];
uint32_t gImagesMade, gContextsMade;
uint32_t gRefuseImage, gRefuseInit, gRefuseContext; // which one, from 1

cIGZCOM *StandFactory() { return reinterpret_cast<cIGZCOM *>(&gFactory); }

uint32_t MakeClassObject(Fake &, const uint32_t *a)
{
    void **const out = filebrowserfx::At<void *>(a[2]);
    if (a[0] == 0xc470d325) {
        if (gImagesMade + 1 == gRefuseImage) return Bool(false);
        ++gBulletImages[gImagesMade].refs;
        *out = &gBulletImages[gImagesMade++];
    } else {
        if (gContextsMade + 1 == gRefuseContext) return Bool(false);
        ++gContexts[gContextsMade].refs;
        *out = &gContexts[gContextsMade++];
    }
    return Bool(true);
}

// All but the counting of the bullets' images (see the top).
drawfx::Log WithoutImageCounts(drawfx::Log log)
{
    std::erase_if(static_cast<std::vector<drawfx::Call> &>(log),
                  [](const drawfx::Call &call) { return call.iface == &kImage && (call.slot == 1 || call.slot == 2); });
    return log;
}

} // namespace

DIFF_TEST(cHTMLDocument_MakeBullet, 0x97ed75)
{
    const PageWorld world(ctx);
    shape::StandIn factory{0x1ae18d, &GZCOM, &StandFactory};
    const auto original = ctx.Original<cHTMLIMG *(__thiscall *)(cHTMLDocument *, uint32_t)>(0x97ed75);
    std::vector<cHTMLDocument::Bullet> &bullets = *ctx.image.At<std::vector<cHTMLDocument::Bullet>>(0x10f4f20);
    uint32_t made = 0, reused = 0, refused = 0;
    for (uint32_t i = 0; i < 1500; ++i) {
        const auto run = [&](bool ours) {
            std::mt19937 rng(i * 7 + 1);
            Page page(ctx);
            page->mGraphicSystem = reinterpret_cast<ifaces::cIGZGraphicSystem *>(&gGraphics);
            uint8_t saved[sizeof(bullets)];
            std::memcpy(saved, &bullets, sizeof(saved));
            ::new (&bullets) std::vector<cHTMLDocument::Bullet>;
            auto side = drawfx::Side(
                [&] {
                    gFactory.Reset<kFactory>(0x400);
                    gFactory.On(3, &MakeClassObject);
                    gGraphics.Reset<fx_slots::cIGZGraphicSystem>(0x401);
                    gGraphics.Settle<36, 4>("uaaa");
                    gGraphics.On(36, [](Fake &, const uint32_t *a) {
                        for (uint32_t k = 0; k < 3; ++k) *filebrowserfx::At<uint8_t>(a[1 + k]) = uint8_t(a[0] >> (8 * k));
                        return Bool(true);
                    });
                    gImagesMade = gContextsMade = 0;
                    gRefuseImage = rng() % 12;
                    gRefuseContext = rng() % 12;
                    gRefuseInit = rng() % 12;
                    for (uint32_t k = 0; k < kMostBullets; ++k) {
                        gBulletBounds[k] = {0, 0, int32_t(5 + k), int32_t(9 + k)};
                        MakeImage(gBulletImages[k], 0x410 + k, gBulletBounds[k]);
                        gBulletImages[k].On(3, [](Fake &self, const uint32_t *) { return Bool(self.id != 0x410 + gRefuseInit); });
                        gContexts[k].Reset<fx_slots::cIGZDrawContext>(0x420 + k);
                        gContexts[k].Settle<45, 3>("uF4u");
                    }
                },
                [&] {
                    for (uint32_t n = 0; n < 5; ++n) {
                        page->mStyle.size = rng() % 3 ? 4 + rng() % 3 : rng() % 2;
                        page->mStyle.color = rng() % 2 ? 0x123456 : 0xfedcba98;
                        page->mAlignment = htmltext::HorizontalAlignment(rng() % 3);
                        const auto shape = cHTMLDocument::BulletShape(rng() % 4 == 0);
                        const uint32_t before = gImagesMade;
                        cHTMLIMG *const bullet = ours ? page->MakeBullet(shape) : original(&*page, shape);
                        ++(!bullet ? refused : gImagesMade == before ? reused : made);
                        Note("made", bullet != nullptr);
                        if (!bullet) continue;
                        NoteImage(*bullet);
                        delete bullet;
                    }
                    for (const cHTMLDocument::Bullet &bullet : bullets) {
                        Note("bullet", {bullet.size, bullet.shape, bullet.color, drawfx::Ptr(bullet.image)});
                    }
                    for (const Fake &image : gBulletImages) Note("image count", uint32_t(image.refs));
                    for (const Fake &context : gContexts) Note("context count", uint32_t(context.refs));
                });
            bullets.~vector();
            std::memcpy(&bullets, saved, sizeof(saved));
            return side;
        };
        const auto [a, errorsA] = run(false);
        const auto [b, errorsB] = run(true);
        drawfx::Same(ctx, WithoutImageCounts(a), WithoutImageCounts(b), "bullets", i, errorsA);
        for (const std::string &error : errorsB) ctx.Fail("ours: %s", error.c_str());
    }
    if (!made || !reused || !refused) ctx.Fail("%u made, %u used again, %u refused", made, reused, refused);
}

namespace {

using Skip = bool (cHTMLDocument::*)(cHTMLContainerElement *);
struct Passed {
    uint32_t rva;
    Skip skip;
    const char *end;
};
constexpr Passed kPassed[] = {
    {0x983806, &cHTMLDocument::SkipAddress, "</ADDRESS>"},   {0x983c6a, &cHTMLDocument::SkipBDO, "</BDO>"},
    {0x98425b, &cHTMLDocument::SkipButton, "</BUTTON>"},     {0x984265, &cHTMLDocument::SkipCaption, "</CAPTION>"},
    {0x984471, &cHTMLDocument::SkipDir, "</DIR>"},           {0x9846fd, &cHTMLDocument::SkipFieldSet, "</FIELDSET>"},
    {0x9851fd, &cHTMLDocument::SkipLabel, "</LABEL>"},       {0x985598, &cHTMLDocument::SkipMenu, "</MENU>"},
    {0x98566f, &cHTMLDocument::SkipNoScript, "</NOSCRIPT>"}, {0x985679, &cHTMLDocument::SkipObject, "</OBJECT>"},
    {0x98577f, &cHTMLDocument::SkipOptGroup, "</OPTGROUP>"}, {0x9859e2, &cHTMLDocument::SkipQ, "</Q>"},
    {0x9860e9, &cHTMLDocument::SkipSub, "</SUB>"},           {0x9860f3, &cHTMLDocument::SkipSup, "</SUP>"},
    {0x9866c9, &cHTMLDocument::SkipTextArea, "</TEXTAREA>"},
};

} // namespace

DIFF_TEST(cHTMLDocument_SkipElement, 0x983806)
{
    const PageWorld world(ctx);
    std::mt19937 rng(0x983806);
    // Every closing tag in turn, in an order of its own each time: each handler stops at its own.
    for (const Passed &passed : kPassed) {
        const auto original = ctx.Original<bool(__thiscall *)(cHTMLDocument *, void *)>(passed.rva);
        for (int i = 0; i < 40; ++i) {
            std::vector<std::string> ends;
            for (const Passed &other : kPassed) {
                if (&other != &passed || i % 4) ends.push_back(other.end);
            }
            std::shuffle(ends.begin(), ends.end(), rng);
            std::string source;
            for (const std::string &end : ends) source += end + "text";
            Page a(ctx), b(ctx);
            a->mSource.mString = b->mSource.mString = source;
            const bool x = original(&*a, nullptr), y = (&*b->*passed.skip)(nullptr);
            ++ctx.cases;
            const std::string before = Describe(*a), after = Describe(*b);
            if (x != y || x != (i % 4 != 0) || before != after) {
                ctx.Fail("%s: %d vs %d, %.200s vs %.200s", passed.end, x, y, before.c_str(), after.c_str());
            }
        }
    }
}

namespace {

const char *const kValues[] = {"", "0", "1", "12", "0x10", "010", "50%", "100%", "250%", "%", "-1", "red", "Blue", "#123456", "abcdef", "#12345", "none"};

struct ColorWorld {
    ColorWorld() { cells.Set(kGraphicSystem, &gGraphics); }
    static void Reset()
    {
        gGraphics.Reset<fx_slots::cIGZGraphicSystem>(0x401);
        gGraphics.Settle<34, 3>("bbb");
        gGraphics.On(34, [](Fake &, const uint32_t *a) {
            return (a[0] & 0xff) << 3 | (a[1] & 0xff) << 11 | (a[2] & 0xff) << 19 | 5;
        });
    }
    drawfx::Cells cells;
};

// An element of `Size` bytes made by the image's constructor for each side, `set` called on it, and all of it compared.
template <size_t Size, class Set> void SameElement(difftest::Context &ctx, uint32_t constructor, const char *what, Set &&set)
{
    const ColorWorld colors;
    for (uint32_t i = 0; i < std::size(kValues); ++i) {
        const cRZString text(kValues[i]);
        std::vector<uint8_t> objects[2];
        std::pair<drawfx::Log, std::vector<std::string>> sides[2];
        for (int side = 0; side < 2; ++side) {
            objects[side].assign(Size, 0xa5);
            ctx.Original<void *(__thiscall *)(void *)>(constructor)(objects[side].data());
            const std::vector<uint8_t> before = objects[side];
            sides[side] = drawfx::Side([] { ColorWorld::Reset(); }, [&] { set(side == 1, objects[side].data(), text); });
            // The blocks a constructor allocates are its own side's: what has not changed counts as the same.
            for (size_t at = 0; at < Size; ++at) {
                if (objects[side][at] == before[at]) objects[side][at] = 0xa5;
            }
        }
        drawfx::Same(ctx, sides[0].first, sides[1].first, what, i, sides[0].second);
        for (const std::string &error : sides[1].second) ctx.Fail("ours: %s", error.c_str());
        if (objects[0] != objects[1]) ctx.Fail("%s \"%s\": the elements differ", what, kValues[i]);
    }
}
using SetText = void(__thiscall *)(void *, const cRZString *);

} // namespace

DIFF_TEST(cHTMLTABLE_SetBorder, 0x9893f0)
{
    SameElement<0xa8>(ctx, 0x988605, "border", [&](bool ours, void *table, const cRZString &text) {
        if (ours) static_cast<cHTMLTABLE *>(table)->SetBorder(text);
        else ctx.Original<SetText>(0x9893f0)(table, &text);
    });
}

DIFF_TEST(cHTMLTABLE_SetWidth, 0x98964f)
{
    SameElement<0xa8>(ctx, 0x988605, "width", [&](bool ours, void *table, const cRZString &text) {
        if (ours) static_cast<cHTMLTABLE *>(table)->SetWidth(text);
        else ctx.Original<SetText>(0x98964f)(table, &text);
    });
}

DIFF_TEST(cHTMLTABLE_SetColor, 0x989522)
{
    SameElement<0xa8>(ctx, 0x988605, "color", [&](bool ours, void *table, const cRZString &text) {
        uint32_t color = 0x77777777;
        bool isSet[4] = {}; // and that its neighbours are left alone
        if (ours) static_cast<cHTMLTABLE *>(table)->SetColor(text, &color, &isSet[1]);
        else ctx.Original<void(__thiscall *)(void *, const cRZString *, uint32_t *, bool *)>(0x989522)(table, &text, &color, &isSet[1]);
        Note("color", {color, isSet[0], isSet[1], isSet[2], isSet[3]});
    });
}

// Of a cell and of a row, which share the function.
DIFF_TEST(cHTMLTD_SetBackgroundColor, 0x98939e)
{
    const auto set = [&](bool ours, void *element, const cRZString &text) {
        if (ours) static_cast<cHTMLTD *>(element)->SetBackgroundColor(text);
        else ctx.Original<SetText>(0x98939e)(element, &text);
    };
    SameElement<0x50>(ctx, 0x988698, "cell", set);
    SameElement<0xbc>(ctx, 0x9886d5, "row", set);
}
