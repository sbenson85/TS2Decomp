// What the tests of the HTML parser share: the tag table and tag sets built where the image keeps them, and pages made by
// the image's own constructor.
#pragma once
#include "difftest.h"
#include "gz/HTMLTags.h"
#include "gz/cHTMLDocument.h"
#include "test_helpers.h"

#include <cstring>
#include <new>
#include <random>
#include <string>

namespace htmlfx {

using namespace htmltags;

constexpr uint32_t kStaticsBegin = 0x10f4eb8, kStaticsEnd = 0x10f4f20;
constexpr uint32_t kDefaultsMade = 0x10f4eb4;   // 0x97e229: the first page made fills the table, the sets and the colours
constexpr uint32_t kGraphicSystem = 0x10f51a4;  // 0x9c5a09: GetGraphicSystem answers what is here, if anything

inline TagSet *const *AllSets()
{
    static TagSet *const sets[] = {&FontStyleTags(), &PhraseTags(), &SpecialTags(), &FormControlTags(), &InlineTags(),
                                   &HeadingTags(),   &ListTags(),   &BlockTags(),   &FlowTags(),        nullptr};
    return sets;
}

// The statics as the image's static initialisers leave them (empty), for the time this lives; then the bytes from before.
class TagStatics {
public:
    explicit TagStatics(difftest::Context &ctx) : mBase(ctx.image.At<uint8_t>(kStaticsBegin))
    {
        std::memcpy(mSaved, mBase, sizeof(mSaved));
        ::new (&Tags()) TagTable;
        for (TagSet *const *set = AllSets(); *set; ++set) ::new (*set) TagSet;
    }
    ~TagStatics()
    {
        Tags().~TagTable();
        for (TagSet *const *set = AllSets(); *set; ++set) (*set)->~TagSet();
        std::memcpy(mBase, mSaved, sizeof(mSaved));
    }
    TagStatics(const TagStatics &) = delete;
    TagStatics &operator=(const TagStatics &) = delete;

private:
    uint8_t *mBase;
    uint8_t mSaved[kStaticsEnd - kStaticsBegin];
};

template <class T> class Restored {
public:
    Restored(T *at, T value) : mAt(at), mOld(*at) { *at = value; }
    ~Restored() { *mAt = mOld; }
    Restored(const Restored &) = delete;
    Restored &operator=(const Restored &) = delete;

private:
    T *mAt;
    T mOld;
};

// Lets pages be made: the tag table filled by the original, and a graphics system the constructor only stores.
class PageWorld {
public:
    explicit PageWorld(difftest::Context &ctx)
        : mStatics(ctx), mMade(ctx.image.At<uint8_t>(kDefaultsMade), 1), mGraphics(ctx.image.At<void *>(kGraphicSystem), this)
    {
        ctx.Original<void(__cdecl *)()>(0x981512)();
    }

private:
    TagStatics mStatics;
    Restored<uint8_t> mMade;
    Restored<void *> mGraphics;
};

// A page made and destroyed by the image (0x97e0b2, 0x97e3e8).
class Page {
public:
    explicit Page(difftest::Context &ctx) : mCtx(ctx)
    {
        std::memset(mStorage, 0xa5, sizeof(mStorage));
        ctx.Original<void *(__thiscall *)(void *)>(0x97e0b2)(mStorage);
        (*this)->mPosition = 0; // the constructor leaves it to the parser
    }
    ~Page() { mCtx.Original<void(__thiscall *)(void *)>(0x97e3e8)(mStorage); }
    Page(const Page &) = delete;
    Page &operator=(const Page &) = delete;

    cHTMLDocument *operator->() { return &**this; }
    cHTMLDocument &operator*() { return *reinterpret_cast<cHTMLDocument *>(mStorage); }

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mStorage[sizeof(cHTMLDocument)];
};

inline std::string Quoted(const std::string &text)
{
    std::string out = "\"";
    for (const char c : text) {
        char hex[8];
        std::snprintf(hex, sizeof(hex), "\\x%02x", static_cast<uint8_t>(c));
        if (c < ' ' || c > '~') out += hex;
        else out += c;
    }
    return out + "\"";
}

// Everything a page holds besides pointers.
inline std::string Describe(cHTMLDocument &page)
{
    std::string out;
    const auto number = [&](const char *name, uint32_t value) {
        char line[64];
        std::snprintf(line, sizeof(line), " %s=%x", name, value);
        out += line;
    };
    number("position", page.mPosition);
    number("id", page.mTag.id);
    out += " tag=" + Quoted(page.mTag.name.mString) + " attributeText=" + Quoted(page.mAttributeText.mString) +
           " text=" + Quoted(page.mText.mString) + " attributes={";
    for (const auto &[name, value] : page.mAttributes) out += Quoted(name.mString) + ":" + Quoted(value.mString) + ",";
    out += "}";
    number("initialized", page.mInitialized);
    number("references", page.mRefCount);
    number("20", page.mUnused20);
    number("24", page.mUnused24);
    number("pushedBack", page.mTokenPushedBack);
    number("laidOut", page.mIsLaidOut);
    number("blinks", page.mHasBlinkingText);
    number("proportional", page.mProportionalFont.size);
    number("fixed", page.mFixedFont.size);
    out += " strings=" + Quoted(page.mProportionalFont.face.mString) + Quoted(page.mFixedFont.face.mString) +
           Quoted(page.mVersion.mString) + Quoted(page.mLanguage.mString) + Quoted(page.mTitle.mString) +
           Quoted(page.mStyle.face.mString) + Quoted(page.mSource.mString);
    number("entities", static_cast<uint32_t>(page.mEntities.size()));
    number("links", static_cast<uint32_t>(page.mLinks.size()));
    number("metas", static_cast<uint32_t>(page.mMetas.size()));
    number("anchors", static_cast<uint32_t>(page.mAnchors.size()));
    number("images", static_cast<uint32_t>(page.mImages.size()));
    number("styles", static_cast<uint32_t>(page.mStyles.size()));
    number("alignments", static_cast<uint32_t>(page.mAlignments.size()));
    number("alignment", static_cast<uint32_t>(page.mAlignment));
    number("orderedLists", page.mOrderedLists);
    number("unorderedLists", page.mUnorderedLists);
    number("body", page.mBody != nullptr);
    number("baseURL", page.mBaseURL != nullptr);
    number("URL", page.mURL != nullptr);
    number("window", page.mWindow != nullptr);
    number("www", page.mWWWSystem != nullptr);
    number("loader", page.mImageLoader != nullptr);
    number("server", page.mMessageServer.Get() != nullptr);
    number("locks", page.mLock.mBlock->lockCount);
    for (const uint32_t size : page.mFontSizes) number("fontSize", size);
    return out;
}

template <class T, size_t N> const T &Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

} // namespace htmlfx
