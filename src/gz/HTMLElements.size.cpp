#include "gz/HTMLElements.h"

#include "gz/cGZWinHTML.h"
#include "gz/cHTMLDocument.h"
#include "gz/cHTMLLayout.h"

#include <algorithm>
#include <ctime>

using htmltext::Alignment;
using htmltext::HorizontalAlignment;

namespace {

constexpr int32_t kIndent = 20;         // of lists and quotations
constexpr int32_t kQuotationGap = 12;   // above and below
constexpr int32_t kParagraphGap = 6;
constexpr int32_t kRuleMargin = 5;      // of an HR, on every side
constexpr uint32_t kLockForLines = 0x8004;
constexpr uint32_t kBlinkPeriod = 1000; // milliseconds
constexpr uint32_t kBlinkHidden = 500;

} // namespace

// --- cHTMLContainerElement -----------------------------------------------------------------------------------------

cHTMLContainerElement::cHTMLContainerElement(Kind kind) : cHTMLElement(kind) {}

cHTMLContainerElement::~cHTMLContainerElement()
{
    for (cHTMLElement *child : mChildren) delete child;
}

void cHTMLContainerElement::AddChild(cHTMLElement *child)
{
    mChildren.push_back(child);
}

void cHTMLContainerElement::ListChildren(std::vector<cHTMLElement *> *children)
{
    *children = mChildren;
}

void cHTMLContainerElement::LayoutChildren(cHTMLLayout *layout)
{
    mHasBounds = false;
    for (cHTMLElement *child : mChildren) child->Layout(layout);
}

void cHTMLContainerElement::DrawChildren(cHTMLLayout *layout)
{
    for (cHTMLElement *child : mChildren) {
        if (child->IsVisible(layout)) child->Draw(layout);
    }
}

void cHTMLContainerElement::FinishChildren()
{
    for (cHTMLElement *child : mChildren) {
        child->FinishLayout();
        if (child->mLaidOut) AddBounds(child->mBounds);
    }
    mLaidOut = true;
}

void cHTMLContainerElement::LayoutLines(cHTMLLayout *layout)
{
    layout->Flush(true);
    LayoutChildren(layout);
    layout->Flush(true);
}

void cHTMLContainerElement::LayoutIndented(cHTMLLayout *layout)
{
    layout->Flush(true);
    layout->PushIndent(layout->mLeft + kIndent);
    layout->mX = layout->mLeft;
    LayoutChildren(layout);
    layout->Flush(true);
    layout->PopIndent();
}

void cHTMLContainerElement::DrawBlock(cHTMLLayout *layout)
{
    if (!mLaidOut) Layout(layout);
    DrawChildren(layout);
}

void cHTMLContainerElement::Layout(cHTMLLayout *layout)
{
    LayoutChildren(layout);
}

void cHTMLContainerElement::FinishLayout()
{
    FinishChildren();
}

void cHTMLContainerElement::Draw(cHTMLLayout *layout)
{
    DrawChildren(layout);
}

int32_t cHTMLContainerElement::HitTest(cHTMLElement **hit, int32_t x, int32_t y)
{
    if (!mBounds.Contains(x, y)) return 0;
    for (cHTMLElement *child : mChildren) {
        const int32_t answer = child->HitTest(hit, x, y);
        if (answer == 2) return 2;
        if (answer == 1) {
            *hit = this;
            return AcceptsHits() ? 2 : 1;
        }
    }
    return 0;
}

void cHTMLContainerElement::SetLinkColor(uint32_t color)
{
    for (cHTMLElement *child : mChildren) child->SetLinkColor(color);
}

// --- cHTMLBODY -----------------------------------------------------------------------------------------------------

cHTMLBODY::cHTMLBODY(uint32_t linkColor, uint32_t visitedColor, uint32_t activeColor)
    : cHTMLContainerElement(kBody), mLinkColor(linkColor), mVisitedColor(visitedColor), mActiveColor(activeColor),
      mSource(nullptr), mHasFixedBackground(false)
{
}

cHTMLBODY::~cHTMLBODY() noexcept
{
    if (mSource) mSource->CancelImage(this);
}

void cHTMLBODY::Layout(cHTMLLayout *layout)
{
    layout->Reset();
    LayoutChildren(layout);
    layout->Flush(true);
}

bool cHTMLBODY::SetImage(cIGZBuffer *image, const cRZString *, uint32_t)
{
    mImage = image;
    // ORIGINAL-BUG: 0x989469 keeps mSource, unlike the other elements with an image, so the destructor still cancels it.
    return false;
}

void cHTMLBODY::SetBackgroundColor(const uint32_t &color)
{
    mBackgroundColor = std::make_unique<uint32_t>(color);
}

void cHTMLBODY::SetLinkColorText(const cRZString &text)
{
    mLinkColor = htmltext::ParseNativeColor(text);
}

void cHTMLBODY::SetVisitedColorText(const cRZString &text)
{
    mVisitedColor = htmltext::ParseNativeColor(text);
}

void cHTMLBODY::SetActiveColorText(const cRZString &text)
{
    mActiveColor = htmltext::ParseNativeColor(text);
}

// --- cHTMLAnchor ---------------------------------------------------------------------------------------------------

cHTMLAnchor::cHTMLAnchor() : cHTMLContainerElement(kAnchor) {}

cHTMLAnchor::~cHTMLAnchor() noexcept {}

bool cHTMLAnchor::AcceptsHits()
{
    return mHref.Get() || mURL.Get();
}

void cHTMLMAP::SetName(const cRZString &text)
{
    mName = std::make_unique<cRZString>(text);
}

void cHTMLAnchor::ShowActive(cHTMLLayout *layout)
{
    cIHTMLDocument *const document = layout->mDocument;
    const cHTMLBODY *const body = document->GetBody();
    SetLinkColor(body ? body->mActiveColor : document->GetActiveLinkColor());
    document->PostRepaint();
}

void cHTMLAnchor::ShowVisited(cHTMLLayout *layout)
{
    cIHTMLDocument *const document = layout->mDocument;
    const cHTMLBODY *const body = document->GetBody();
    SetLinkColor(body ? body->mVisitedColor : document->GetVisitedLinkColor());
    document->PostRepaint();
}

// --- Blocks of text ------------------------------------------------------------------------------------------------

void cHTMLP::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);
    layout->EndLine(kParagraphGap);
    LayoutLines(layout);
    layout->EndLine(kParagraphGap);
}

void cHTMLBlockQuote::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);
    layout->EndLine(kQuotationGap);
    LayoutIndented(layout);
    layout->EndLine(kQuotationGap);
}

void cHTMLListItem::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);
    layout->PushIndent(layout->mLeft); // what a hanging indent changes ends with the item
    LayoutChildren(layout);
    layout->Flush(true);
    layout->PopIndent();
}

void cHTMLListItemHangingIndent::Layout(cHTMLLayout *layout)
{
    layout->HangIndent();
}

void cHTMLBLINK::Draw(cHTMLLayout *layout)
{
    if (static_cast<uint32_t>(std::clock()) % kBlinkPeriod > kBlinkHidden) DrawChildren(layout);
}

// --- cHTMLBR -------------------------------------------------------------------------------------------------------

cHTMLBR::cHTMLBR(int32_t height, int32_t ascent, HorizontalAlignment alignment)
    : cHTMLElement(kLineBreak), mHeight(height), mAscent(ascent), mAlignment(alignment)
{
}

void cHTMLBR::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);
    layout->Append(this);
}

void cHTMLBR::GetMetrics(int32_t *ascent, int32_t *height)
{
    *ascent = mAscent;
    *height = mHeight;
}

bool cHTMLBR::MeasurePart(int32_t, int32_t *width, bool)
{
    *width = 0;
    return false;
}

bool cHTMLBR::Place(cHTMLLayout *layout)
{
    const cGZRect line{layout->mX, layout->mY, layout->mX, layout->mY - 1 + mHeight};
    layout->ToDocument(&line, &mBounds);
    mLaidOut = true;
    return true;
}

// --- cHTMLHR -------------------------------------------------------------------------------------------------------

// ORIGINAL-BUG: a WIDTH in pixels is taken for a percentage too, as nothing ever clears mIsPercent (0x97e314, 0x984b9c).
cHTMLHR::cHTMLHR() : cHTMLElement(kRule), mAlignment(Alignment::kMiddle), mSize(1), mWidth(100), mIsPercent(true) {}

void cHTMLHR::Layout(cHTMLLayout *layout)
{
    layout->Flush(true);
    mSize = std::max(mSize, 1);
    mWidth = std::max(mWidth, 0);
    if (mIsPercent) mWidth = std::min(mWidth, 100);

    int32_t width = mWidth;
    if (mIsPercent) width = (layout->mRight - layout->mLeft - 2 * kRuleMargin) * mWidth / 100;
    const int32_t left = layout->mX + kRuleMargin;
    const int32_t top = layout->mY + kRuleMargin;
    const cGZRect rule{left, top, left + width, top + mSize};
    layout->ToDocument(&rule, &mBounds);
    mLaidOut = true;
    layout->EndLine(mSize + 2 * kRuleMargin);
}

void cHTMLHR::Draw(cHTMLLayout *layout)
{
    static const uint32_t light = layout->mWindow->ConvertRGBToNative(0xa0, 0xa0, 0xa0);
    static const uint32_t dark = layout->mWindow->ConvertRGBToNative(0x40, 0x40, 0x40);

    if (!mLaidOut) Layout(layout);
    cIGZBuffer *const buffer = layout->mBuffer;
    if (!buffer->Lock(kLockForLines)) return;
    cGZRect rule;
    layout->ToWindow(&mBounds, &rule);
    buffer->DrawLine(rule.left, rule.top, rule.right, rule.top, dark, 1);
    if (mSize > 1) {
        buffer->DrawLine(rule.left, rule.top, rule.left, rule.bottom, dark, 1);
        buffer->DrawLine(rule.left, rule.bottom, rule.right, rule.bottom, light, 1);
        buffer->DrawLine(rule.right, rule.top, rule.right, rule.bottom, light, 1);
    }
    buffer->Unlock(kLockForLines);
}

// --- What tells about the page -------------------------------------------------------------------------------------

cHTMLMETA::~cHTMLMETA()
{
    delete mName;
    delete mContent;
    delete mHTTPEquiv;
}

cHTMLLink::~cHTMLLink()
{
    delete mTitle;
    delete mHref;
    delete mURL;
}
