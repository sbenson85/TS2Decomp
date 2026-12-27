#include "gz/cHTMLDocument.h"

#include "gz/HTMLElements.h"
#include "gz/HTMLText.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cGZWinHTML.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"

#include <algorithm>
#include <new>
#include <string_view>

using htmltags::Tag;
using htmltags::TagId;
using htmltext::HorizontalAlignment;

namespace {

constexpr uint32_t kUnknownIid = 1;

constexpr uint32_t kDefaultFontSizes[] = {8, 10, 12, 14, 18, 24, 36};

constexpr std::string_view kCommentBegin = "<!--";
constexpr std::string_view kCommentEnd = "-->";

// What an attribute's name goes on with after its first character, which may be anything.
bool IsNameCharacter(char c)
{
    return htmltext::IsLetter(c) || c == '-' || c == '/';
}

} // namespace

cHTMLDocument::cHTMLDocument()
    : mBody(nullptr), mInitialized(false), mRefCount(0), mUnused20(1), mUnused24(0),
      mTokenPushedBack(false), mIsLaidOut(false), mHasBlinkingText(false), mWindow(nullptr), mWWWSystem(nullptr),
      mGraphicSystem(GetGraphicSystem()), mProportionalFont{cRZString("arial"), 0},
      mFixedFont{cRZString("courier new"), 0}, mBaseURL(nullptr), mURL(nullptr), mOrderedLists(0), mUnorderedLists(0),
      // DEVIATION(init): 0x97e183 constructs the name in mTag only and 0x97e1c6 the text in mStyle (NextToken and Init
      // store the rest), and 0x97e20d leaves mPosition out.
      mStyle{}, mAlignment(HorizontalAlignment::kLeft), mPosition(0), mImageLoader(nullptr)
{
    if (!HasSharedData()) {
        HasSharedData() = true;
        TextColor() = mGraphicSystem->ConvertRGBToNative(0, 0, 0);
        VisitedLinkColor() = mGraphicSystem->ConvertRGBToNative(0x64, 0x20, 0xa4);
        LinkColor() = mGraphicSystem->ConvertRGBToNative(0, 0, 0xff);
        ActiveLinkColor() = mGraphicSystem->ConvertRGBToNative(0xc0, 0, 0xff);
        htmltags::FillTagTable();
        htmltags::FillTagSets();
    }
    cHTMLDocument::SetFontSizes(kDefaultFontSizes, kFontSizeCount);
}

cHTMLDocument::~cHTMLDocument() noexcept
{
    Shutdown();
}

bool cHTMLDocument::Init(cGZWinHTML *window, cIGZWWWSystem *wwwSystem, const cRZString &url,
                         const cRZString &proportionalFace, const cRZString &fixedFace)
{
    if (mInitialized) return true;
    mInitialized = true;

    ServiceHolder messageServer{nullptr};
    messageServer.QueryFromService();
    mMessageServer = static_cast<cIGZMessageServer2 *>(messageServer.mObject);
    ReleaseHeldObject(messageServer.mObject);
    mMessageServer->AddNotification(this, kLayoutMessage);
    mMessageServer->AddNotification(this, kRepaintMessage);

    mWindow = window;
    mWindow->AddRef();
    mWWWSystem = wwwSystem;
    if (mWWWSystem) mWWWSystem->AddRef();
    SetURL(url);

    mStyle.size = mFontSizes[kDefaultFontSize];
    mStyle.useDocumentFont = kProportionalFont;
    mStyle.color = TextColor();
    mStyle.flags = 0;
    mStyle.keepSpace = false;
    mStyle.isLink = false;
    if (!proportionalFace.IsEmpty()) mProportionalFont.face.mString = proportionalFace.mString;
    if (!fixedFace.IsEmpty()) mFixedFont.face.mString = fixedFace.mString;
    return true;
}

bool cHTMLDocument::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case kUnknownIid:
    case kIid:
        *out = static_cast<cIHTMLDocument *>(this);
        break;
    case kMessageTargetIid:
        *out = static_cast<cIGZMessageTarget2 *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

uint32_t cHTMLDocument::Release()
{
    if (mRefCount == 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

void cHTMLDocument::SetURL(const cRZString &url)
{
    if (mURL) {
        mURL->mString = url.mString;
    } else {
        mURL = new cRZString(url);
    }
    SetBaseURL(url);
}

bool cHTMLDocument::SetBaseURL(const cRZString &url)
{
    if (mBaseURL) {
        mBaseURL->mString = url.mString;
    } else {
        mBaseURL = new cRZString(url);
    }
    return true;
}

bool cHTMLDocument::GetBaseURL(cRZString *url)
{
    if (!mBaseURL) {
        url->mString.clear();
        return false;
    }
    url->mString = mBaseURL->mString;
    return true;
}

bool cHTMLDocument::GetUnidentified25(cRZString *url)
{
    return cHTMLDocument::GetBaseURL(url);
}

int32_t cHTMLDocument::GetFontSizes(uint32_t *sizes, int32_t count)
{
    const int32_t known = std::min(count, kFontSizeCount);
    std::copy_n(mFontSizes, known, sizes);
    if (count > known) std::fill(sizes + known, sizes + count, 0u);
    return known;
}

void cHTMLDocument::SetFontSizes(const uint32_t *sizes, int32_t count)
{
    std::copy_n(sizes, std::min(count, kFontSizeCount), mFontSizes);
    mProportionalFont.size = mFontSizes[kDefaultFontSize];
    mFixedFont.size = mFontSizes[kDefaultFontSize];
}

void cHTMLDocument::GetProportionalFont(cRZString *face, uint32_t *size)
{
    face->mString = mProportionalFont.face.mString;
    *size = mProportionalFont.size;
}

void cHTMLDocument::GetFixedFont(cRZString *face, uint32_t *size)
{
    face->mString = mFixedFont.face.mString;
    *size = mFixedFont.size;
}

cHTMLAnchor *cHTMLDocument::FindAnchor(const cRZString *name)
{
    for (cHTMLAnchor *anchor : mAnchors) {
        if (anchor->mName->IsEqual(name, true)) return anchor;
    }
    return nullptr;
}

bool cHTMLDocument::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;

    delete mBody;
    mBody = nullptr;
    delete mBaseURL;
    mBaseURL = nullptr;
    delete mURL;
    mURL = nullptr;
    for (cHTMLMETA *meta : mMetas) delete meta;
    mMetas.clear();
    for (cHTMLLink *link : mLinks) delete link;
    mLinks.clear();

    mLock.Lock();
    for (auto &[url, image] : mImages) {
        if (image.image) {
            image.image->Release();
        } else {
            mWWWSystem->Cancel(image.request);
        }
    }
    mImages.clear();
    mLock.Unlock();

    if (mImageLoader) {
        mImageLoader->Release();
        mImageLoader = nullptr;
    }
    if (mWWWSystem) {
        mWWWSystem->Release();
        mWWWSystem = nullptr;
    }
    if (mWindow) {
        mWindow->Release();
        mWindow = nullptr;
    }
    if (mMessageServer.Get()) {
        mMessageServer->RemoveNotification(this, kLayoutMessage);
        mMessageServer->RemoveNotification(this, kRepaintMessage);
        mMessageServer = nullptr;
    }
    return true;
}

bool cHTMLDocument::AtComment() const
{
    return mSource.mString.compare(mPosition, kCommentBegin.size(), kCommentBegin) == 0;
}

void cHTMLDocument::SkipComment()
{
    const std::string &source = mSource.mString;
    const size_t end = source.find(kCommentEnd, mPosition + kCommentBegin.size());
    mPosition = static_cast<uint32_t>(end < source.size() ? end + kCommentEnd.size() : source.size());
}

bool cHTMLDocument::ReadText()
{
    const std::string &source = mSource.mString;
    std::string &text = mText.mString;
    text.clear();
    while (mPosition < source.size()) {
        const size_t tag = source.find('<', mPosition);
        if (tag >= source.size()) {
            text.append(source, mPosition, source.size() - mPosition);
            mPosition = mSource.Strlen();
        } else if (tag != mPosition) {
            text.append(source, mPosition, tag - mPosition);
            mPosition = static_cast<uint32_t>(tag);
        } else if (AtComment()) {
            SkipComment();
        } else {
            break;
        }
    }
    return !text.empty();
}

void cHTMLDocument::NextToken(bool skipText)
{
    if (mTokenPushedBack) {
        mTokenPushedBack = false;
        if (!skipText || mTag.id != htmltags::kText) return;
    }
    mTag.id = htmltags::kUnknown;

    // ReadText stops at a tag or at the end. (The original looks for a comment here once more, 0x98127c to 0x9812fc;
    // ReadText leaves none.)
    do {
        if (ReadText()) {
            if (!skipText) {
                mTag.id = htmltags::kText;
                return;
            }
        } else if (mPosition >= mSource.Strlen()) {
            mTag.id = htmltags::kEndOfPage;
            return;
        }
    } while (mPosition >= mSource.Strlen()); // the page's last text, passed over

    ++mPosition;
    const std::string &source = mSource.mString;
    uint32_t end = mPosition;
    while (end < source.size() && source[end] != '>') end = htmltext::NextPosition(mSource, end);
    if (end >= source.size()) return;

    mTag.name.mString.assign(source, mPosition, end - mPosition);
    mPosition = end + 1;
    htmltext::SplitTag(mTag.name, mAttributeText);
    const auto known = htmltags::Tags().find(Tag(mTag.name.ToChar()));
    if (known != htmltags::Tags().end()) mTag.id = known->id;
    ParseAttributes();
}

bool cHTMLDocument::SkipTo(TagId tag)
{
    while (mPosition < mSource.Strlen()) {
        NextToken(false);
        if (mTag.id == tag) return true;
    }
    return false;
}

void cHTMLDocument::SkipSpace()
{
    while (htmltext::IsSpaceAt(mSource, mPosition)) mPosition = htmltext::NextPosition(mSource, mPosition);
}

void cHTMLDocument::ParseAttributes()
{
    if (mTag.id == htmltags::kDoctype) return;

    mAttributes.clear();
    htmltext::TrimSpace(mAttributeText);
    const std::string &text = mAttributeText.mString;
    cRZString name;
    cRZString value;
    uint32_t position = 0;
    while (position < text.size()) {
        if (htmltext::IsSpaceAt(mAttributeText, position)) {
            position = htmltext::NextPosition(mAttributeText, position);
            continue;
        }

        const uint32_t nameBegin = position;
        do {
            position = htmltext::NextPosition(mAttributeText, position);
        } while (position < text.size() && IsNameCharacter(text[position]));
        name.mString.assign(text, nameBegin, position - nameBegin);
        while (htmltext::IsSpaceAt(mAttributeText, position)) {
            position = htmltext::NextPosition(mAttributeText, position);
        }

        value.mString.clear();
        if (position < text.size() && text[position] == '=') {
            ++position;
            const char quote = text[position];
            const bool isQuoted = quote == '"' || quote == '\'';
            if (isQuoted) ++position;
            const uint32_t valueBegin = position;
            uint32_t lastCharacter;
            // ORIGINAL-BUG: the first character is taken without a look, so an empty value (ALT="") runs on to the quote
            // that opens the next one, or to the end of the tag (0x983a4e, 0x983a93)
            do {
                lastCharacter = position;
                position = htmltext::NextPosition(mAttributeText, position);
            } while (position < text.size() &&
                     (isQuoted ? text[position] != quote : !htmltext::IsSpaceAt(mAttributeText, position)));
            if (isQuoted) ++position;
            // ORIGINAL-BUG: of a last character of more than one byte only the first byte is kept (0x983b0e)
            value.mString.assign(text, valueBegin, lastCharacter - valueBegin + 1);
        }

        // A lone '"' is no name. (The original strips the quotes off a quoted name here, 0x983b45, but no name with more
        // than its first character ends in one.)
        if (name.mString == "\"") continue;
        rzstring::UpperCase(name);
        mAttributes.emplace(name, value);
    }
    mAttributeText.mString.clear();
}

bool cHTMLDocument::TakeAttribute(const char *name, cRZString *value, bool remove)
{
    const auto attribute = mAttributes.find(cRZString(name));
    if (attribute == mAttributes.end()) {
        value->mString.clear();
        return false;
    }
    value->mString = attribute->second.mString;
    if (remove) mAttributes.erase(attribute);
    return true;
}

cHTMLDocument *__fastcall cHTMLDocumentAdapters::Construct(void *memory)
{
    return ::new (memory) cHTMLDocument;
}
