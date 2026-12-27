#include "ui/cTSWinTextLabel.h"

#include "gz/WrapInt.h"
#include "ui/cHTMLElement.h" // HTMLRect

// 0x62a640
cTSWinTextLabel::cTSWinTextLabel() = default;

// 0x62a689
cIGZUnknown *__cdecl cTSWinTextLabel::Create() { return static_cast<cIGZWinBtn *>(new cTSWinTextLabel); }

// 0x62a6c4
bool cTSWinTextLabel::ContainsScreenPoint(int32_t x, int32_t y)
{
    if (!cGZWin::ContainsScreenPoint(x, y)) return false;
    HTMLRect caption;
    caption.left = wrapint::Add(mScreenArea[0], mTextX);
    caption.top = wrapint::Add(mScreenArea[1], mTextY);
    caption.right = wrapint::Add(caption.left, mTextWidth);
    caption.bottom = wrapint::Add(caption.top, mTextHeight);
    return caption.Contains(x, y);
}
