// Owned statics of cTSMainToolbar (standalone/owned_statics/README.md).
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZBuffer.h"

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----
TS2_OWNED_STATIC(bool, 10dc598){};          // the build camera has been used (ui/cTSMainToolbarInternal.h)
TS2_OWNED_STATIC(bool, 10dc599){};          // the ceiling camera has been used (ui/cTSMainToolbarInternal.h)
TS2_OWNED_STATIC(bool, 10dce78){};          // the terrain paint tool's shared object is loaded (ui/PaintToolStatics.h)
TS2_OWNED_STATIC(cIGZBuffer *, 10dce84){};  // that object: the brush's mask (ui/PaintToolStatics.h)
TS2_OWNED_STATIC(bool, 10dceb0){};          // the water tool's shared object is loaded (ui/PaintToolStatics.h)
TS2_OWNED_STATIC(cIGZBuffer *, 10dcebc){};  // that object: the brush's mask (ui/PaintToolStatics.h)
TS2_OWNED_STATIC(uint32_t, 10de54c) = 0xff8345ff; // "ui_button_ffw" sound key (ui/cTSMainToolbarInternal.h)
TS2_OWNED_STATIC(uint32_t, 10de550) = 0xffe46e9d; // "ui_button_fw" sound key
TS2_OWNED_STATIC(uint32_t, 10de554) = 0xffd51bad; // "ui_button_pause" sound key
TS2_OWNED_STATIC(uint32_t, 10de558) = 0xfffeb433; // "ui_button_play" sound key
TS2_OWNED_STATIC(uint32_t, 10de58c) = 0xff1e5104; // "ui_softwindow_open" sound key
TS2_OWNED_STATIC(uint32_t, 10de590) = 0xff2b8687; // "ui_softwindow_close" sound key
TS2_OWNED_STATIC(uint32_t, 10de594) = 0xff9de33c; // "ui_hardwindow_open" sound key
TS2_OWNED_STATIC(uint32_t, 10de598) = 0xffa660d5; // "ui_hardwindow_close" sound key
