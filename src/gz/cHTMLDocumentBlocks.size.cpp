// The parser of an HTML page (cHTMLDocument), the tags that take lines of their own: headings, paragraphs, lists and forms.
#include "gz/cHTMLDocument.h"

#include "gz/HTMLElements.h"
#include "gz/HTMLText.h"
#include "gz/cHTMLIMG.h"

using htmltags::BlockTags;
using htmltags::InlineTags;
using htmltags::TagId;
using htmltext::HorizontalAlignment;

bool cHTMLDocument::ParseHeading(cHTMLContainerElement *parent)
{
    static constexpr uint32_t kSizes[] = {40, 32, 28, 24, 20, 16}; // of H1 to H6
    const TagId tag = mTag.id;
    auto *const heading = new cHTMLHeading;
    PushStyle();
    mStyle.useDocumentFont = kHeadingFont;
    mStyle.size = kSizes[(tag - htmltags::kH1) / 2];
    mStyle.flags = kBold;
    ParseFlowContent(heading);
    ReachEnd(static_cast<TagId>(tag + 1));
    PopStyle();
    AddUnlessEmpty(heading, parent);
    return true;
}

// --- lists ---------------------------------------------------------------------------------------------------------

bool cHTMLDocument::ParseList(cHTMLContainerElement *parent)
{
    switch (mTag.id) {
    case htmltags::kUL: return ParseUnorderedList(parent);
    case htmltags::kOL: return ParseOrderedList(parent);
    default: return false;
    }
}

bool cHTMLDocument::ParseListContent(cHTMLContainerElement *list, bool isNumbered, TagId end)
{
    // What the last tag in the list said; the ones before it do not count.
    bool isWellFormed = true;
    int32_t number = 1;
    for (;;) {
        NextToken(false);
        if (mTag.id == htmltags::kLI) {
            isWellFormed = ParseListItem(list, isNumbered ? number++ : kBulleted);
        } else if (BlockTags().contains(mTag.id)) {
            isWellFormed = ParseBlock(list);
        } else if (InlineTags().contains(mTag.id)) {
            isWellFormed = ParseInline(list);
        } else {
            break;
        }
    }
    ReachEnd(end);
    return isWellFormed;
}

bool cHTMLDocument::ParseOrderedList(cHTMLContainerElement *parent)
{
    auto *const list = new cHTMLList(cHTMLElement::kOrderedList, mOrderedLists++);
    if (ParseListContent(list, true, htmltags::kOLEnd)) return AddUnlessEmpty(list, parent);
    Discard(list);
    return false;
}

bool cHTMLDocument::ParseUnorderedList(cHTMLContainerElement *parent)
{
    auto *const list = new cHTMLList(cHTMLElement::kUnorderedList, mUnorderedLists++);
    if (ParseListContent(list, false, htmltags::kULEnd)) return AddUnlessEmpty(list, parent);
    Discard(list);
    return false;
}

bool cHTMLDocument::ParseListItem(cHTMLContainerElement *parent, int32_t number)
{
    auto *const item = new cHTMLListItem;
    parent->AddChild(item);
    if (number < 0) {
        if (cHTMLIMG *const bullet = MakeBullet(kDisc)) item->AddChild(bullet);
    } else {
        cRZString label;
        label.Sprintf("%3d. ", number);
        AddText(label, item);
    }
    // What follows is the item's, not the indent's: it only says where the lines start from here on.
    item->AddChild(new cHTMLListItemHangingIndent);
    ParseFlowContent(item);
    LeaveUnless(htmltags::kLIEnd);
    return true;
}

bool cHTMLDocument::ParseDefinitionList(cHTMLContainerElement *parent)
{
    auto *const list = new cHTMLContainerElement(cHTMLElement::kDefinitionList);
    for (;;) {
        NextToken(true);
        if (mTag.id == htmltags::kDT) {
            ParseDefinitionTerm(list);
        } else if (mTag.id == htmltags::kDD) {
            ParseDefinition(list);
        } else if (BlockTags().contains(mTag.id)) {
            ParseBlock(list);
        } else {
            break;
        }
    }
    if (!ReachEnd(htmltags::kDLEnd)) {
        Discard(list);
        return false;
    }
    AddUnlessEmpty(list, parent);
    return true;
}

template <class DefinitionPart> bool cHTMLDocument::ParseDefinitionPart(cHTMLContainerElement *parent, TagId end)
{
    auto *const part = new DefinitionPart;
    bool isWellFormed = true;
    NextToken(false);
    while (isWellFormed && InlineTags().contains(mTag.id)) {
        isWellFormed = ParseInline(part);
        NextToken(false);
    }
    LeaveUnless(end);
    if (isWellFormed) {
        parent->AddChild(part);
    } else {
        Discard(part);
    }
    return isWellFormed;
}

bool cHTMLDocument::ParseDefinitionTerm(cHTMLContainerElement *parent)
{
    return ParseDefinitionPart<cHTMLDT>(parent, htmltags::kDTEnd);
}

bool cHTMLDocument::ParseDefinition(cHTMLContainerElement *parent)
{
    return ParseDefinitionPart<cHTMLDD>(parent, htmltags::kDDEnd);
}

// --- paragraphs and the like ---------------------------------------------------------------------------------------

bool cHTMLDocument::ParseParagraph(cHTMLContainerElement *parent)
{
    auto *const paragraph = new cHTMLP;
    ParseInlineContent(paragraph);
    LeaveUnless(htmltags::kPEnd);
    parent->AddChild(paragraph);
    return true;
}

bool cHTMLDocument::ParsePreformatted(cHTMLContainerElement *parent)
{
    PushStyle();
    mStyle.useDocumentFont = kFixedFont;
    mStyle.keepSpace = true;
    ParseInlineContent(parent);
    ReachEnd(htmltags::kPreEnd);
    PopStyle();
    return true;
}

bool cHTMLDocument::ParseDIV(cHTMLContainerElement *parent)
{
    HorizontalAlignment alignment = mAlignment;
    cRZString text;
    if (TakeAttribute("ALIGN", &text, true)) alignment = htmltext::ParseHorizontalAlignment(text);
    return ParseDivision(parent, htmltags::kDivEnd, alignment);
}

bool cHTMLDocument::ParseCenter(cHTMLContainerElement *parent)
{
    return ParseDivision(parent, htmltags::kCenterEnd, HorizontalAlignment::kCenter);
}

bool cHTMLDocument::ParseDivision(cHTMLContainerElement *parent, TagId end, HorizontalAlignment alignment)
{
    auto *const division = new cHTMLDIV;
    parent->AddChild(division);
    PushAlignment(alignment);
    ParseFlowContent(division);
    ReachEnd(end);
    PopAlignment();
    return true;
}

bool cHTMLDocument::ParseBlockQuote(cHTMLContainerElement *parent)
{
    auto *const quotation = new cHTMLBlockQuote;
    ParseFlowContent(quotation);
    ReachEnd(htmltags::kBlockQuoteEnd);
    AddUnlessEmpty(quotation, parent);
    return true;
}

bool cHTMLDocument::ParseRule(cHTMLContainerElement *parent)
{
    auto *const rule = new cHTMLHR;
    parent->AddChild(rule);
    cRZString text;
    uint32_t number;
    if (TakeAttribute("ALIGN", &text, true)) rule->mAlignment = htmltext::ParseAlignment(text);
    if (TakeAttribute("SIZE", &text, true)) {
        htmltext::ParseNumber(text, &number);
        rule->mSize = static_cast<int32_t>(number);
    }
    if (TakeAttribute("WIDTH", &text, true)) {
        const size_t percent = text.mString.find('%');
        if (percent != std::string::npos) {
            rule->mIsPercent = true;
            text.mString.erase(percent);
        }
        htmltext::ParseNumber(text, &number);
        rule->mWidth = static_cast<int32_t>(number);
    }
    return true;
}

bool cHTMLDocument::ParseForm(cHTMLContainerElement *parent)
{
    auto *const form = new cHTMLFORM;
    for (NextToken(false); htmltags::FlowTags().contains(mTag.id); NextToken(false)) {
        if (mTag.id == htmltags::kForm) {
            SkipTo(htmltags::kFormEnd); // a form in a form
        } else {
            ParseFlow(form);
        }
    }
    ReachEnd(htmltags::kFormEnd);
    AddUnlessEmpty(form, parent);
    return true;
}
