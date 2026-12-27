// cTSMainToolbarEventSink (src/ui/cTSMainToolbarEventSink.h).
#include "ui/cTSMainToolbarEventSink.h"

#include "gz/cCanvasEvents.h"
#include "ui/cTSMainToolbar.h"

namespace {

// nGZGraphic4::cCanvasEvent's codes.
enum CanvasCode : uint32_t {
    kWindowActivated = 1,
    kWindowDeactivated = 2,
    kApplicationActivated = 5,
    kApplicationDeactivated = 6,
};

// Bits of nGZGraphic4::cCanvasSizeMoveEvent's code.
constexpr uint32_t kSizedBit = 2;
constexpr uint32_t kMaximizedBit = 4;

} // namespace

// 0x619413, with the template base's 0x618e37.
cTSMainToolbarEventSink::cTSMainToolbarEventSink() {}

// 0x61a260, with the template base's 0x61a05d; deleting: 0x61aa89.
cTSMainToolbarEventSink::~cTSMainToolbarEventSink() {}

void cTSMainToolbarEventSink::OnEvent(uint32_t type, uint32_t arg1, void *event, cIGZUnknown *source)
{
    if (type == kActivationEvent) {
        switch (static_cast<const nGZGraphic4::cCanvasEvent *>(event)->mCode) {
        case kWindowActivated: mToolbar->OnWindowActivated(true); break;
        case kWindowDeactivated: mToolbar->OnWindowActivated(false); break;
        case kApplicationActivated: mToolbar->SetApplicationActive(true); break;
        case kApplicationDeactivated: mToolbar->SetApplicationActive(false); break;
        default: break;
        }
    } else if (type == kSizeMoveEvent) {
        const uint32_t code = static_cast<const nGZGraphic4::cCanvasSizeMoveEvent *>(event)->mCode;
        const bool maximized = (code & kMaximizedBit) != 0;
        if (maximized || (code & kSizedBit) != 0) mToolbar->OnWindowSized(maximized);
    }
    Behavior::OnEvent(type, arg1, event, source);
}

bool cTSMainToolbarEventSink::OnQuery(uint32_t type, uint32_t arg1, void *data)
{
    if (mToolbar && mToolbar->PanelMode() == cITSMainToolbar::kCASMode) return true;
    return Behavior::OnQuery(type, arg1, data);
}
