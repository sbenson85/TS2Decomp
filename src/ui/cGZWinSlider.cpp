#include "ui/cGZWinSlider.h"

#include "gz/WrapInt.h"

// 0x95801c
void cGZWinSlider::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (!mImage) {
        cGZWin::SetArea(left, top, right, bottom);
    } else if (mOrientation == kVertical) {
        cGZWin::SetArea(left, top, wrapint::Add(left, wrapint::Sub(mImageRect[2], mImageRect[0])), bottom);
    } else if (mOrientation == kHorizontal) {
        cGZWin::SetArea(left, top, right, wrapint::Add(top, wrapint::Sub(mImageRect[3], mImageRect[1])));
    }
    UpdateTrack();
}
