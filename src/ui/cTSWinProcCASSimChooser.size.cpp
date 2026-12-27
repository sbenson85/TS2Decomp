// cTSWinProcCASSimChooser (src/ui/cTSWinProcCASSimChooser.h). Built /O1 as the game's.
#include "ui/cTSWinProcCASSimChooser.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZUnknownList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcCASSimChooserHead.h"

#include <algorithm>
#include <iterator>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCASSimChooser_vftable=??_7cTSWinProcCASSimChooser@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCASSimChooser_face_vftable=??_7cTSWinProcCASSimChooser@@6BcITSWinProcCASSimChooser@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCASSimChooser_Constructor=??0cTSWinProcCASSimChooser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCASSimChooser_Destructor=??1cTSWinProcCASSimChooser@@UAE@XZ")

using Window = ifaces::cIGZWin;
using Head = cTSWinProcCASSimChooserHead;

namespace {

constexpr uint32_t kHeadScript = 0xcb980e56;

constexpr uint32_t kTopPiece = 1, kMiddlePiece = 2, kBottomPiece = 3;

// Without a top piece the heads begin this far down; each is this far from the left edge.
constexpr int32_t kTopMargin = 10;
constexpr int32_t kLeftMargin = 2;
constexpr uint32_t kMinWidth = 0x12;

constexpr uint32_t kMaxFamily = 8;

} // namespace

cTSWinProcCASSimChooser::cTSWinProcCASSimChooser() {}

cTSWinProcCASSimChooser::~cTSWinProcCASSimChooser() noexcept {}

cITSWinProcCASSimChooser *__cdecl cTSWinProcCASSimChooser::Create()
{
    return new (std::nothrow) cTSWinProcCASSimChooser;
}

bool cTSWinProcCASSimChooser::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcSimChooser::kIid || riid == cITSWinProcCASSimChooser::kIid) {
        *ppv = static_cast<cITSWinProcCASSimChooser *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcCASSimChooser::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kTopPiece, ::cIGZWin::kIid, mTop.AsPPVoid());
    mWindow->GetChildInterface(kMiddlePiece, ::cIGZWin::kIid, mMiddle.AsPPVoid());
    mWindow->GetChildInterface(kBottomPiece, ::cIGZWin::kIid, mBottom.AsPPVoid());
    mFrameHeight = 0;
    if (mTop) mFrameHeight += mTop->GetHeight();
    if (mBottom) mFrameHeight += mBottom->GetHeight();
    return true;
}

// The heads go, each cell by its destructor (0x6069a8).
bool cTSWinProcCASSimChooser::OnGenMessage6(Window *, WindowMessage *)
{
    mHeads.clear();
    Detach();
    mWindow = nullptr;
    mAnchor = nullptr;
    return true;
}

// What a head sends goes on to the parent of the window, the editor.
bool cTSWinProcCASSimChooser::OnCommand(Window *, WindowMessage *message)
{
    switch (uint32_t(message->param1)) {
    case Head::kCommandEditSim:
    case Head::kCommandNewSim:
    case Head::kCommandDeleteSim:
    case Head::kCommandMakeBaby:
    case Head::kCommandNewDog:
    case Head::kCommandNewCat: {
        auto *const parent = mWindow ? As<Window>(mWindow->GetParent()) : nullptr;
        if (!parent) return true;
        WindowMessage forwarded = *message;
        return parent->DoMessage(&forwarded);
    }
    default: return false;
    }
}

void cTSWinProcCASSimChooser::SelectSim(uint32_t guid)
{
    mSelectedGuid = guid;
    for (const HeadCell &cell : mHeads)
        if (const auto head = cell.mHead) head->SetSelected(false);
}

// ---- cITSWinProcCASSimChooser ---------------------------------------------------------------------------------------

void cTSWinProcCASSimChooser::Show()
{
    if (mWindow) mWindow->SetVisible(true);
}

void cTSWinProcCASSimChooser::Hide()
{
    if (!mWindow) return;
    mWindow->Hide();
    for (const HeadCell &cell : mHeads) {
        const auto head = cell.mHead;
        head->ShowMenu(false);
    }
}

void cTSWinProcCASSimChooser::Layout()
{
    if (!mWindow || !mAnchor) return;
    if (auto *const parent = As<Window>(mWindow->GetParent())) {
        int32_t x = mAnchor->GetScreenAreaPtr()[0];
        int32_t y = mAnchor->GetScreenAreaPtr()[1];
        parent->ScreenToWindow(&x, &y);
        mWindow->MoveTo(x, y - mWindow->GetHeight());
    }

    int32_t top = 0;
    int32_t room = mWindow->GetHeight();
    if (mTop) {
        mTop->MoveTo(0, 0);
        top = mTop->GetHeight();
        room -= top;
    }
    if (mBottom) {
        mBottom->MoveTo(0, mWindow->GetHeight() - mBottom->GetHeight());
        room -= mBottom->GetHeight();
    }
    if (!mMiddle) return; // DEVIATION(ub-fix): 0x6074c6 hides the middle piece without looking whether there is one
    if (room > 0) {
        mMiddle->SetVisible(true);
        mMiddle->SetHeight(room);
        mMiddle->MoveTo(mMiddle->GetLeft(), top);
    } else {
        mMiddle->Hide();
    }
}

void cTSWinProcCASSimChooser::Update()
{
    if (!mWindow) return;
    if (cITSGlobals *const globals = TSGlobals())
        if (auto *const bridge = static_cast<cITSUIBridge *>(globals->GetUIBridge())) ShowFamily(*bridge);
    SelectSim(mSelectedGuid);
}

// One head for each Sim, the last of the bridge's first, below the place for a new one while there is room.
void cTSWinProcCASSimChooser::ShowFamily(cITSUIBridge &bridge)
{
    const cRZAutoRefCount<cRZUnknownList> listed(new cRZUnknownList);
    const cRZAutoRefCount<cRZUnknownList> sims(new cRZUnknownList);
    bridge.ListFamilyOnLot(listed.Get());
    const uint32_t simCount = listed->Size();
    for (uint32_t i = 0; i < simCount; ++i) {
        cRZAutoRefCount<cIGZUnknown> sim;
        listed->GetItem(i, cRZString::kGZIID_cIGZUnknown, sim.AsPPVoid());
        sims->PushFront(sim.Get());
    }

    const uint32_t places = simCount < kMaxFamily ? 1 : 0; // for a new Sim
    const bool resized = mHeads.size() != simCount + places;
    if (resized) SetHeadCount(simCount + places);

    int32_t y = mTop ? mTop->GetHeight() : kTopMargin;
    uint32_t width = kMinWidth;
    uint32_t index = 0;
    for (const HeadCell &cell : mHeads) {
        const auto head = cell.mHead;
        const uint32_t position = index++;
        if (!head) continue;
        if (Window *const window = head->GetWindow()) {
            if (resized) {
                window->MoveTo(kLeftMargin, y);
                y += window->GetHeight();
                width = std::max(width, uint32_t(window->GetRight()));
            }
            window->SetID(position + 1);
        }
        if (position < places) {
            head->SetSim(nullptr);
        } else {
            cRZAutoRefCount<cITSPerson> person;
            if (sims->GetItem(position - places, cITSPerson::kIid, person.AsPPVoid())) head->SetSim(person.Get());
        }
    }
    if (!resized) return;

    if (mBottom) y += mBottom->GetHeight();
    mWindow->SetHeight(y);
    mWindow->SetWidth(width);
    if (uint32_t(mWindow->GetHeight()) < mFrameHeight) mWindow->SetHeight(mFrameHeight);
    Layout();
}

void cTSWinProcCASSimChooser::SetHeadCount(uint32_t count)
{
    if (mHeads.size() > count) mHeads.erase(std::next(mHeads.begin(), count), mHeads.end());
    // A head that can't be made is left out.
    for (size_t missing = count - mHeads.size(); missing != 0; --missing) AddHead();
}

void cTSWinProcCASSimChooser::AddHead()
{
    cRZAutoRefCount<cITSWinProcCASSimChooserHead> head;
    if (!uint8_t(GZCOM()->GetClassObject(Head::kClassId, cITSWinProcCASSimChooserHead::kIid, head.AsPPVoid()))) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!head->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (LoadUIScript(kHeadScript, As<cIGZUnknown>(mWindow.Get()), procedure.Get(), controls.AsOut(), true))
        mHeads.push_back({controls, head});
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcCASSimChooserAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SelectSim(Self *self, void *, uint32_t guid) { self->Self::SelectSim(guid); }
void __fastcall Adapters::Show(Face *face) { static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Hide(Face *face) { static_cast<Self *>(face)->Self::Hide(); }
void __fastcall Adapters::Layout(Face *face) { static_cast<Self *>(face)->Self::Layout(); }
void __fastcall Adapters::Update(Self *self) { self->Self::Update(); }
void __fastcall Adapters::DestroyHeadCell(Self::HeadCell *cell) { cell->~HeadCell(); }
