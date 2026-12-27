#include "ui/cTSWinPersonHead.h"

// 0x5c2af8
void cTSWinPersonHead::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cTSWinSceneDBShape::SetArea(left, top, right, bottom);
    FrameShapeZoom(mZoomScale, 0.0f);
}
