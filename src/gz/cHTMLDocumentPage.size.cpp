// The parser of an HTML page (cHTMLDocument), the page as a whole: what kind of text it is, its HEAD and its BODY; and the
// steps the parser's functions for single tags share.
#include "gz/cHTMLDocument.h"

#include "gz/HTMLElements.h"
#include "gz/HTMLText.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "rz/StringKeyParser.h"
#include "rz/cRZHTTPUrl.h"

#include <cctype>

using htmltags::BlockTags;
using htmltags::FlowTags;
using htmltags::InlineTags;
using htmltags::TagId;
using htmltext::HorizontalAlignment;

// --- the steps the handlers share ----------------------------------------------------------------------------------

void cHTMLDocument::ParseFlowContent(cHTMLContainerElement *parent)
{
    for (NextToken(false); FlowTags().contains(mTag.id); NextToken(false)) ParseFlow(parent);
}

void cHTMLDocument::ParseInlineContent(cHTMLContainerElement *parent)
{
    for (NextToken(false); InlineTags().contains(mTag.id); NextToken(false)) ParseInline(parent);
}

bool cHTMLDocument::ReachEnd(TagId end)
{
    return mTag.id == end || SkipTo(end);
}

void cHTMLDocument::LeaveUnless(TagId end)
{
    if (mTag.id != end) mTokenPushedBack = true;
}

void cHTMLDocument::ForgetAnchors(cHTMLElement *element)
{
    std::erase(mAnchors, element);
    if (!element->IsContainer()) return;
    for (cHTMLElement *child : static_cast<cHTMLContainerElement *>(element)->mChildren) ForgetAnchors(child);
}

void cHTMLDocument::Discard(cHTMLElement *element)
{
    // DEVIATION(ub-fix): 0x9837df, and every other handler that drops what it made, leaves the anchors with a name in
    // mAnchors, where FindAnchor (0x97f027) then reads what is freed.
    ForgetAnchors(element);
    delete element;
}

bool cHTMLDocument::AddUnlessEmpty(cHTMLContainerElement *element, cHTMLContainerElement *parent)
{
    if (element->mChildren.empty()) {
        delete element;
        return false;
    }
    parent->AddChild(element);
    return true;
}

cRZString cHTMLDocument::Complete(const cRZString &url) const
{
    if (!mBaseURL) return cRZString();
    cRZURL complete;
    complete.Resolve(&url, mBaseURL);
    return complete.mText;
}

cHTMLDocument::TextStyle &cHTMLDocument::TextStyle::operator=(const TextStyle &other)
{
    face.mString = other.face.mString;
    useDocumentFont = other.useDocumentFont;
    size = other.size;
    color = other.color;
    flags = other.flags;
    keepSpace = other.keepSpace;
    isLink = other.isLink;
    return *this;
}

void cHTMLDocument::PopStyle()
{
    if (mStyles.empty()) return;
    mStyle = mStyles.back();
    mStyles.pop_back();
}

void cHTMLDocument::PushAlignment(HorizontalAlignment alignment)
{
    mAlignments.push_back(mAlignment);
    mAlignment = alignment;
}

void cHTMLDocument::PopAlignment()
{
    mAlignment = mAlignments.back();
    mAlignments.pop_back();
}

// --- the page ------------------------------------------------------------------------------------------------------

bool cHTMLDocument::SetSourceAndParse(const cRZString *source)
{
    SetSource(source);
    return Parse();
}

bool cHTMLDocument::Parse()
{
    mPosition = 0;
    ReadText();
    // ORIGINAL-BUG: a tag that the page before left for its caller is still pushed back here (0x985c47), so after a page
    // without a closing </HTML> the next one is taken for plain text.
    NextToken(false);
    switch (mTag.id) {
    case htmltags::kDoctype:
        return ParseDoctype();
    case htmltags::kHTML:
        return ParsePage();
    default:
        mText.mString.clear();
        mPosition = 0;
        return ParsePlainText();
    }
}

bool cHTMLDocument::ParseDoctype()
{
    cRZString kind(mAttributeText.mString.substr(0, 4).c_str());
    rzstring::UpperCase(kind);
    if (kind.mString != "HTML") return false;

    // ORIGINAL-BUG: 0x985aee looks through the attributes, but a DOCTYPE's text is not taken apart into any (0x9838eb), and
    // the name of an attribute has no blank in it; so no page has ever set its version or language.
    for (const auto &attribute : mAttributes) {
        cRZString name = attribute.first;
        rzstring::UpperCase(name);
        const std::string &text = name.mString;
        size_t version = text.find("DTD HTML");
        if (version == std::string::npos) continue;

        // ORIGINAL-BUG: 0x985b61 steps over the first character of what it found, not over all of it, so what it takes for
        // the version is the "TD HTML" without its digits: nothing.
        do {
            ++version;
        } while (htmltext::IsSpaceAt(name, static_cast<uint32_t>(version)));
        size_t end = version;
        while (end < text.size() && (std::isdigit(static_cast<unsigned char>(text[end])) || text[end] == '.')) ++end;
        mVersion.mString.assign(text, version, end - version);
        const size_t language = text.size() - 2;
        if (text[language - 2] == '/' && text[language - 1] == '/') mLanguage.mString.assign(text, language);
        break;
    }
    return ParseHTML();
}

bool cHTMLDocument::ParseHTML()
{
    SkipSpace();
    ReadText();
    NextToken(false);
    return mTag.id == htmltags::kHTML && ParsePage();
}

bool cHTMLDocument::ParsePlainText()
{
    // DEVIATION(ub-fix): 0x9869d2 leaves the anchors that go with the body in mAnchors, as in Discard.
    if (mBody) Discard(mBody);
    mBody = new cHTMLBODY(LinkColor(), VisitedLinkColor(), ActiveLinkColor());
    PushStyle();
    mStyle.keepSpace = true;
    AddText(mSource, mBody);
    mPosition = mSource.Strlen();
    PopStyle();
    return true;
}

bool cHTMLDocument::ParsePage()
{
    // ORIGINAL-BUG: a body from before is not deleted (0x984cf3). It stays so here: the window may still hold its elements.
    mBody = new cHTMLBODY(LinkColor(), VisitedLinkColor(), ActiveLinkColor());
    SkipSpace();
    if (mTag.id == htmltags::kHTML) NextToken(false);
    ParseHead();
    SkipSpace();
    NextToken(false);
    ParseBody();
    NextToken(true);
    LeaveUnless(htmltags::kHTMLEnd);
    return true;
}

bool cHTMLDocument::ParseHead()
{
    if (mTag.id == htmltags::kHead) NextToken(true);
    for (;; NextToken(true)) {
        switch (mTag.id) {
        case htmltags::kTitle: ParseTitle(); break;
        case htmltags::kBase: ParseBase(); break;
        case htmltags::kStyle: SkipStyle(); break;
        case htmltags::kMeta: ParseMeta(); break;
        case htmltags::kLink: ParseLink(); break;
        case htmltags::kIsIndex: break;
        case htmltags::kObject: SkipObject(nullptr); break;
        case htmltags::kScript: SkipScript(); break;
        case htmltags::kHeadEnd: return true;
        default: mTokenPushedBack = true; return true;
        }
    }
}

bool cHTMLDocument::ParseTitle()
{
    NextToken(false);
    if (mTag.id == htmltags::kText) mTitle.mString = mText.mString;
    NextToken(true);
    return mTag.id == htmltags::kTitleEnd;
}

bool cHTMLDocument::ParseBase()
{
    cRZString text;
    if (TakeAttribute("HREF", &text, true)) SetBaseURL(text);
    return true;
}

bool cHTMLDocument::ParseMeta()
{
    auto *const meta = new cHTMLMETA;
    cRZString text;
    if (TakeAttribute("NAME", &text, true)) meta->SetName(text);
    if (TakeAttribute("CONTENT", &text, true)) meta->SetContent(text);
    if (TakeAttribute("HTTP-EQUIV", &text, true)) meta->SetHTTPEquiv(text);
    if (!meta->mContent) {
        delete meta;
        return false;
    }
    mMetas.push_back(meta);
    return true;
}

bool cHTMLDocument::ParseLink()
{
    cRZString text;
    if (!TakeAttribute("HREF", &text, true)) return true;
    auto *const link = new cHTMLLink;
    link->mHref = new cRZString(text);
    if (mBaseURL) link->mURL = new cRZString(Complete(text));
    link->mIsForward = !TakeAttribute("REV", &text, true);
    if (TakeAttribute("TITLE", &text, true)) link->mTitle = new cRZString(text);
    mLinks.push_back(link);
    return true;
}

bool cHTMLDocument::SkipStyle()
{
    return SkipTo(htmltags::kStyleEnd);
}

bool cHTMLDocument::SkipScript()
{
    return SkipTo(htmltags::kScriptEnd);
}

bool cHTMLDocument::ParseBody()
{
    cRZString background;
    cRZString text;
    if (TakeAttribute("BACKGROUND", &text, true)) background.mString = Complete(text).mString;
    if (TakeAttribute("BGCOLOR", &text, true)) {
        uint32_t color = 0xff000000;
        htmltext::ParseColor(text, &color);
        mBody->SetBackgroundColor(color);
    }
    if (TakeAttribute("LINK", &text, true)) mBody->SetLinkColorText(text);
    if (TakeAttribute("ALINK", &text, true)) mBody->SetActiveColorText(text);
    if (TakeAttribute("VLINK", &text, true)) mBody->SetVisitedColorText(text);
    if (TakeAttribute("TEXT", &text, true)) {
        mStyle.color = htmltext::ParseNativeColor(text);
        mStyle.isLink = false;
    }
    if (TakeAttribute("BGPROPERTIES", &text, true)) mBody->mHasFixedBackground = true;
    if (!background.IsEmpty()) RequestImage(mBody, &background);

    // Tags that do not belong here are passed over, and </BODY> is one of them: what comes after it is shown as well.
    if (mTag.id == htmltags::kBody) NextToken(false);
    bool isWellFormed = true;
    while (isWellFormed && mTag.id != htmltags::kEndOfPage) {
        if (FlowTags().contains(mTag.id)) isWellFormed = ParseFlow(mBody);
        NextToken(false);
    }
    LeaveUnless(htmltags::kBodyEnd);
    return isWellFormed;
}

bool cHTMLDocument::ParseFlow(cHTMLContainerElement *parent)
{
    if (InlineTags().contains(mTag.id)) return ParseInline(parent);
    if (BlockTags().contains(mTag.id)) return ParseBlock(parent);
    return false;
}

bool cHTMLDocument::ParseBlock(cHTMLContainerElement *parent)
{
    switch (mTag.id) {
    case htmltags::kP: return ParseParagraph(parent);
    case htmltags::kPre: return ParsePreformatted(parent);
    case htmltags::kDL: return ParseDefinitionList(parent);
    case htmltags::kDiv: return ParseDIV(parent);
    case htmltags::kNoScript: return SkipNoScript(parent);
    case htmltags::kBlockQuote: return ParseBlockQuote(parent);
    case htmltags::kForm: return ParseForm(parent);
    case htmltags::kHR: return ParseRule(parent);
    case htmltags::kTable: return ParseTable(parent);
    case htmltags::kFieldSet: return SkipFieldSet(parent);
    case htmltags::kAddress: return SkipAddress(parent);
    case htmltags::kCenter: return ParseCenter(parent);
    case htmltags::kDir: return SkipDir(parent);
    case htmltags::kMenu: return SkipMenu(parent);
    default: break;
    }
    if (htmltags::HeadingTags().contains(mTag.id)) return ParseHeading(parent);
    if (htmltags::ListTags().contains(mTag.id)) return ParseList(parent);
    return false;
}

bool cHTMLDocument::ParseInline(cHTMLContainerElement *parent)
{
    if (mTag.id == htmltags::kText) {
        AddText(mText, parent);
        return true;
    }
    if (htmltags::FontStyleTags().contains(mTag.id)) return ParseFontStyle(parent);
    if (htmltags::PhraseTags().contains(mTag.id)) return ParsePhrase(parent);
    if (htmltags::SpecialTags().contains(mTag.id)) return ParseSpecial(parent);
    if (htmltags::FormControlTags().contains(mTag.id)) return ParseFormControl(parent);
    return false;
}
