// cTSWinProcBuildPanel (src/ui/cTSWinProcBuildPanel.h): its life, the messages and commands it is sent, and the roof angle's
// controls. cTSWinProcBuildPanelModes.size.cpp has what it shows and the tools it picks. Built /O1 as the game's.
#include "ui/cTSWinProcBuildPanel.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/ChildWindows.h"
#include "ui/NeighborhoodPreviewParts.h" // IsChildEnabled
#include "ui/VacationDialogParts.h"      // TableText
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcCollectionsCatalog.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName

#include <cctype>
#include <cmath>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcBuildPanel_Constructor=??0cTSWinProcBuildPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBuildPanel_Destructor=??1cTSWinProcBuildPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildPanel_vftable=??_7cTSWinProcBuildPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildPanel_face_vftable=??_7cTSWinProcBuildPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildPanel_build_vftable=??_7cTSWinProcBuildPanel@@6BcITSWinProcBuildPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBuildPanel_target_vftable=??_7cTSWinProcBuildPanel@@6BcIGZMessageTarget2@@@")

using Window = ifaces::cIGZWin;
using Panel = cTSWinProcBuildPanel;

namespace {

constexpr uint32_t kMessageTarget2Iid = 0x452294aa;

// The game's messages. Most are for the keys that stand for one of the panel's buttons.
enum Message : uint32_t {
    kMsgUndoChanged = 0x98,
    kMsgSelectObjectKey = 0x2cede590,
    kMsgEyedropperKey = 0x0cede592,
    kMsgSledgehammerKey = 0x91a3ecc5,
    kMsgObjectDesignKey = 0xccede8da,
    kMsgObjectForSaleKey = 0x109a8d0e,
    kMsgDayAndNightKey = 0x2cee011e,
    kMsgTopDownViewKey = 0x2cee0269,
    kMsgCeilingViewKey = 0x2cee0270,
    // A user tool wants to be picked: data 1 its class, data 2 the guid of the object, or the name or id of anything else it
    // places; the unknown the object the player pointed at.
    kMsgPickTool = 0xac4dffc4,
};

// The commands of the buttons and the grids.
enum Command : uint32_t {
    kCommandButtonClicked = 0x287259f6,
    kCommandButtonToggled = 0x287259f7, // param3 whether it is on now
    kCommandProductSelected = 0x0977cae0, // param2 the product
    kCommandGridResized = 0x8c73179e,
};

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kImageGroup = 0x499db772;

// cIGZWin::SetFlag
constexpr uint32_t kFlagEnabled = 2;
constexpr uint32_t kFlagBlended = 4;       // cGZWin::kFlagBlended

// The collections' types (nTSCASCore's bins).
constexpr uint32_t kHomeCollections = 0x100;
constexpr uint32_t kCommunityCollections = 0x400;

// The roof angle's controls. The slider counts from the smallest angle.
constexpr uint32_t kAngleSliderId = 0x1008;
constexpr uint32_t kAngleEditId = 0x2002;
constexpr uint32_t kAngleEditPlace = 5; // the picture the text goes beside
constexpr int32_t kMinAngle = 15;
constexpr int32_t kMaxAngle = 75;
constexpr int32_t kDefaultAngle = 45;
constexpr float kRadiansPerDegree = 0.017453292f;
constexpr int32_t kEnterKey = 0xd;

// The question before a lot is flattened.
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint16_t kDialogTexts = 0x99;
constexpr uint16_t kFlattenLotText = 0xc;
constexpr uint32_t kYesNoDialog = 0x30003;
constexpr uint32_t kAnsweredNo = 0x53018149;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cRZAutoRefCount<cIGZMessage2Standard> NewMessage()
{
    cRZAutoRefCount<cIGZMessage2Standard> message;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cGZMessageServer2::kStandardMessageClsid, cIGZMessage2Standard::kIid,
                                                      message.AsPPVoid())))
        message = nullptr;
    return message;
}

cRZString AngleText(int32_t angle)
{
    cRZString text;
    text.Sprintf("%i", angle);
    return text;
}

// Only of ASCII: some locales take the bytes above it for digits too.
bool IsDigit(char c) { return c >= 0 && std::isdigit(static_cast<unsigned char>(c)) != 0; }

} // namespace

// ---- its life --------------------------------------------------------------------------------------------------------

cTSWinProcBuildPanel::cTSWinProcBuildPanel()
{
    for (uint32_t id : {kMsgSelectObjectKey, kMsgEyedropperKey, kMsgObjectDesignKey, kMsgObjectForSaleKey, kMsgDayAndNightKey,
                        kMsgTopDownViewKey, kMsgCeilingViewKey, kMsgPickTool, kMsgUndoChanged, kMsgSledgehammerKey})
        mMessageIds.insert(id);
}

cTSWinProcBuildPanel::~cTSWinProcBuildPanel() noexcept {}

cITSWinProcBuildPanel *cTSWinProcBuildPanel::Create() { return new cTSWinProcBuildPanel; }

bool cTSWinProcBuildPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcBuildPanel::kIID) {
        *ppv = static_cast<cITSWinProcBuildPanel *>(this);
    } else if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// Hands `visit` each field that the control panel's state keeps, with its key there.
template <class Visit> void cTSWinProcBuildPanel::ForEachRemembered(Visit visit)
{
    visit(0x8db06c6a, mPage);
    visit(0x8db06c6b, mCategory);
    visit(0x8db06c6c, mKind);
    visit(0x8db06c6d, mTerrainKind);
    visit(0x8db06c6e, mGardenKind);
    visit(0x8db06c6f, mDoorKind);
    visit(0x8db06c61, mWallCoveringKind);
    visit(0x8db06c62, mFloorKind);
    visit(0x8db06c63, mRoofKind);
    visit(0x8db06c64, mMiscellaneousKind);
    visit(0x8db06c65, mStairsKind);
    visit(0x8db06c66, mTerrainBrushSize);
    visit(0x8db06c67, mTerrainPaintSize);
    visit(0x8db06c68, mWaterBrushSize);
    visit(0x8db06c69, mWallKind);
}

bool cTSWinProcBuildPanel::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message)) return false;
    if (!PanelWindow()) return false;
    mMessageIds.AddNotifications(this, nullptr);

    mCatalog = new cTSWinProcCatalog;
    AttachChildWinProc(As<cIGZWin>(window), kCatalogWindow, mCatalog.Get());
    mCollections = new cTSWinProcCollectionsCatalog;
    AttachChildWinProc(As<cIGZWin>(PanelWindow()), kCollectionsWindow, mCollections.Get());
    if (Toolbar()) mUndoManager = Toolbar()->GetUndoManager();

    PanelWindow()->GetChildInterface(kUndoButton, cIGZWinBtn::kIID, mUndoButton.AsPPVoid());
    PanelWindow()->GetChildInterface(kRedoButton, cIGZWinBtn::kIID, mRedoButton.AsPPVoid());
    const auto find = [this](uint32_t id, cRZAutoRefCount<Window> &child) {
        PanelWindow()->GetChildInterfaceRecursive(id, kWindowIid, child.AsPPVoid());
    };
    find(kMiddle, mMiddle);
    find(kEnd, mEnd);
    find(kToolsStart, mToolsStart);
    find(kPlainStart, mPlainStart);
    find(kCollectionsStart, mCollectionsStart);
    find(kBusinessMiddle, mBusinessMiddle);
    find(kBusinessEnd, mBusinessEnd);
    find(kBusinessToolsStart, mBusinessToolsStart);
    find(kBusinessPlainStart, mBusinessPlainStart);
    find(kBusinessCollectionsStart, mBusinessCollectionsStart);
    MakeRoofAngleControls();

    if (cITSUCPState *const state = Toolbar()->GetControlPanelState()) {
        ForEachRemembered([state](uint32_t key, auto &field) {
            auto value = static_cast<int32_t>(field);
            state->GetSint32(key, &value);
            field = static_cast<std::remove_reference_t<decltype(field)>>(value);
        });
    }
    return true;
}

bool cTSWinProcBuildPanel::OnGenMessage6(Window *window, WindowMessage *message)
{
    if (cITSUCPState *const state = Toolbar()->GetControlPanelState())
        ForEachRemembered([state](uint32_t key, auto field) { state->SetSint32(key, static_cast<int32_t>(field)); });
    mMessageIds.RemoveNotifications(this, nullptr);
    mCatalog = nullptr;
    mCollections = nullptr;
    mAngleSlider = nullptr; // but not its text, which goes with the panel
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

void cTSWinProcBuildPanel::UnidentifiedPanel3()
{
    mIsForCommunityLot = false;
    if (cITSGlobals *const globals = TSGlobals()) {
        auto *const states = As<cITSGameStateController>(globals->GetGameStateController());
        mIsForCommunityLot = states && (states->IsCommunityLot() || states->IsHotelLot());
    }
    if (mCatalog) mCatalog->SetIsForCommunityLot(mIsForCommunityLot);
    if (mCollections) mCollections->SetTypeMask(mIsForCommunityLot ? kCommunityCollections : kHomeCollections);
}

void cTSWinProcBuildPanel::UnidentifiedPanel4()
{
    ShowPage(mPage, true, false);
    UpdateUndoButtons();
    if (!PanelWindow() || !Toolbar()) return;
    PressButton(kTopDownViewButton, Toolbar()->IsBuildMode());
    PressButton(kCeilingViewButton, Toolbar()->IsCeilingMode());
}

void cTSWinProcBuildPanel::UpdateUndoButtons()
{
    if (!mUndoManager) return;
    if (mUndoButton) As<Window>(mUndoButton->GetWindow())->SetFlag(kFlagEnabled, mUndoManager->CanUndo());
    if (mRedoButton) As<Window>(mRedoButton->GetWindow())->SetFlag(kFlagEnabled, mUndoManager->CanRedo());
}

// ---- the game's messages ---------------------------------------------------------------------------------------------

bool cTSWinProcBuildPanel::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid())) return false;

    switch (data->GetType()) {
    case kMsgUndoChanged:
        UpdateUndoButtons();
        return true;
    case kMsgPickTool:
        OnToolWanted(data.Get());
        return true;
    case kMsgDayAndNightKey:
        if (Toolbar() && Toolbar()->PanelMode() == cITSMainToolbar::kBuildMode) Toolbar()->SwitchDayAndNight();
        return false;
    case kMsgSelectObjectKey:
    case kMsgEyedropperKey:
    case kMsgSledgehammerKey:
    case kMsgObjectDesignKey:
    case kMsgObjectForSaleKey:
    case kMsgTopDownViewKey:
    case kMsgCeilingViewKey:
        if (PanelWindow()->IsVisible()) OnButtonKey(data->GetType());
        return false;
    default:
        return false;
    }
}

// The keys that stand for a button only work while the panel is shown.
void cTSWinProcBuildPanel::OnButtonKey(uint32_t message)
{
    switch (message) {
    case kMsgSelectObjectKey:
        SelectTool(kSelectObject);
        break;
    case kMsgEyedropperKey:
        if (nhood_preview::IsChildEnabled(PanelWindow(), kEyedropperButton)) SelectTool(kEyedropper);
        break;
    case kMsgSledgehammerKey:
        if (nhood_preview::IsChildEnabled(PanelWindow(), kSledgehammerButton)) SelectTool(kSledgehammer);
        break;
    case kMsgObjectDesignKey:
        SelectTool(kObjectDesign);
        break;
    case kMsgObjectForSaleKey:
        if (Toolbar()->SeasonView() != 0) SelectTool(kObjectForSale);
        break;
    // The toolbar has yet to change the view.
    case kMsgTopDownViewKey:
        if (!Toolbar()) break;
        PressButton(kTopDownViewButton, !Toolbar()->IsBuildMode());
        PressButton(kCeilingViewButton, false);
        break;
    case kMsgCeilingViewKey:
        if (!Toolbar()) break;
        PressButton(kCeilingViewButton, !Toolbar()->IsCeilingMode());
        PressButton(kTopDownViewButton, false);
        break;
    default:
        break;
    }
}

// Tells the callout of a product which materials the object the player pointed at has.
void cTSWinProcBuildPanel::SendMaterialsShown(cITSObject *object)
{
    if (object->GetMaterialOverrideCount() == 0) return;
    cITSModelMaterialEntry *const first = object->GetMaterialOverrideAt(0);
    cITSModelMaterialEntry *const second = object->GetMaterialOverrideAt(1);
    if (!first && !second) return;
    cIGZMessageServer2 *const server = MessageServer();
    if (!server) return;
    const auto message = NewMessage();
    if (!message) return;
    message->SetType(cTSWinProcProductDescriptionPopup::kMsgMaterialsShown);
    if (first) message->SetVoid1(first);
    if (second) message->SetVoid2(second);
    server->MessagePost(message.Get(), false);
}

void cTSWinProcBuildPanel::OnToolWanted(cIGZMessage2Standard *message)
{
    const uint32_t tool = message->GetData1();
    uint32_t guid = message->GetData2();
    ProductKey key{message->GetVoid2()}; // FindProductKind clears the one of the two that it isn't
    cRZAutoRefCount<cITSObject> object;
    if (message->HasIGZUnknown()) message->GetIGZUnknown()->QueryInterface(cTSObject::kIidITSObject, object.AsPPVoid());

    const bool placesObject = tool == kObjectTool || tool == kFireplaceTool || tool == kElevatorTool;
    if (placesObject && guid == 0) {
        SelectTool(tool == kObjectTool ? kSelectObject : tool == kFireplaceTool ? Kind::Fireplaces : Kind::Elevators);
        return;
    }
    int32_t category = kNoCategory;
    Kind kind = kNoKind;
    if (!FindProductKind(tool, &guid, &key, &category, &kind)) return;

    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar->PanelMode() != cITSMainToolbar::kBuildMode) toolbar->SetPanelMode(cITSMainToolbar::kBuildMode, true);
    ShowPage(kToolsPage, false, false);
    ShowCategory(category, kind, key, guid);
    if (object && placesObject) SendMaterialsShown(object.Get());
}

// ---- commands --------------------------------------------------------------------------------------------------------

bool cTSWinProcBuildPanel::OnCommand(Window *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kCommandProductSelected:
        return OnProductSelected(window, message);
    case kCommandButtonClicked:
        return OnButton(window, message);
    case kCommandButtonToggled:
        return OnButtonToggled(window, message);
    case cTSWinProcCollectionsCatalog::kSelectionChanged:
        OnCollectionSelected();
        return true;
    case kCommandGridResized:
        UpdateLayout();
        return true;
    default:
        return false;
    }
}

bool cTSWinProcBuildPanel::OnProductSelected(Window *, WindowMessage *message)
{
    if (message->param2) SelectProduct(reinterpret_cast<cITSProduct *>(message->param2));
    return true;
}

// The top down view and the view of the ceilings exclude each other.
bool cTSWinProcBuildPanel::OnButtonToggled(Window *, WindowMessage *message)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return true;
    const bool isOn = message->param3 != 0;
    if (message->param2 == kTopDownViewButton) {
        toolbar->SetBuildMode(isOn);
        if (isOn) PressButton(kCeilingViewButton, false);
    } else if (message->param2 == kCeilingViewButton) {
        toolbar->SetCeilingMode(isOn);
        if (isOn) PressButton(kTopDownViewButton, false);
    }
    return true;
}

void cTSWinProcBuildPanel::FlattenLot()
{
    const vacation_ui::TableText question(kDialogTexts, kFlattenLotText, kTextGroup);
    const cRZString noTitle;
    for (uint32_t button : {0xb720u, 0xb730u, 0xb740u}) SelectButton(button, false);
    if (PanelWindow()) ShowChild(kBrushSizeControls, false);
    mCatalog->Hide();
    if (mEnd) {
        PlaceEnd(mEnd.Get(), mMiddle.Get());
        mEnd->SetVisible(true);
    }
    if (Toolbar()->ShowDialog(&question.mString, &noTitle, kYesNoDialog, 0, nullptr) != kAnsweredNo) SelectTool(kFlattenLot);
    SelectButton(kFlattenLotButton, false);
}

// ---- the roof angle --------------------------------------------------------------------------------------------------

uint32_t cTSWinProcBuildPanel::SliderTrackImage() { return 0xe9261550; }
uint32_t cTSWinProcBuildPanel::SliderThumbImage() { return 0xe9261555; }

void cTSWinProcBuildPanel::MakeRoofAngleControls()
{
    auto *const controls = static_cast<Window *>(PanelWindow()->GetChildWindowFromIDRecursive(kRoofAngleControls));
    if (!controls) return;

    controls->GetChildInterface(kAngleSliderId, cIGZWinScrollbar2::kIID, mAngleSlider.AsPPVoid());
    if (mAngleSlider) {
        cRZAutoRefCount<cIGZLegacyImage> track, thumb;
        if (ui_image::LoadUIImageResource(SliderTrackImage(), cIGZBuffer::kIid, track.AsPPVoid(), kImageGroup))
            mAngleSlider->SetContainerImage(track.Get());
        if (ui_image::LoadUIImageResource(SliderThumbImage(), cIGZBuffer::kIid, thumb.AsPPVoid(), kImageGroup))
            mAngleSlider->SetThumbImage(thumb.Get());
        As<Window>(mAngleSlider->GetWindow())->SetFlag(kFlagBlended, true);
        mAngleSlider->SetVertical(false);
        mAngleSlider->SetMaxValue(kMaxAngle - kMinAngle, true);
        mAngleSlider->SetMinValue(0, true);
        mAngleSlider->SetVisibleRange(0, true);
        mAngleSlider->SetIncrement(1);
        As<Window>(mAngleSlider->GetWindow())->SetFlag(kFlagEnabled, true);
        controls->InsertChild(mAngleSlider->GetWindow());
        controls->GetChildInterfaceRecursive(kAngleEditId, cIGZWinTextEdit::kIID, mAngleEdit.AsPPVoid());
        mAngleSlider->SetValue(kDefaultAngle - kMinAngle, false);
    }

    if (!mAngleEdit) return;
    cRZAutoRefCount<cIGZWinBitmap> place;
    controls->GetChildInterfaceRecursive(kAngleEditPlace, cIGZWinBitmap::kIID, place.AsPPVoid());
    if (!place) return;
    mAngleEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyReturn);
    mAngleEdit->SetFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    mAngleEdit->SetMaxGlyphs(2);
    auto *const edit = static_cast<Window *>(mAngleEdit->GetWindow());
    controls->InsertChild(edit);
    auto *const picture = As<Window>(place->GetWindow());
    edit->MoveTo(picture->GetRight() - picture->GetWidth(), picture->GetTop());
}

void cTSWinProcBuildPanel::ShowRoofAngleText()
{
    mAngleEdit->SetTextRaw(AngleText(mAngleSlider->Value() + kMinAngle).ToChar(), 0, false);
}

void cTSWinProcBuildPanel::UpdateRoofAngle()
{
    if (mAngleEdit) ShowRoofAngleText();
    if (!Toolbar()) return;
    const cRZAutoRefCount<cRZVariant> slope(new cRZVariant);
    const float angle = static_cast<float>(mAngleSlider->Value() + kMinAngle) * kRadiansPerDegree;
    slope->SetValFloat32(static_cast<float>(std::tan(static_cast<double>(angle))));
    Toolbar()->SelectBuildTool(kRoofAngleTool, slope.Get());
}

// Takes what isn't a digit out of the angle's text.
void cTSWinProcBuildPanel::KeepDigits()
{
    cRZString text;
    mAngleEdit->GetText(text);
    rzini::TrimBoth(text);
    // ORIGINAL-BUG: 0x632d7a goes on to the next place after it erases a character, so of two in a row the second stays.
    for (uint32_t i = 0; i < text.Strlen(); ++i)
        if (!IsDigit(text.ToChar()[i])) text.Erase(i, 1);
    mAngleEdit->SetText(&text, false);
    mAngleEdit->SetInsertIndex(text.Strlen());
}

bool cTSWinProcBuildPanel::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->id)) {
    case cGZWinScrollbar2::kNotifyValue:
        mAngleSlider->SetValue(message->param3, false);
        ShowRoofAngleText();
        break;
    case cGZWinScrollbar2::kNotifyRelease:
        UpdateRoofAngle();
        break;
    case cGZWinTextEdit::kNotifyTextChanged:
        KeepDigits();
        break;
    case cGZWinTextEdit::kNotifyKey: {
        if (message->param2 != kEnterKey) break;
        const auto typedAngle = [this] { return std::atoi(mAngleEdit->GetInitialValue()); };
        cRZString caption(*static_cast<cIGZString *>(static_cast<Window *>(mAngleEdit->GetWindow())->GetCaption()));
        rzini::TrimBoth(caption);
        if (!IsValidNonEmptyName(&caption)) break;
        if (typedAngle() > kMaxAngle) {
            mAngleEdit->SetText(&static_cast<const cIGZString &>(AngleText(kMaxAngle)), false);
        } else if (typedAngle() < kMinAngle) {
            mAngleEdit->SetText(&static_cast<const cIGZString &>(AngleText(kMinAngle)), false);
        }
        mAngleSlider->SetValue(typedAngle() - kMinAngle, false);
        UpdateRoofAngle();
        break;
    }
    default:
        break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// ---- hook adapters ---------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcBuildPanelAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Panel *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcBuildPanel::~cTSWinProcBuildPanel();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
void __fastcall Adapters::UnidentifiedPanel3(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel3();
}
void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
