// cTSUIPauseIndicator (src/ui/cTSUIPauseIndicator.h). The game built this code with /O1 (the 0x77* UI objects); so does ours.
#include "ui/cTSUIPauseIndicator.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWin.h"

#include <bit>
#include <new>

namespace {

// The window as the hand-written interface sees it (the script hands the windows out as plain counted objects).
cIGZWin *AsWin(cIGZUnknown *window) { return reinterpret_cast<cIGZWin *>(window); }
ifaces::cIGZWin *AsView(cIGZWin *window) { return reinterpret_cast<ifaces::cIGZWin *>(window); }

} // namespace

cTSUIPauseIndicator::~cTSUIPauseIndicator() = default; // every counted member lets go, the button first, the first window last

bool cTSUIPauseIndicator::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr || riid != kIid) return false;
    *out = static_cast<cITSUIPauseIndicator *>(this);
    AddRef();
    return true;
}

uint32_t cTSUIPauseIndicator::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSUIPauseIndicator::Load()
{
    if (mLoaded) return true;
    cRZAutoRefCount<cIGZScriptableControlSet> script;
    if (LoadUIScript(kScriptId, nullptr, nullptr, script.AsOut(), true)) {
        for (int i = 0; i < kWindowCount; ++i) mWindows[i].Assign(AsWin(script->FindWindowById(kFirstWindowId + i)));
        // The pieces leave the script's own window; the parent they are attached to takes them in.
        for (WindowRef &window : mWindows) {
            if (window && window->GetParent()) reinterpret_cast<cIGZWin *>(window->GetParent())->RemoveChild(AsView(window.Get()));
        }
        script->SetOwnsWindows(false);
        mHandler.Assign(new (std::nothrow) cTSUIPauseButtonHandler);
        if (mWindows[0]) mWindows[0]->QueryInterface(cIGZWinBtn::kIID, mButton.AsPPVoid());
        mLoaded = true;
    }
    return mLoaded;
}

bool cTSUIPauseIndicator::Shutdown()
{
    if (mLoaded) {
        Detach();
        for (WindowRef &window : mWindows) window.Assign(nullptr);
        mButton.Assign(nullptr);
        mHandler.Assign(nullptr);
        mLoaded = false;
    }
    return true;
}

bool cTSUIPauseIndicator::Attach(cIGZWin *parent)
{
    if (parent == nullptr || !mLoaded) return false;
    mParent.Assign(parent);
    for (WindowRef &window : mWindows) {
        if (window) parent->InsertChild(AsView(window.Get()));
    }
    for (WindowRef &window : mWindows) {
        if (window) window->BringToFront();
    }
    Layout(parent->GetAreaPtr());
    if (mButton && mHandler) mButton->GetWindow()->SetUserData(std::bit_cast<uint32_t>(mHandler.Get()));
    return true;
}

bool cTSUIPauseIndicator::Detach()
{
    if (mParent && mLoaded) {
        SetVisible(false);
        for (WindowRef &window : mWindows) {
            if (window) mParent->RemoveChild(AsView(window.Get()));
        }
        mParent.Assign(nullptr);
    }
    return true;
}

bool cTSUIPauseIndicator::SetVisible(bool visible)
{
    if (!mLoaded) return true;
    for (WindowRef &window : mWindows) {
        if (!window) continue;
        if (visible)
            window->SetVisible(1);
        else
            window->Hide();
    }
    return true;
}

bool cTSUIPauseIndicator::Layout(const int32_t *area)
{
    if (!mParent || !mLoaded) return true;
    const int32_t left = area[0];
    const int32_t top = area[1];
    const int32_t width = area[2] - area[0];
    const int32_t height = area[3] - area[1];
    cIGZWin *const topLeft = mWindows[0].Get();
    cIGZWin *const topStrip = mWindows[1].Get();
    cIGZWin *const topRight = mWindows[2].Get();
    cIGZWin *const leftStrip = mWindows[3].Get();
    cIGZWin *const rightStrip = mWindows[4].Get();
    cIGZWin *const bottomLeft = mWindows[5].Get();
    cIGZWin *const bottomStrip = mWindows[6].Get();
    cIGZWin *const bottomRight = mWindows[7].Get();

    // The pieces and the one pixel between them need this much room.
    int32_t neededWidth = 0;
    if (topLeft && topRight) {
        neededWidth = topRight->GetWidth() + 1;
        neededWidth += topLeft->GetWidth();
    }
    int32_t neededHeight = 0;
    if (topLeft && bottomLeft) {
        neededHeight = bottomLeft->GetHeight() + 1;
        neededHeight += topLeft->GetHeight();
    }
    if (width < neededWidth || height < neededHeight) return true;

    // The corner pieces.
    if (topLeft) topLeft->MoveTo(left, top);
    if (topRight) topRight->MoveTo(width - topRight->GetWidth(), top);
    if (bottomLeft) bottomLeft->MoveTo(left, height - bottomLeft->GetHeight());
    if (bottomRight) {
        const int32_t y = height - bottomRight->GetHeight();
        bottomRight->MoveTo(width - bottomRight->GetWidth(), y);
    }
    // The strips stretch between them.
    // (Each strip reads its near piece's edge before the far piece's.)
    if (topStrip && topLeft && topRight) {
        const int32_t from = topLeft->GetRight();
        topStrip->SetWidth(topRight->GetLeft() - from);
        topStrip->MoveTo(topLeft->GetRight(), top);
    }
    if (leftStrip && topLeft && bottomLeft) {
        const int32_t from = topLeft->GetBottom();
        leftStrip->SetHeight(bottomLeft->GetTop() - from);
        leftStrip->MoveTo(left, topLeft->GetBottom());
    }
    if (rightStrip && topRight && bottomRight) {
        const int32_t from = topRight->GetBottom();
        rightStrip->SetHeight(bottomRight->GetTop() - from);
        const int32_t y = topRight->GetBottom();
        rightStrip->MoveTo(width - rightStrip->GetWidth(), y);
    }
    if (bottomStrip && bottomLeft && bottomRight) {
        const int32_t from = bottomLeft->GetRight();
        bottomStrip->SetWidth(bottomRight->GetLeft() - from);
        const int32_t y = height - bottomStrip->GetHeight();
        bottomStrip->MoveTo(bottomLeft->GetRight(), y);
    }
    return true;
}

void cTSUIPauseIndicator::SetState(uint32_t state)
{
    mState = state;
    if (mButton) mButton->GetWindow()->SetFlag(2, state == 1);
}

cTSUIPauseIndicator *__fastcall cTSUIPauseIndicatorAdapters::Construct(void *memory)
{
    return ::new (memory) cTSUIPauseIndicator();
}
