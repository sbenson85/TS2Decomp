// The paint tools' shared objects (src/ui/PaintToolStatics.h).
#include "ui/PaintToolStatics.h"

#include <utility>

namespace {

template <class T> void ReleaseLoaded(bool &loaded, T *&object)
{
    if (!loaded) return;
    if (T *const held = std::exchange(object, nullptr)) held->Release();
    loaded = false;
}

} // namespace

bool __cdecl ReleaseTerrainPaintStatics()
{
    ReleaseLoaded(ts2_rva_10dce78, ts2_rva_10dce84);
    return true;
}

bool __cdecl ReleaseWaterStatics()
{
    ReleaseLoaded(ts2_rva_10dceb0, ts2_rva_10dcebc);
    return true;
}
