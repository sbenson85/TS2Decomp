// cTSWinProcSimChooser (src/ui/cTSWinProcSimChooser.h). Built /O1 as the game's.
#include "ui/cTSWinProcSimChooser.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinProc.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZUnknownList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cITSUIActionQueue.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcSimChooserThumbnail.h"

#include <algorithm>
#include <cstdlib>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimChooser_vftable=??_7cTSWinProcSimChooser@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimChooser_face_vftable=??_7cTSWinProcSimChooser@@6BcITSWinProcSimChooser@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSimChooser_Constructor=??0cTSWinProcSimChooser@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimChooser_Destructor=??1cTSWinProcSimChooser@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kFirstPanel = 0xa001;
constexpr uint32_t kPropertyHost = 0x515d96dc; // the child with the measures

constexpr uint32_t kFamilyCellScript = 0x49060053;
constexpr uint32_t kOthersCellScript = 0xfeed2002;

constexpr int32_t kMinSkewerRoom = 100;

// Where a window goes, against another (cIGZWin::PlaceRelativeTo).
constexpr uint32_t kBottomToBottom = 2;
constexpr uint32_t kOnTop = 8; // its bottom at the other's top
constexpr uint32_t kLeftToLeft = 0x10;

} // namespace

cTSWinProcSimChooser::cTSWinProcSimChooser() {}

cTSWinProcSimChooser::~cTSWinProcSimChooser() noexcept {}

cITSWinProcSimChooser *__cdecl cTSWinProcSimChooser::Create() { return new (std::nothrow) cTSWinProcSimChooser; }

bool cTSWinProcSimChooser::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcSimChooser::kIid) {
        *ppv = static_cast<cITSWinProcSimChooser *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcSimChooser::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != kUpdateMessage) return cRZWinProc4::DoWinProcMessage(window, message);
    if (window->IsVisible()) Update();
    return true;
}

bool cTSWinProcSimChooser::OnGenMessage5(Window *window, WindowMessage *)
{
    if (!window) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mWindow = window;
    for (uint32_t i = 0; i < kPanelCount; ++i)
        mWindow->GetChildInterface(kFirstPanel + i, ::cIGZWin::kIid, mPanels[i].AsPPVoid());

    cTSUIPropertyTable properties;
    properties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kPropertyHost);
    ReadProperty(properties, "kThumbnailOffsetX", mCellLeft);
    ReadProperty(properties, "kThumbnailBottomMargin1", mBottomMargin[kFamily]);
    ReadProperty(properties, "kThumbnailBottomMargin2", mBottomMargin[kOthers]);
    ReadProperty(properties, "kThumbnailTopMargin1", mTopMargin[kFamily]);
    ReadProperty(properties, "kThumbnailTopMargin2", mTopMargin[kOthers]);
    ReadProperty(properties, "kSkewerCeiling1", mCeiling[kFamily]);
    ReadProperty(properties, "kSkewerCeiling2", mCeiling[kOthers]);
    ReadProperty(properties, "kOverflowCeiling", mOverflowCeiling);
    ReadProperty(properties, "kThumbnailSpacer", mCellSpacing);
    ReadProperty(properties, "kActionQGutterX", mActionQueueGutter);
    return true;
}

bool cTSWinProcSimChooser::ReadProperty(const cTSUIPropertyTable &properties, const char *key, int32_t &value)
{
    const char *const text = properties.GetText(key);
    if (!text) return false;
    value = std::atoi(text);
    return true;
}

bool cTSWinProcSimChooser::OnGenMessage6(Window *window, WindowMessage *)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    for (CellList &cells : mCells) cells.clear();
    Detach();
    mWindow = nullptr;
    mAnchor = nullptr;
    for (auto &panel : mPanels) panel = nullptr;
    return true;
}

// ---- cITSWinProcSimChooser ------------------------------------------------------------------------------------------

bool cTSWinProcSimChooser::HasOthers() { return CountCells(kOthers) != 0; }

void cTSWinProcSimChooser::Show()
{
    if (mWindow) mWindow->SetVisible(true);
}

void cTSWinProcSimChooser::Hide()
{
    if (mWindow) mWindow->Hide();
}

void cTSWinProcSimChooser::Layout()
{
    if (mWindow && mAnchor && !mWindow->IsAlignedWith(mAnchor.Get(), kBottomToBottom | kLeftToLeft)) Arrange();
}

bool cTSWinProcSimChooser::AttachTo(Window *parent)
{
    if (!mWindow || !parent || !parent->InsertChild(mWindow.Get())) return false;
    Layout();
    return true;
}

bool cTSWinProcSimChooser::Detach()
{
    auto *const parent = mWindow ? As<Window>(mWindow->GetParent()) : nullptr;
    return parent && parent->RemoveChild(mWindow.Get());
}

void cTSWinProcSimChooser::Update()
{
    PersonList sims[kRowCount];
    ListSims(sims[kFamily], sims[kOthers]);
    bool resized = false;
    for (int32_t row = 0; row < kRowCount; ++row) {
        const auto count = static_cast<uint32_t>(sims[row].size());
        if (uint32_t(CountCells(row)) != count) {
            SetCellCount(row, count);
            resized = true;
        }
        ShowSims(sims[row], mCells[row]);
    }
    if (resized) Arrange();
}

// The last of the household's first. The player directs the humans, but for those who act on their own.
bool cTSWinProcSimChooser::ListSims(PersonList &family, PersonList &others) const
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    if (!bridge) return false;
    const cRZAutoRefCount<cRZUnknownList> listed(new cRZUnknownList);
    if (!bridge->ListPersonsOnLot(listed.Get())) return false;

    for (uint32_t i = listed->Size(); i-- > 0;) {
        cRZAutoRefCount<cITSPerson> person;
        if (!listed->GetItem(i, cITSPerson::kIid, person.AsPPVoid())) continue;
        const bool directed = person->IsHuman() && !person->GetPersonFlags9EBit3() && !person->IsAutonomyForced();
        (directed ? family : others).push_back(person);
    }
    return true;
}

// ---- The cells ------------------------------------------------------------------------------------------------------

int32_t cTSWinProcSimChooser::CountCells(int32_t row) const
{
    return uint32_t(row) < kRowCount ? static_cast<int32_t>(mCells[row].size()) : 0;
}

uint32_t cTSWinProcSimChooser::GetCellScript(int32_t row) const
{
    return row == kOthers ? kOthersCellScript : kFamilyCellScript;
}

void cTSWinProcSimChooser::SetCellCount(int32_t row, uint32_t count)
{
    CellList &cells = mCells[row];
    if (cells.size() > count) cells.resize(count);
    // A cell that can't be made is left out.
    for (size_t missing = count - cells.size(); missing != 0; --missing) AddCell(row);
}

void cTSWinProcSimChooser::AddCell(int32_t row)
{
    cRZAutoRefCount<cITSWinProcSimChooserThumbnail> thumbnail;
    GZCOM()->GetClassObject(cTSWinProcSimChooserThumbnail::kClassId, cITSWinProcSimChooserThumbnail::kIid,
                            thumbnail.AsPPVoid());
    if (!thumbnail) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return;
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(GetCellScript(row), As<cIGZUnknown>(mWindow.Get()), procedure.Get(), controls.AsOut(), true)) return;
    mCells[row].push_back({controls, thumbnail});

    if (mCellHeight >= 0) return;
    if (Window *const window = thumbnail->GetWindow()) {
        mCellWidth = window->GetWidth();
        mCellHeight = window->GetHeight();
    }
}

void cTSWinProcSimChooser::ShowSims(const PersonList &persons, const CellList &cells) const
{
    uint32_t id = 1;
    auto person = persons.begin();
    // DEVIATION(ub-fix): 0x63181b goes by the Sims alone, and past the last cell when one could not be made
    for (auto cell = cells.begin(); person != persons.end() && cell != cells.end(); ++person, ++cell, ++id) {
        const auto thumbnail = cell->mThumbnail;
        if (!thumbnail) continue;
        if (Window *const window = thumbnail->GetWindow()) window->SetID(id);
        thumbnail->SetSim(person->Get());
    }
}

// ---- The layout -----------------------------------------------------------------------------------------------------

void cTSWinProcSimChooser::Arrange()
{
    if (!mWindow || !mAnchor) return;
    ArrangePanels();
    cGZPoint overflow = {-1, -1};
    NextOverflowPlace(overflow);
    PlaceCells(kFamily, overflow);
    PlaceCells(kOthers, overflow);
    mWindow->FitToChildren(false, false);

    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    if (auto *const manager = static_cast<cITSUIServiceManager *>(services.mObject)) {
        if (auto *const queue = static_cast<cITSUIActionQueue *>(manager->GetService9()))
            queue->KeepRightOf(mActionQueueGutter + mCellLeft + mPanels[kFamilyTip]->GetLeft() + mCellWidth);
    }
    mWindow->PlaceRelativeTo(mAnchor.Get(), kBottomToBottom | kLeftToLeft, 0, 0);
    services.ReleaseObject();
}

void cTSWinProcSimChooser::ArrangePanels()
{
    mPanels[kBase]->PlaceRelativeTo(mWindow.Get(), kBottomToBottom, 0, 0);
    mPanels[kFamilySkewer]->SetHeight(GetSkewerHeight(kFamily));
    mPanels[kFamilySkewer]->PlaceRelativeTo(mPanels[kBase].Get(), kOnTop, 0, 0);
    mPanels[kFamilyTip]->PlaceRelativeTo(mPanels[kFamilySkewer].Get(), kOnTop, 0, 0);

    mPanels[kOthersFoot]->PlaceRelativeTo(mPanels[kBase].Get(), kOnTop, 0, 0);
    mPanels[kOthersSkewer]->SetHeight(GetSkewerHeight(kOthers));
    mPanels[kOthersSkewer]->PlaceRelativeTo(mPanels[kOthersFoot].Get(), kOnTop, 0, 0);
    mPanels[kOthersTip]->PlaceRelativeTo(mPanels[kOthersSkewer].Get(), kOnTop, 0, 0);

    const bool hasOthers = CountCells(kOthers) != 0;
    ShowPanel(kOthersFoot, hasOthers);
    ShowPanel(kOthersSkewer, hasOthers);
    ShowPanel(kOthersTip, hasOthers);
    ShowPanel(kFamilySkewer, CountCells(kFamily) != 0);
}

int32_t cTSWinProcSimChooser::GetSkewerHeight(int32_t row)
{
    const int32_t count = CountCells(row);
    if (count == 0 || mCellHeight <= 0) return 0;

    int32_t room = mAnchor->GetScreenAreaPtr()[3];
    if (auto *const parent = As<Window>(mWindow->GetParent())) room -= parent->GetScreenAreaPtr()[1];
    if (row == kFamily) room -= mPanels[kUnidentifiedPanel2]->GetHeight();
    else room -= mPanels[kBase]->GetHeight() + mPanels[kOthersFoot]->GetHeight();
    const int32_t margins = mBottomMargin[row] + mTopMargin[row];
    room = std::max(room + mCellSpacing - mCeiling[row] - margins, kMinSkewerRoom);

    const int32_t wanted = (mCellHeight + mCellSpacing) * count - mCellSpacing + margins;
    return std::max(std::min(wanted, room), 0);
}

void cTSWinProcSimChooser::ShowPanel(uint32_t panel, bool shown)
{
    if (panel < kPanelCount && mPanels[panel]) mPanels[panel]->SetFlag(cGZWin::kFlagVisible, shown);
}

// Up the skewer of `row`; what is left over then goes to the places from `overflow` on.
void cTSWinProcSimChooser::PlaceCells(int32_t row, cGZPoint &overflow)
{
    const auto &skewer = mPanels[row == kFamily ? kFamilySkewer : kOthersSkewer];
    cGZPoint place = {mCellLeft + skewer->GetLeft(), skewer->GetBottom() - mBottomMargin[row] - mCellHeight};
    const int32_t step = mCellSpacing + mCellHeight;
    const int32_t top = skewer->GetTop() + mTopMargin[row];
    bool full = false;
    for (const Cell &cell : mCells[row]) {
        const auto thumbnail = cell.mThumbnail;
        Window *const window = thumbnail ? thumbnail->GetWindow() : nullptr;
        if (!window) continue;
        window->MoveTo(place.x, place.y);
        if (!full) {
            place.y -= step;
            full = place.y < top;
        }
        if (full) {
            place = overflow;
            NextOverflowPlace(overflow);
        }
    }
}

// The further columns are as far apart as the two skewers, the first of them past the second skewer.
void cTSWinProcSimChooser::NextOverflowPlace(cGZPoint &place)
{
    const auto &skewer = mPanels[kFamilySkewer];
    const auto columnWidth = [&] { return mPanels[kOthersSkewer]->GetLeft() - skewer->GetLeft(); };
    if (place.x < 0) {
        place.x = mCellLeft + 2 * columnWidth();
    } else {
        place.y -= mCellSpacing + mCellHeight;
        const int32_t top = mPanels[kFamilyTip]->GetTop() + mOverflowCeiling - mCeiling[kFamily] + mTopMargin[kFamily];
        if (place.y >= top) return;
        place.x += columnWidth();
    }
    place.y = skewer->GetBottom() - mBottomMargin[kFamily] - mCellHeight;
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcSimChooserAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
bool __fastcall Adapters::HasOthers(Face *face) { return static_cast<Self *>(face)->Self::HasOthers(); }
void __fastcall Adapters::Show(Face *face) { static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Hide(Face *face) { static_cast<Self *>(face)->Self::Hide(); }
void __fastcall Adapters::Layout(Face *face) { static_cast<Self *>(face)->Self::Layout(); }
void __fastcall Adapters::Update(Face *face) { static_cast<Self *>(face)->Self::Update(); }
bool __fastcall Adapters::AttachTo(Face *face, void *, Window *parent)
{
    return static_cast<Self *>(face)->Self::AttachTo(parent);
}
bool __fastcall Adapters::Detach(Face *face) { return static_cast<Self *>(face)->Self::Detach(); }
bool __fastcall Adapters::ListSims(Self *self, void *, Self::PersonList *family, Self::PersonList *others)
{
    return self->ListSims(*family, *others);
}
int32_t __fastcall Adapters::CountCells(Self *self, void *, int32_t row) { return self->CountCells(row); }
void __fastcall Adapters::SetCellCount(Self *self, void *, int32_t row, uint32_t count)
{
    self->SetCellCount(row, count);
}
uint32_t __fastcall Adapters::GetCellScript(Self *self, void *, int32_t row) { return self->GetCellScript(row); }
void __fastcall Adapters::ShowSims(Self *self, void *, Self::PersonList *persons, Self::CellList *cells)
{
    self->ShowSims(*persons, *cells);
}
void __fastcall Adapters::Arrange(Self *self) { self->Arrange(); }
void __fastcall Adapters::ArrangePanels(Self *self) { self->ArrangePanels(); }
int32_t __fastcall Adapters::GetSkewerHeight(Self *self, void *, int32_t row) { return self->GetSkewerHeight(row); }
void __fastcall Adapters::ShowPanel(Self *self, void *, uint32_t panel, bool shown) { self->ShowPanel(panel, shown); }
void __fastcall Adapters::PlaceCells(Self *self, void *, int32_t row, cGZPoint *overflow)
{
    self->PlaceCells(row, *overflow);
}
void __fastcall Adapters::NextOverflowPlace(Self *self, void *, cGZPoint *place) { self->NextOverflowPlace(*place); }
bool __fastcall Adapters::ReadProperty(cTSUIPropertyTable *properties, void *, const char *key, int32_t *value)
{
    return Self::ReadProperty(*properties, key, *value);
}
