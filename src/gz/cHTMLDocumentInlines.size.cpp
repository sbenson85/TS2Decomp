// The parser of an HTML page (cHTMLDocument), what stands in a line: text and the tags that say how it looks, links, images,
// maps and the controls of a form.
#include "gz/cHTMLDocument.h"

#include "gz/HTMLElements.h"
#include "gz/HTMLText.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cHTMLIMG.h"
#include "gz/cHTMLTextSegment.h"
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h" // TrimBoth

#include <algorithm>
#include <cstdio>

using htmltags::TagId;

namespace {

constexpr uint32_t kSpanFontSize = 14; // pixels
constexpr uint32_t kSpanFontSizeEnd = 0x100;

uint16_t ShortNumber(const cRZString &text)
{
    uint32_t number;
    htmltext::ParseNumber(text, &number);
    return static_cast<uint16_t>(number);
}

} // namespace

void cHTMLDocument::AddText(const cRZString &text, cHTMLContainerElement *parent)
{
    parent->AddChild(new cHTMLTextSegment(this, text, mStyle, mAlignment));
}

// --- how the text looks --------------------------------------------------------------------------------------------

bool cHTMLDocument::ParseFontStyle(cHTMLContainerElement *parent)
{
    const auto end = static_cast<TagId>(mTag.id + 1);
    PushStyle();
    switch (mTag.id) {
    case htmltags::kTT:
        mStyle.face.mString.clear();
        mStyle.useDocumentFont = kCodeFont;
        break;
    case htmltags::kI: mStyle.flags |= kItalic; break;
    case htmltags::kB: mStyle.flags |= kBold; break;
    case htmltags::kStrike: mStyle.flags |= kStruckThrough; break;
    case htmltags::kBig: mStyle.size = mFontSizes[kDefaultFontSize + 1]; break;
    case htmltags::kSmall: mStyle.size = mFontSizes[kDefaultFontSize - 1]; break;
    case htmltags::kU: mStyle.flags |= kUnderlined; break;
    case htmltags::kFont: ParseFont(); break;
    default: break;
    }
    ParseFlowContent(parent);
    const bool isClosed = ReachEnd(end);
    PopStyle();
    return isClosed;
}

void cHTMLDocument::ParseFont()
{
    cRZString text;
    if (TakeAttribute("SIZE", &text, true)) {
        const bool isLarger = htmltext::StartsWith(text, '+');
        const bool isSmaller = htmltext::StartsWith(text, '-');
        if (isLarger || isSmaller) text.mString.erase(0, 1);
        uint32_t number;
        htmltext::ParseNumber(text, &number);
        if (isLarger) number = kDefaultFontSize + number;
        if (isSmaller) number = kDefaultFontSize - number;
        // DEVIATION(ub-fix): 0x9848b3 reads outside the table for a number that is negative as a signed one ("4294967295").
        mStyle.size = mFontSizes[std::clamp(static_cast<int32_t>(number), 0, kFontSizeCount - 1)];
    }
    if (TakeAttribute("COLOR", &text, true)) {
        mStyle.color = htmltext::ParseNativeColor(text);
        mStyle.isLink = false;
    }
    if (TakeAttribute("FACE", &text, true)) {
        mStyle.face.mString = text.mString;
        mStyle.useDocumentFont = 0;
    }
}

bool cHTMLDocument::ParsePhrase(cHTMLContainerElement *parent)
{
    const auto end = static_cast<TagId>(mTag.id + 1);
    PushStyle();
    switch (mTag.id) {
    case htmltags::kEM:
    case htmltags::kDFN:
    case htmltags::kCite:
        mStyle.flags |= kItalic;
        break;
    case htmltags::kStrong: mStyle.flags |= kBold; break;
    case htmltags::kCode:
    case htmltags::kSamp:
    case htmltags::kKBD:
    case htmltags::kVar:
        mStyle.face.mString.clear();
        mStyle.useDocumentFont = kCodeFont;
        break;
    default: break; // ABBR and ACRONYM look like the text around them
    }
    ParseInlineContent(parent);
    ReachEnd(end);
    PopStyle();
    return true;
}

bool cHTMLDocument::ParseSpecial(cHTMLContainerElement *parent)
{
    switch (mTag.id) {
    case htmltags::kA: return ParseAnchor(parent);
    case htmltags::kImg: return ParseImage(parent);
    case htmltags::kObject: return SkipObject(parent);
    case htmltags::kBR: return ParseLineBreak(parent);
    case htmltags::kScript: return SkipScript();
    case htmltags::kMap: return ParseMap(parent);
    case htmltags::kQ: return SkipQ(parent);
    case htmltags::kSub: return SkipSub(parent);
    case htmltags::kSup: return SkipSup(parent);
    case htmltags::kSpan: return ParseSpan(parent);
    case htmltags::kBDO: return SkipBDO(parent);
    case htmltags::kBlink: return ParseBlink(parent);
    default: return false;
    }
}

bool cHTMLDocument::ParseSpan(cHTMLContainerElement *parent)
{
    auto *const span = new cHTMLSPAN;
    PushStyle();
    cRZString style;
    if (TakeAttribute("STYLE", &style, true)) ParseSpanStyle(style.mString);
    ParseFlowContent(span);
    const bool isClosed = ReachEnd(htmltags::kSpanEnd);
    PopStyle();
    if (!isClosed) {
        Discard(span);
        return false;
    }
    parent->AddChild(span);
    return true;
}

// "name: value; name: value"
void cHTMLDocument::ParseSpanStyle(const std::string &style)
{
    size_t begin = 0;
    while (begin < style.size()) {
        const size_t colon = style.find(':', begin);
        if (colon == std::string::npos) return;
        const size_t end = std::min(style.find(';', colon), style.size());
        cRZString name;
        name.mString.assign(style, begin, colon - begin);
        cRZString value;
        value.mString.assign(style, colon + 1, end - colon - 1);
        rzini::TrimBoth(name);
        rzstring::LowerCase(name);
        rzini::TrimBoth(value);
        rzstring::LowerCase(value);
        ApplySpanStyle(name.mString, value);
        begin = end + 1;
    }
}

void cHTMLDocument::ApplySpanStyle(const std::string &name, const cRZString &value)
{
    if (name == "color") {
        unsigned long color;
        long red;
        long green;
        long blue;
        if (std::sscanf(value.ToChar(), "#%lx", &color) == 1) {
            // ORIGINAL-BUG: not made the graphics system's as every other colour is (0x985de0)
            mStyle.color = color;
        } else if (std::sscanf(value.ToChar(), "rgb(%ld,%ld,%ld)", &red, &green, &blue) == 3) {
            mStyle.color = mGraphicSystem->ConvertRGBToNative(static_cast<uint8_t>(red), static_cast<uint8_t>(green),
                                                              static_cast<uint8_t>(blue));
        }
    } else if (name == "text-decoration") {
        if (value.mString == "none") {
            mStyle.flags &= ~kUnderlined;
        } else if (value.mString == "underline") {
            mStyle.flags |= kUnderlined;
        } else if (value.mString == "line-through") {
            mStyle.flags |= kStruckThrough;
        }
    } else if (name == "font-family") {
        mStyle.face.mString = value.mString;
        mStyle.useDocumentFont = 0;
    } else if (name == "font-size") {
        // ORIGINAL-BUG: 0x985ee8 looks for the "px" or "pt" of the size in "font-size" instead of the value, so the size is
        // never read; only one that is out of range is changed.
        if (mStyle.size == 0 || mStyle.size >= kSpanFontSizeEnd) mStyle.size = kSpanFontSize;
    }
}

bool cHTMLDocument::ParseBlink(cHTMLContainerElement *parent)
{
    auto *const blink = new cHTMLBLINK;
    ParseFlowContent(blink);
    mHasBlinkingText = true;
    if (!ReachEnd(htmltags::kBlinkEnd)) {
        Discard(blink);
        return false;
    }
    parent->AddChild(blink);
    return true;
}

// --- links, images and maps ----------------------------------------------------------------------------------------

bool cHTMLDocument::ParseAnchor(cHTMLContainerElement *parent)
{
    auto *const anchor = new cHTMLAnchor;
    cRZString text;
    const bool isLink = TakeAttribute("HREF", &text, true);
    if (isLink) {
        anchor->SetHref(text);
        if (mBaseURL) anchor->SetURL(Complete(text));
    }
    if (TakeAttribute("NAME", &text, true)) {
        anchor->SetName(text);
        mAnchors.push_back(anchor);
    }

    PushStyle();
    mStyle.isLink = true;
    if (isLink) {
        const bool isVisited = mWWWSystem && anchor->mURL && mWWWSystem->IsCached(anchor->mURL.Get());
        mStyle.color = isVisited ? mBody->mVisitedColor : mBody->mLinkColor;
        mStyle.flags |= kUnderlined;
    }
    ParseFlowContent(anchor);
    const bool isClosed = ReachEnd(htmltags::kAEnd);
    PopStyle();
    if (!isClosed) {
        Discard(anchor);
        return false;
    }
    parent->AddChild(anchor);
    return true;
}

bool cHTMLDocument::ParseImage(cHTMLContainerElement *parent)
{
    cRZString source;
    if (!TakeAttribute("SRC", &source, true)) return false;
    auto *const image = new cHTMLIMG;
    const cRZString url = Complete(source);
    cRZString text;
    if (TakeAttribute("ALT", &text, true)) image->mAltText = new cRZString(text);
    if (TakeAttribute("WIDTH", &text, true)) image->mWidth = ShortNumber(text);
    if (TakeAttribute("HEIGHT", &text, true)) image->mHeight = ShortNumber(text);
    if (TakeAttribute("ALIGN", &text, true)) image->mAlignment = htmltext::ParseAlignment(text);
    if (TakeAttribute("HSPACE", &text, true)) image->mHorizontalSpace = ShortNumber(text);
    if (TakeAttribute("VSPACE", &text, true)) image->mVerticalSpace = ShortNumber(text);
    image->mLineAlignment = mAlignment;
    parent->AddChild(image);
    RequestImage(image, &url);
    return true;
}

bool cHTMLDocument::ParseLineBreak(cHTMLContainerElement *parent)
{
    int32_t height = 1;
    int32_t ascent = 1;
    if (cIGZFont *const font = GetFont(mStyle)) {
        height = font->GetLineSpacing();
        ascent = font->GetAscent();
        font->Release();
    }
    parent->AddChild(new cHTMLBR(height, ascent, mAlignment));
    return true;
}

bool cHTMLDocument::ParseMap(cHTMLContainerElement *parent)
{
    auto *const map = new cHTMLMAP;
    cRZString text;
    if (TakeAttribute("NAME", &text, true)) map->SetName(text);

    // Either areas or blocks, whichever comes first.
    bool isWellFormed = false;
    NextToken(false);
    if (mTag.id == htmltags::kArea) {
        for (; mTag.id == htmltags::kArea; NextToken(false)) isWellFormed = ParseArea(map);
    } else {
        for (; htmltags::BlockTags().contains(mTag.id); NextToken(false)) isWellFormed = ParseBlock(map);
    }
    ReachEnd(htmltags::kMapEnd);
    if (!isWellFormed) {
        Discard(map);
        return false;
    }
    parent->AddChild(map);
    return true;
}

bool cHTMLDocument::ParseArea(cHTMLContainerElement *parent)
{
    auto *const area = new cHTMLAREA;
    cRZString shape;
    if (TakeAttribute("SHAPE", &shape, true)) {
        rzstring::UpperCase(shape);
        if (shape.mString == "DEFAULT") {
            area->mShape = cHTMLAREA::Shape::kDefault;
        } else if (shape.mString == "RECT") {
            area->mShape = cHTMLAREA::Shape::kRectangle;
        } else if (shape.mString == "CIRCLE") {
            area->mShape = cHTMLAREA::Shape::kCircle;
        } else if (shape.mString == "POLY") {
            area->mShape = cHTMLAREA::Shape::kPolygon;
        }
    }
    parent->AddChild(area);
    return true;
}

// --- the controls of a form ----------------------------------------------------------------------------------------

bool cHTMLDocument::ParseFormControl(cHTMLContainerElement *parent)
{
    switch (mTag.id) {
    case htmltags::kInput: return ParseInput(parent);
    case htmltags::kSelect: return ParseSelect(parent);
    case htmltags::kTextArea: return SkipTextArea(parent);
    case htmltags::kLabel: return SkipLabel(parent);
    case htmltags::kButton: return SkipButton(parent);
    default: return false;
    }
}

bool cHTMLDocument::ParseInput(cHTMLContainerElement *parent)
{
    parent->AddChild(new cHTMLINPUT);
    return true;
}

bool cHTMLDocument::ParseSelect(cHTMLContainerElement *parent)
{
    auto *const select = new cHTMLSELECT;
    for (;;) {
        NextToken(true);
        if (mTag.id == htmltags::kOption) {
            ParseOption(select);
        } else if (mTag.id == htmltags::kOptGroup) {
            SkipOptGroup(select);
        } else {
            break;
        }
    }
    if (!ReachEnd(htmltags::kSelectEnd)) {
        delete select;
        return false;
    }
    AddUnlessEmpty(select, parent);
    return true;
}

bool cHTMLDocument::ParseOption(cHTMLContainerElement *parent)
{
    NextToken(false);
    const bool hasText = mTag.id == htmltags::kText;
    if (hasText) {
        auto *const option = new cHTMLOPTION;
        AddText(mText, option);
        parent->AddChild(option);
    }
    // ORIGINAL-BUG: the text is still the current token here (0x9857ee), so the closing tag is left for SELECT, which does
    // not know it and stops: of options that are closed only the first is kept.
    LeaveUnless(htmltags::kOptionEnd);
    return hasText;
}
