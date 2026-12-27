#include "ui/cHTMLElement.h"

#include "gz/cGZWinGrid.h" // wingrid::IsRectEmpty
#include "gz/cHTMLLayout.h"

#include <algorithm>
#include <new>

// The original's HTML module keeps frame pointers (HitTest opens with `push ebp; mov ebp, esp`).
#pragma optimize("y", off)

void HTMLRect::Include(const cGZRect &rect)
{
    left = std::min(left, rect.left);
    top = std::min(top, rect.top);
    right = std::max(right, rect.right);
    bottom = std::max(bottom, rect.bottom);
}

cHTMLElement::cHTMLElement(Kind kind) : mKind(kind), mHasBounds(false), mLaidOut(false), mBounds{} {}

cHTMLElement::~cHTMLElement() {}

void cHTMLElement::AddBounds(const cGZRect &part)
{
    if (wingrid::IsRectEmpty(part)) return;
    if (mHasBounds) {
        mBounds.Include(part);
    } else {
        static_cast<cGZRect &>(mBounds) = part;
        mHasBounds = true;
    }
}

bool cHTMLElement::IsVisible(const cHTMLLayout *layout) const
{
    return layout->IsVisible(&mBounds, false);
}

int32_t cHTMLElement::HitTest(cHTMLElement **hit, int32_t x, int32_t y)
{
    if (mBounds.Contains(x, y)) {
        if (AcceptsHits()) {
            *hit = this;
            return 2;
        }
        return 1;
    }
    return 0;
}

cHTMLElement *__fastcall cHTMLElementAdapters::Construct(void *memory, void *, cHTMLElement::Kind kind)
{
    return ::new (memory) cHTMLElement(kind);
}

void __fastcall cHTMLElementAdapters::AddBounds(cHTMLElement *self, void *, const cGZRect *part)
{
    self->AddBounds(*part);
}

cHTMLElement *__fastcall cHTMLElementAdapters::DeletingDestructor(cHTMLElement *self, void *, uint32_t flags)
{
    self->cHTMLElement::~cHTMLElement();
    if (flags & 1) ::operator delete(self, sizeof(cHTMLElement));
    return self;
}

int32_t __fastcall cHTMLElementAdapters::HitTest(cHTMLElement *self, void *, cHTMLElement **hit, int32_t x, int32_t y)
{
    return self->cHTMLElement::HitTest(hit, x, y);
}
