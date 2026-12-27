// The windows of the realtime debug display (src/gz/cGZWinDebugDisplay.h). Built /O1 as the game's.
#include "gz/cGZWinDebugDisplay.h"

#include "gz/GZCOM.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cIGZFontSys.h"
#include "gz/cIGZString.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/cGZWinToolTip.h" // GZWinDrawBufferRectOutline
#include "ui/cTSUIServiceManager.h" // AcquireFontSysService

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZWinRTDEntry_vftable=??_7cGZWinRTDEntry@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinRTDGraphEntry_vftable=??_7cGZWinRTDGraphEntry@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDebugDisplay_vftable=??_7cGZWinDebugDisplay@@6B@")

using namespace debug_display;

namespace {

constexpr uint32_t kDisplayFormat = 3;      // cGZColorType: whatever the display's is
constexpr uint32_t kFontColor = 0x8000000;  // cIGZFont::DrawText: the font's own colour
constexpr uint32_t kWhite = 0xffffffff;
constexpr uint32_t kFontSize = 11;
constexpr int32_t kScreenMargin = 260;      // what the texts leave of the screen's width

// cIGZBuffer::Lock's flags, by what is about to be done to the buffer.
constexpr uint32_t kLockFill = 0x8001;
constexpr uint32_t kLockOutline = 0x8008;
constexpr uint32_t kLockBlt = 0x8010;

constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeyR = 0x52;

// The service's messages, in the order the window asks for them.
constexpr uint32_t kDisplayMessages[] = {
    cGZRealtimeDebugDisplay::kChangedMessage,
    cGZRealtimeDebugDisplay::kShownMessage,
    cGZRealtimeDebugDisplay::kHiddenMessage,
};

// What cIGZGraphicSystem::GetGameMetrics fills in: the screen's width first.
struct GameMetrics {
    int32_t width;
    int32_t unread[7];
};

template <class T> void ReleaseAndClear(T *&held)
{
    if (!held) return;
    held->Release();
    held = nullptr;
}

void FillBuffer(cIGZBuffer *buffer, uint32_t color)
{
    if (!buffer->Lock(kLockFill)) return;
    buffer->Fill(color, nullptr);
    buffer->Unlock(kLockFill);
}

void OutlineIfAsked(cIGZBuffer *buffer, const cGZRect &area)
{
    if (!EntriesOutlined() || !buffer->Lock(kLockOutline)) return;
    GZWinDrawBufferRectOutline(buffer, &area, kWhite, 1);
    buffer->Unlock(kLockOutline);
}

// 0x9342be (one body for all three windows): the mouse's move handed to the parent, in its coordinates.
bool PassMouseMoveToParent(cGZWin *window, int32_t x, int32_t y, uint32_t keys)
{
    ifaces::cIGZWin *const parent = window->mParent;
    window->ConvertPointTo(parent, &x, &y);
    return parent->OnMouseMove(x, y, keys);
}

} // namespace

// ---- cGZWinRTDEntry ----

// 0x93408b
cGZWinRTDEntry::cGZWinRTDEntry(gz::cGZRTDEntry *entry)
    : mEntry(entry), mGraph(nullptr), mMaxWidth(0), mTextWidth(0), mFont(nullptr)
{
    if (mEntry) mEntry->AddRef();
}

// 0x93414d
cGZWinRTDEntry::~cGZWinRTDEntry() noexcept = default;

// 0x934977
bool cGZWinRTDEntry::Activate()
{
    const cRZString caption("cGZWinRTDEntry");
    SetCaption(&caption);
    SetID(0x4aab911c);
    SetActiveChain(false);
    cGZWin::Activate();
    SetID(0x8a0af5a2);

    if (!mFont) {
        ScopedRef fonts;
        AcquireFontSysService(&fonts);
        mFont = static_cast<cIGZFontSys *>(fonts.mObject)->FindFont(&mFontName, 0, kFontSize, 0, true);
        fonts.ReleaseObject();
    }
    if (!MetricsRead()) {
        MetricsRead() = true;
        ifaces::cIGZGraphicSystem *const graphics = GetGraphicSystem();
        Black() = graphics->ConvertRGBToNative(0, 0, 0);
        TextColor() = graphics->ConvertRGBToNative(8, 0xdc, 0x9a);
        GameMetrics metrics;
        GetGraphicSystem()->GetGameMetrics(&metrics);
        TextWidth() = static_cast<uint16_t>(metrics.width - kScreenMargin);
        TextHeight() = static_cast<uint16_t>(mFont->GetLineHeight(0, 0));
        GraphWidth() = TextWidth();
    }
    return true;
}

// 0x93502e
bool cGZWinRTDEntry::Teardown()
{
    ReleaseAndClear(mEntry);
    ReleaseAndClear(mGraph);
    ReleaseAndClear(mFont);
    return cGZWin::Teardown();
}

// 0x93430d
bool cGZWinRTDEntry::Draw()
{
    if (!EntriesVisible()) return true;

    const cGZRect local{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    const cGZRect area{local.left, local.top, local.left + mTextWidth, local.top + TextHeight()};
    if (const auto *const text = static_cast<const cIGZString *>(mEntry->mKey)) {
        int32_t pen[2] = {0, 0};
        if (mFont) {
            const char *const characters = text->Data();
            const uint32_t length = text->Strlen();
            const int32_t width = mFont->GetWidth(characters, length);
            if (mTargetBuffer->Lock(kLockFill)) {
                const cGZRect behind{local.left, local.top, local.left + width, local.bottom};
                mTargetBuffer->FillRect(Black(), &behind, nullptr);
                mTargetBuffer->Unlock(kLockFill);
            }
            mFont->DrawText(mTargetBuffer, local.left + 2, local.top, characters, length, TextColor(), Black(), nullptr, pen);
        }
        const int32_t textWidth = std::min(pen[0], mMaxWidth);
        if (textWidth > mTextWidth) {
            mTextWidth = textWidth;
            SetWidth(textWidth);
        }
    }
    OutlineIfAsked(mTargetBuffer, area);
    Invalidate();
    return true;
}

// 0x9342b3
bool cGZWinRTDEntry::OnKeyDown(uint32_t key, uint32_t modifiers) { return mParent->OnKeyDown(key, modifiers); }

bool cGZWinRTDEntry::OnMouseMove(int32_t x, int32_t y, uint32_t keys) { return PassMouseMoveToParent(this, x, y, keys); }

// ---- cGZWinRTDGraphEntry ----

// 0x9340da
cGZWinRTDGraphEntry::cGZWinRTDGraphEntry(gz::cGZRTDValueEntry *entry) : cGZWinRTDEntry(entry), mValueEntry(entry)
{
    mValueEntry->AddRef();
    GraphColors()[0] = 0;
}

// 0x934173
cGZWinRTDGraphEntry::~cGZWinRTDGraphEntry() noexcept = default;

// 0x934aab
bool cGZWinRTDGraphEntry::Activate()
{
    const cRZString caption("cGZWinRTDGraphEntry");
    SetCaption(&caption);
    SetID(0x4aab912c);
    SetActiveChain(true);
    cGZWin::Activate();
    return true;
}

// 0x93507b. ORIGINAL-BUG: goes past cGZWinRTDEntry::Teardown, so the entry's first reference and the graph's buffer leak each
// time a graph's window is closed.
bool cGZWinRTDGraphEntry::Teardown()
{
    ReleaseAndClear(mValueEntry);
    return cGZWin::Teardown();
}

// 0x9344aa
bool cGZWinRTDGraphEntry::Draw()
{
    if (!EntriesVisible()) return true;

    if (GraphColors()[0] == 0) {
        static constexpr uint8_t kColors[kGraphColorCount][3] = {
            {0x4d, 0xa4, 0x17}, {0xe2, 0xda, 0x34}, {0xc6, 0x20, 0x1c}, {0x00, 0x00, 0x7f},
            {0x3f, 0x00, 0x7f}, {0x00, 0x3f, 0x7f}, {0x7f, 0x00, 0x3f}, {0x7f, 0x3f, 0x00},
            {0x00, 0x3f, 0x7f}, {0x00, 0x7f, 0x3f}, {0xff, 0x00, 0xff}, {0xff, 0xff, 0x00},
            {0x00, 0xff, 0xff}, {0x00, 0xff, 0xff}, {0x00, 0xff, 0xff}, {0x00, 0xff, 0xff},
        };
        ifaces::cIGZGraphicSystem *const graphics = GetGraphicSystem();
        for (uint32_t i = 0; i < kGraphColorCount; ++i)
            GraphColors()[i] = graphics->ConvertRGBToNative(kColors[i][0], kColors[i][1], kColors[i][2]);
    }
    if (!mGraph) CreateGraph();
    if (mValueEntry->KeepChangedValues()) DrawGraph();

    const int32_t bottom = mGraph->GetHeight() + GetTop();
    const int32_t right = mGraph->GetWidth() + GetLeft();
    const cGZRect destination{GetLeft(), GetTop(), right, bottom};
    if (mTargetBuffer->Lock(kLockBlt)) {
        mTargetBuffer->Blt(mGraph, mGraph->GetBoundsPtr(), &destination, nullptr);
        mTargetBuffer->Unlock(kLockBlt);
    }
    OutlineIfAsked(mTargetBuffer, cGZRect{mArea[0], mArea[1], mArea[2], mArea[3]});
    Invalidate();
    return true;
}

void cGZWinRTDGraphEntry::CreateGraph()
{
    GetGraphicSystem()->CreateBuffer(&mGraph);
    mGraph->Init(GraphWidth(), GraphHeight(), kDisplayFormat, ColorFormatBits(kDisplayFormat));
    SetArea(GetLeft(), GetTop(), GetLeft() + GraphWidth(), GetTop() + GraphHeight());
    FillBuffer(mGraph, Black());
}

void cGZWinRTDGraphEntry::DrawGraph()
{
    if (mGraph->Lock(kLockFill)) {
        mGraph->Fill(Black(), nullptr);
        cGZRect bar{0, 0, 0, GetHeight()};
        // DEVIATION(ub-fix): 0x934762 takes the colours of a 17th value and on from what lies behind the table.
        for (uint32_t i = 0; i < mValueEntry->mValueCount; ++i) {
            bar.left = bar.right;
            bar.right = std::min(bar.left + static_cast<int32_t>(mValueEntry->mValues[i]), GetRight());
            mGraph->FillRect(GraphColors()[i % kGraphColorCount], &bar, nullptr);
        }
        mGraph->Unlock(kLockFill);
    }
    const auto *const text = static_cast<const cIGZString *>(mValueEntry->mKey);
    if (text && mFont)
        mFont->DrawText(mGraph, 0, 0, text->Data(), text->Strlen(), kFontColor, kFontColor, nullptr, nullptr);
}

// ---- cGZWinDebugDisplay ----

// 0x92f627
cGZWinDebugDisplay *__cdecl cGZWinDebugDisplay::Create() { return new (std::nothrow) cGZWinDebugDisplay; }

// 0x934027
cGZWinDebugDisplay::cGZWinDebugDisplay()
    : mShown(false), mGrowsUp(true), mDisplay(nullptr), mGraphWidth(TextWidth()), mFontName("Arial, Arial MT")
{
}

// 0x934108: no Teardown here (cGZWin's own destructor runs cGZWin's), so the window is to be torn down before.
cGZWinDebugDisplay::~cGZWinDebugDisplay() noexcept = default;

void cGZWinDebugDisplay::SetGraphWidth(int32_t width) { mGraphWidth = width; }

void cGZWinDebugDisplay::SetFontName(const cRZString &name) { mFontName.Copy(name); }

// 0x9341e4
bool cGZWinDebugDisplay::DoMessage(cGZMessage *message)
{
    switch (message->mId) {
    case cGZRealtimeDebugDisplay::kChangedMessage:
        UpdateEntries();
        if (mDisplay->IsVisible())
            Show();
        else
            HideDisplay();
        return true;
    case cGZRealtimeDebugDisplay::kShownMessage:
        Show();
        return true;
    case cGZRealtimeDebugDisplay::kHiddenMessage:
        HideDisplay();
        return true;
    default:
        return mParent && mParent->DoMessage(message);
    }
}

void cGZWinDebugDisplay::Show()
{
    mShown = true;
    EntriesVisible() = true;
    SetVisible(1);
    BringToFront();
}

void cGZWinDebugDisplay::HideDisplay()
{
    mShown = false;
    EntriesVisible() = false;
    Hide();
}

// 0x9348c4
bool cGZWinDebugDisplay::Activate()
{
    const cRZString caption("cGZWinDebugDisplay");
    SetCaption(&caption);
    SetID(kWindowId);

    mDisplay = static_cast<cGZRealtimeDebugDisplay *>(GetCachedRealtimeDebugDisplay());
    if (mDisplay) mDisplay->AddRef();

    ScopedRef holder;
    AcquireMessageServer(&holder);
    auto *const server = As<ifaces::cIGZMessageServer>(holder.mObject);
    for (const uint32_t id : kDisplayMessages) server->AddNotification(this, id);
    const bool activated = cGZWin::Activate();
    holder.ReleaseObject();
    return activated;
}

// 0x934f8d
bool cGZWinDebugDisplay::Teardown()
{
    ScopedRef holder;
    AcquireMessageServer(&holder);
    auto *const server = As<ifaces::cIGZMessageServer>(holder.mObject);
    for (const uint32_t id : kDisplayMessages) server->RemoveNotification(this, id);

    for (cGZWinRTDEntry *const window : mEntries) {
        if (!window) continue;
        window->Teardown();
        window->Release();
    }
    mEntries.clear();
    ReleaseAndClear(mDisplay);
    const bool tornDown = cGZWin::Teardown();
    holder.ReleaseObject();
    return tornDown;
}

// 0x934f6f
void cGZWinDebugDisplay::SetVisible(uint32_t visible)
{
    UpdateEntries();
    BringToFront();
    cGZWin::SetVisible(visible);
}

// 0x9342ee
bool cGZWinDebugDisplay::Draw()
{
    if (mShown) {
        BringToFront();
        Invalidate();
    }
    return true;
}

// 0x934284
bool cGZWinDebugDisplay::OnKeyDown(uint32_t key, uint32_t /*modifiers*/)
{
    switch (key) {
    case kKeyEscape:
        Hide();
        return true;
    case kKeyR:
        EntriesOutlined() = !EntriesOutlined();
        return true;
    default:
        return false;
    }
}

bool cGZWinDebugDisplay::OnMouseMove(int32_t x, int32_t y, uint32_t keys) { return PassMouseMoveToParent(this, x, y, keys); }

cGZWinRTDEntry *cGZWinDebugDisplay::FindWindow(const gz::cGZRTDEntry *entry)
{
    for (cGZWinRTDEntry *const window : mEntries) {
        if (window->mEntry == entry) return window;
    }
    return nullptr;
}

cGZWinRTDEntry *cGZWinDebugDisplay::FindOrphan()
{
    const std::list<gz::cGZRTDEntry *> &entries = mDisplay->mEntries;
    for (cGZWinRTDEntry *const window : mEntries) {
        if (std::find(entries.begin(), entries.end(), window->mEntry) == entries.end()) return window;
    }
    return nullptr;
}

void cGZWinDebugDisplay::ChangeHeight(int32_t change)
{
    if (mGrowsUp)
        SetArea(GetLeft(), GetTop() - change, GetRight(), GetBottom());
    else
        SetArea(GetLeft(), GetTop(), GetRight(), GetBottom() + change);
}

// 0x934b0f
void cGZWinDebugDisplay::UpdateEntries()
{
    int32_t bottom = 0; // of the entries placed so far
    const auto growToEntries = [&] {
        if (bottom > GetHeight()) ChangeHeight(bottom - GetHeight());
    };

    for (gz::cGZRTDEntry *const entry : mDisplay->mEntries) {
        if (cGZWinRTDEntry *const window = FindWindow(entry)) {
            const int32_t height = window->GetHeight();
            window->MoveTo(0, bottom);
            bottom += height;
            growToEntries();
            continue;
        }

        cGZWinRTDEntry *window;
        int32_t width, height;
        if (entry->mKind == 0) {
            window = new cGZWinRTDEntry(entry);
            window->AddRef();
            window->mMaxWidth = mGraphWidth;
            width = mGraphWidth;
            height = TextHeight();
        } else if (entry->mKind == 1) {
            window = new cGZWinRTDGraphEntry(static_cast<gz::cGZRTDValueEntry *>(entry));
            window->AddRef();
            width = GraphWidth();
            height = GraphHeight();
        } else {
            continue; // the entries of AddEntry2 are not drawn
        }
        window->SetArea(0, bottom, width, bottom + height);
        bottom += height;
        growToEntries();
        window->SetFontName(mFontName);
        InsertChild(As<ifaces::cIGZWin>(window));
        mEntries.push_back(window);
    }

    while (cGZWinRTDEntry *const window = FindOrphan()) {
        mEntries.remove(window);
        RemoveChild(As<ifaces::cIGZWin>(window));
        window->Teardown();
        window->Release();
    }
    if (bottom < GetHeight()) ChangeHeight(bottom - GetHeight());
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cGZWinDebugDisplayAdapters;

cGZWinDebugDisplay *__fastcall Adapters::Construct(void *memory, void *) { return ::new (memory) cGZWinDebugDisplay; }
void __fastcall Adapters::SetGrowsUp(Self *self, void *, bool growsUp) { self->Self::SetGrowsUp(growsUp); }
void __fastcall Adapters::SetGraphWidth(Self *self, void *, int32_t width) { self->SetGraphWidth(width); }
void __fastcall Adapters::SetFontName(Self *self, void *, const cRZString *name) { self->SetFontName(*name); }
