#include "ui/cTSWinProcLotIntro.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cRZCursor.h" // cIGZCursorManager
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSObjectDefinition.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"  // GZCOM
#include "rz/StaticGetters2.h" // GetGameStateController, GetUIServiceManager
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSGameStateControllerParts.h" // the kinds of neighbourhoods and lots
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/ElideText.h"
#include "ui/WinGenHelpers.h"
#include "ui/cGZWinGen.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotIntro_vftable=??_7cTSWinProcLotIntro@@6BcITSWinProcTransitionScreen@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotIntro_winproc_vftable=??_7cTSWinProcLotIntro@@6BcIGZWinProc@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotIntro_target_vftable=??_7cTSWinProcLotIntro@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kOpaqueWhite = 0xffffffff;
constexpr uint32_t kTextClass = 0x592;
constexpr uint32_t kTitleFont = 0x4ca41912;
constexpr uint32_t kTextFont = 0x4ca41913;
constexpr uint32_t kWaitCursor = 0xf;

// Layout, in pixels.
constexpr int32_t kTextMargin = 16;
constexpr int32_t kWidestTitle = 0x2f8;       // in the title's own font
constexpr int32_t kScreenMargin = 0x28;       // what a title cut to the screen leaves free
constexpr int32_t kCasTitleRaise = 0x4b;      // twice how far above the centre the title of Create-a-Sim's screen is
constexpr int32_t kFamilyPictureRaise = 0x28; // how far above the centre the pictures are
constexpr int32_t kPictureRaise = 10;
constexpr int32_t kThumbnailSize = 0x140;
constexpr int32_t kFamilyPictureSize = 0x168;

constexpr uint32_t kUIScript = 0xed90cafe; // what kMsgShowScript puts over the animation

// The scripts' winflag_moveable, which windows have from the start and 0x5bece8 takes away.
constexpr uint32_t kMoveableWindowFlag = 0x100;

constexpr uint32_t kFramesPerPart = 9; // the frames of the animation that a load step may play

// After how many load steps each part of the animation is played.
constexpr uint32_t kEnd = 0xffffffff;
constexpr uint32_t kNeighborhoodSteps[] = {0, 1, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 16, kEnd};
constexpr uint32_t kLotSteps[] = {0, 3, 6, 12, 14, 15, 21, 27, 30, 32, 33, 34, 35, 36, 37, 37, kEnd};
constexpr uint32_t kNewNeighborhoodSteps[] = {0, 2, 6, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 32, kEnd};

// The animations and the pictures over them, of the group kImageGroup. The names say where they are shown.
constexpr uint32_t kImageGroup = 0x499db772;
constexpr uint32_t kFamilyLotAnimation = 0x8da3ade8;
constexpr uint32_t kEmptyLotAnimation = 0x8da3ade9;
constexpr uint32_t kOutingAnimation = 0x8da3adea; // to a community lot and other places nobody lives in
constexpr uint32_t kNeighborhoodAnimation = 0x8da3adeb;
constexpr uint32_t kCasAnimation = 0x8da3adec;
constexpr uint32_t kChooserAnimation = 0x8da3aded;

constexpr uint32_t kCasPicture = 0x8da3adf0;
constexpr uint32_t kCarPicture = 0x8da3adf1;
constexpr uint32_t kLotPicture = 0x8da3adf2;
constexpr uint32_t kNeighborhoodPicture = 0x8da3adf3;
constexpr uint32_t kChooserPicture = 0x8da3adf4;
constexpr uint32_t kUniversityCasPicture = 0x8da3adf5;
constexpr uint32_t kUniversityPicture = 0x8da3adf6;
constexpr uint32_t kNewDowntownPicture = 0x8da3adf7;
constexpr uint32_t kDowntownPicture = 0x8da3adf8;
constexpr uint32_t kDowntownTemplatePicture = 0x8da3adf9;
constexpr uint32_t kNewDowntownTemplatePicture = 0x8da3adfa;
constexpr uint32_t kVacationPicture = 0xacdc0021;
constexpr uint32_t kNewVacationPicture = 0xacdc0022;
constexpr uint32_t kWalkPicture = 0xacdc0023;
constexpr uint32_t kShuttlePicture = 0xacdc0035;
constexpr uint32_t kFlyingPicture = 0xc11f0001;

constexpr int32_t kDowntownCategory = 3; // of a template, cITSNeighborhoodInfo::GetCategory

// The types of the lots that are not on the map (TENTATIVE: the names are the players' community's).
constexpr uint32_t kSecretSocietyLotType = 4;
constexpr uint32_t kSecretVacationLotType = 6;
constexpr uint32_t kHobbyLotType = 7;
constexpr uint32_t kWitchesLotType = 10;

// The tokens in the neighbourhood's inventory that say how a family travels, by the ids of their objects.
constexpr uint32_t kWitchFlight = 0x153df2a2;    // a token without an object of its own
constexpr uint32_t kWalkingCar = 0x9327ce01;     // the invisible car that stands for a walk
constexpr uint32_t kAirportShuttle = 0x13203c11;
constexpr uint32_t kRestorableCar = 0x5424fd22;
constexpr uint32_t kFunctionField = 0x5e;        // cITSObjectDefinition::GetField
constexpr int32_t kVehicleFunction = 0x20;       // TENTATIVE: 0x5be99e asks it of everything but the restorable car

// A text of the game's string tables: of the screens' group, or of the one the families' panels use.
constexpr uint32_t kScreenGroup = 0x7f3a262a;
constexpr uint32_t kFamilyGroup = 0x7fa7dc7c;
cRZString TableText(uint16_t table, uint16_t entry, uint32_t group)
{
    cTSString text;
    text.Construct(table, entry, group, cTSString::kStringTableType);
    return cRZString(*text.AsInterface());
}
cRZString LoadingText() { return TableText(0x84, 0x10, kScreenGroup); }

template <class Control> cIGZWin *WindowOf(const cRZAutoRefCount<Control> &control)
{
    return As<cIGZWin>(control->GetWindow());
}

ifaces::cIGZWin *View(cIGZWin *window) { return As<ifaces::cIGZWin>(window); }

cIGZWin *MainWindow()
{
    return As<cIGZWin>(static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->GetMainWindow());
}

cITSGameStateController *GameState() { return static_cast<cITSGameStateController *>(GetGameStateController()); }

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cIGZFont *Font(uint32_t id)
{
    return static_cast<cIGZFont *>(static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetFont(id));
}

// A new object of the COM class; what `object` held is let go first.
template <class Interface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Interface> &object)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, object.AsPPVoid())) != 0;
}

// In the middle of a screen of this size, `raise` pixels up, before its siblings.
void PlaceInCenter(cIGZWin *window, int32_t screenWidth, int32_t screenHeight, int32_t raise)
{
    const cGZRect area = *reinterpret_cast<const cGZRect *>(window->GetAreaPtr());
    window->MoveTo((screenWidth - (area.right - area.left)) / 2, (screenHeight - (area.bottom - area.top)) / 2 - raise);
    window->BringToFront();
}

// The text a control shows, with the control as large as that needs.
void SetText(cIGZWinText *control, const cRZString &text)
{
    control->GetWindow()->SetCaption(&text);
    control->SetMargins(kTextMargin, kTextMargin);
    control->SizeToText(true, true);
}

// What the game's text makes of the family's name; a university has a text of its own.
cRZString FamilyTitle(cITSFamily *family)
{
    const bool isUniversity = cTSWinProcLotIntro::GetNeighborhoodKind() == gsc::kCollegeKind;
    const cRZString format = isUniversity ? TableText(200, 1, kFamilyGroup) : TableText(7, 4, kFamilyGroup);
    cRZString title;
    title.Sprintf(format.ToChar(), family->GetName()->ToChar());
    return title;
}

uint32_t PictureOfNeighborhood(cITSNeighborhoodInfo *info, bool isNew)
{
    const uint32_t kind = info->GetKind();
    if (kind == gsc::kCollegeKind) return kUniversityPicture;
    if (kind == gsc::kDowntownKind) return isNew ? kNewDowntownPicture : kDowntownPicture;
    if (kind == gsc::kTemplateKind && info->GetCategory() == kDowntownCategory) {
        return isNew ? kNewDowntownTemplatePicture : kDowntownTemplatePicture;
    }
    if (kind >= gsc::kFirstVacationKind && kind <= gsc::kLastVacationKind) {
        return isNew ? kNewVacationPicture : kVacationPicture;
    }
    return kNeighborhoodPicture;
}

bool IsOffTheMap(uint32_t lotType)
{
    return lotType == kSecretSocietyLotType || lotType == kSecretVacationLotType || lotType == kHobbyLotType ||
           lotType == kWitchesLotType;
}

} // namespace

// ---- life cycle ----

// 0x5be7e4
cITSWinProcTransitionScreen *__cdecl cTSWinProcLotIntro::Create() { return new cTSWinProcLotIntro; }

// 0x5be26a
cTSWinProcLotIntro::cTSWinProcLotIntro() : mStepsOfParts(kNeighborhoodSteps)
{
    mMessageIds.insert(kMsgSelectSomebody);
    mMessageIds.insert(kMsgUnidentifiedReady);
    mMessageIds.insert(kMsgDeferredStep);
    mMessageIds.insert(kMsgShowScript);
}

// 0x5be349
cTSWinProcLotIntro::~cTSWinProcLotIntro() noexcept {}

// 0x5bead8
bool cTSWinProcLotIntro::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1: // cIGZUnknown
    case cITSWinProcTransitionScreen::kIid:
        *ppv = static_cast<cITSWinProcTransitionScreen *>(this);
        break;
    case cIGZWinProc::kIid:
        *ppv = static_cast<cIGZWinProc *>(this);
        break;
    case cIGZMessageTarget2::kMessageTarget2Iid:
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
        break;
    default:
        return false;
    }
    AddRef();
    return true;
}

// 0x5beb35
uint32_t cTSWinProcLotIntro::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the window's messages ----

// 0x5be74d
bool cTSWinProcLotIntro::DoWinProcMessage(ifaces::cIGZWin *sender, WindowMessage *message)
{
    // A key that no window had a use for; 0x5be74d swallows it, cTSWinProcGameLoad (0x5c06a6) takes it for a click.
    constexpr uint32_t kUnhandledKey = 0x1b;
    if (!sender) return false;
    cIGZWin *const window = As<cIGZWin>(sender);
    switch (message->id) {
    case cGZWinGen::kPaintedMessage:
        return OnPainted(window, message);
    case cGZWinGen::kLayoutMessage:
        return Layout(window, reinterpret_cast<const int32_t *>(message->param1));
    case cGZWinGen::kAttachedMessage:
        return OnAttached(window, message);
    case cGZWinGen::kDetachedMessage:
        return OnDetached(window, message);
    case kUnhandledKey:
    case cGZWinGen::kPaintMessage: // so the window paints nothing of its own
    case cGZWinGen::kPaintFinishedMessage:
    case cGZWinGen::kActivateMessage:
    case cGZWinGen::kTeardownMessage:
        return true;
    default:
        return false;
    }
}

// 0x5c00b3
bool cTSWinProcLotIntro::OnPainted(cIGZWin *window, const WindowMessage *)
{
    cIGZDrawContext *const context = window->GetDrawContext();
    const cGZRect area = *reinterpret_cast<const cGZRect *>(window->GetLocalAreaPtr());
    context->SetColor(mBackgroundColor);
    context->FillRect(&area);
    if (!mAnimation || !mAnimation->IsPlaying()) PostDeferredStep();
    ++mTickCount;
    return true;
}

// 0x5bef0d
bool cTSWinProcLotIntro::OnAttached(cIGZWin *window, const WindowMessage *)
{
    if (!TSGlobals()) return true;
    mWindow = window;
    window->GetWinMgr()->SetFocus(window);
    auto *const cursors =
        static_cast<cIGZCursorManager *>(static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->GetCursorManager());
    window->SetCursor(cursors->GetCursor(kWaitCursor), true);
    mTitleFont = Font(kTitleFont);
    mTextFont = Font(kTextFont);
    window->SetNeedsRedraw();

    mMessageIds.AddNotifications(this, nullptr);
    GameState()->SetDeferLoadStep(true);

    SetWinGenFlag(window, cIGZWinGen::kFlagMoveable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagSizeable, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagMinMaxVisible, false);
    SetWinGenFlag(window, cIGZWinGen::kFlagNoTitleBar, true);
    SetWinGenFlag(window, cIGZWinGen::kFlagDefaultKeys, false);

    AddText(mTextAbove, mTextFont.Get());
    AddText(mTitle, mTitleFont.Get());
    AddText(mTextBelow, mTextFont.Get());
    mWidth = MainWindow()->GetWidth();
    mHeight = MainWindow()->GetHeight();

    switch (mTransition) {
    case Transition::kToLot:
        ShowToLot();
        break;
    case Transition::kToCas:
        ShowToCas();
        break;
    case Transition::kToNeighborhood:
        ShowToNeighborhood(false);
        break;
    case Transition::kMakingNeighborhood:
        ShowToNeighborhood(true);
        break;
    case Transition::kFromCas:
        ShowFromCas();
        break;
    case Transition::kToChooser:
        ShowToChooser();
        break;
    }
    return true;
}

// 0x5bfc6e
bool cTSWinProcLotIntro::OnDetached(cIGZWin *window, const WindowMessage *)
{
    GameState()->SetDeferLoadStep(false);
    mMessageIds.RemoveNotifications(this, nullptr);

    const auto destroy = [window](auto &control) {
        if (!control) return;
        window->DestroyWindow(View(WindowOf(control)));
        control = nullptr;
    };
    destroy(mTextAbove);
    destroy(mTitle);
    destroy(mTextBelow);
    destroy(mFamilyPicture);
    destroy(mPicture);
    mTitleFont = nullptr;
    mTextFont = nullptr;
    mFamily = nullptr;
    mLot = nullptr;
    destroy(mAnimation);
    return true;
}

// 0x5bfd86: the animation in the middle of the screen, the pictures a little above that. The title starts three quarters
// down the animation (or the window, without one); the lines above and below it are as close as their margins let them.
bool cTSWinProcLotIntro::Layout(cIGZWin *window, const int32_t *)
{
    mWidth = MainWindow()->GetWidth();
    mHeight = MainWindow()->GetHeight();

    cGZRect area;
    window->GetArea(&area.left);
    if (mAnimation) {
        uint32_t size[2];
        mAnimation->GetFrameSize(size);
        const int32_t width = size[0], height = size[1];
        cIGZWin *const animation = WindowOf(mAnimation);
        animation->SetSize(width, height);
        animation->MoveTo((mWidth - width) / 2, (mHeight - height) / 2);
        animation->GetArea(&area.left);
    }
    if (mFamilyPicture) PlaceInCenter(WindowOf(mFamilyPicture), mWidth, mHeight, kFamilyPictureRaise);
    if (mPicture) PlaceInCenter(WindowOf(mPicture), mWidth, mHeight, kPictureRaise);
    if (!mTitle) return false;

    const auto moveToMiddle = [this](cIGZWin *text, int32_t top) { text->MoveTo((mWidth - text->GetWidth()) / 2, top); };
    cIGZWin *const title = WindowOf(mTitle);
    title->BringToFront();
    moveToMiddle(title, static_cast<int32_t>((area.bottom - area.top) * 0.75 + area.top + kTextMargin));
    if (mTextAbove) {
        cIGZWin *const above = WindowOf(mTextAbove);
        above->BringToFront();
        moveToMiddle(above, title->GetTop() + kTextMargin - above->GetHeight());
    }
    if (mTextBelow) {
        cIGZWin *const below = WindowOf(mTextBelow);
        below->BringToFront();
        moveToMiddle(below, title->GetBottom() - kTextMargin);
    }
    return false;
}

// ---- the screens ----

// To a lot: the family that lives there with its picture, or else the lot's name and how the visitors get there.
void cTSWinProcLotIntro::ShowToLot()
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    if (!neighborhood) return;
    mLot = GameState()->GetUnidentifiedLotInfo();
    if (!mLot) return;
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());
    if (!families) return;
    mFamily = families->FindFamilyByLot(mLot->GetLotNumber());
    if (!mFamily) mFamily = families->GetFamily(GameState()->GetUnidentified5c());

    const uint32_t lotType = static_cast<cITSBaseLotInfo *>(mLot->GetBaseLotInfo())->GetLotType();
    const bool isOnVacation = static_cast<cITSNeighborhoodInfo *>(neighborhood->GetOwner())->IsKind567();
    ShowTexts(mFamily ? FamilyTitle(mFamily.Get()) : *static_cast<const cRZString *>(mLot->GetBaseName()), LoadingText(),
              cRZString());
    AddFamilyPicture();

    if (mFamily) {
        ShowPicture(kFamilyLotAnimation, 0, nullptr);
    } else if (IsOffTheMap(lotType)) {
        cRZAutoRefCount<cIGZLegacyImage> vehicle;
        GetVehiclePicture(cIGZBuffer::kIid, vehicle.AsPPVoid());
        if (mIsWalking || vehicle) {
            ShowWalk(kOutingAnimation, vehicle.Get());
        } else {
            ShowPicture(kOutingAnimation, kCarPicture, nullptr);
        }
    } else if (lotType == gsc::kCommunityLotType || lotType == gsc::kHotelLotType ||
               (lotType == gsc::kResidentialLotType && isOnVacation)) {
        if (GameState()->IsLotFlagsLocked()) {
            ShowJourney(kOutingAnimation);
        } else {
            ShowPicture(kOutingAnimation, kLotPicture, nullptr);
        }
    } else {
        ShowPicture(kEmptyLotAnimation, kLotPicture, nullptr);
    }
    mStepsOfParts = kLotSteps;
}

void cTSWinProcLotIntro::ShowToCas()
{
    uint32_t picture = kCasPicture;
    if (mTitle) {
        const bool isUniversity = GetNeighborhoodKind() == gsc::kCollegeKind;
        if (isUniversity) picture = kUniversityCasPicture;
        const cRZString title = isUniversity ? TableText(200, 2, kFamilyGroup) : TableText(7, 3, kFamilyGroup);
        cIGZWin *const window = WindowOf(mTitle);
        window->SetCaption(&title);
        mTitle->SizeToText(true, true);
        window->SetVisible(1);
        window->MoveTo((mWidth - window->GetWidth()) / 2, (mHeight - window->GetHeight() - kCasTitleRaise) / 2);
    }
    ShowPicture(kCasAnimation, picture, nullptr);
    mStepsOfParts = kLotSteps;
}

// Back from Create-a-Sim: the family that was made there, or else the neighbourhood.
void cTSWinProcLotIntro::ShowFromCas()
{
    mFamily = As<cITSFamily>(GameState()->GetCurrentFamily());
    if (mFamily) {
        const cRZString title = FamilyTitle(mFamily.Get());
        AddFamilyPicture();
        ShowTexts(title, cRZString(), cRZString());
        ShowPicture(kNeighborhoodAnimation, 0, nullptr);
        return;
    }
    cITSNeighborhoodInfo *const info = GameState()->GetUnidentifiedNeighborhoodInfo();
    if (!info) return;
    ShowTexts(*info->GetName(), LoadingText(), cRZString());
    ShowPicture(kNeighborhoodAnimation, kNeighborhoodPicture, nullptr);
}

void cTSWinProcLotIntro::ShowToNeighborhood(bool isNew)
{
    cITSNeighborhoodInfo *const info = GameState()->GetUnidentifiedNeighborhoodInfo();
    if (!info) return;
    mStepsOfParts = isNew ? kNewNeighborhoodSteps : kNeighborhoodSteps;
    const cRZString text = isNew ? TableText(0xcd, 0x13, kScreenGroup) : LoadingText();
    uint32_t picture = PictureOfNeighborhood(info, isNew);
    cRZString name(*info->GetName());
    if (info->MatchesName("Tutorial")) {
        picture = kChooserPicture;
        name = "";
    }
    ShowTexts(name, text, cRZString());

    // A family on its way there from a lot that is not its own travels back.
    LotTransitionInfo journey{};
    GameState()->GetLotTransitionInfo(&journey);
    if (journey.mActive && journey.mLotNumber != GameState()->GetUnidentifiedLotInfo()->GetLotNumber()) {
        ShowJourney(kNeighborhoodAnimation);
    } else {
        ShowPicture(kNeighborhoodAnimation, picture, nullptr);
    }
}

void cTSWinProcLotIntro::ShowToChooser()
{
    ShowTexts(TableText(0x84, 0x2c, kScreenGroup), LoadingText(), cRZString());
    ShowPicture(kChooserAnimation, kChooserPicture, nullptr);
}

// ---- their parts ----

void cTSWinProcLotIntro::AddChild(cIGZWin *child) { mWindow->InsertChild(View(child)); }

// A centred white text, hidden until ShowTexts gives it something to say.
void cTSWinProcLotIntro::AddText(cRZAutoRefCount<cIGZWinText> &text, cIGZFont *font)
{
    if (!CreateObject(kTextClass, cIGZWinText::kIID, text)) return;
    cIGZWin *const window = WindowOf(text);
    text->SetFont(font);
    text->SetColorRGB(0, kOpaqueWhite);
    window->Hide();
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    text->SetStyle(cIGZWinText::kStyleFill, false);
    text->SetAlignment(cIGZWinText::kAlignCenter);
    AddChild(window);
}

// 0x5beb69
void cTSWinProcLotIntro::ShowTexts(const cRZString &title, const cRZString &above, const cRZString &below)
{
    if (!mTitle) return;
    SetText(mTextAbove.Get(), above);
    SetText(mTitle.Get(), title);
    SetText(mTextBelow.Get(), below);

    cIGZWin *const titleWindow = WindowOf(mTitle);
    if (titleWindow->GetWidth() > kWidestTitle) {
        mTitle->SetFont(mTextFont.Get());
        cRZString cut(title);
        ui_text::ElideText(&cut, kTextFont, mWidth - kScreenMargin, mHeight, false);
        titleWindow->SetCaption(&cut);
        mTitle->SizeToText(true, true);
    }
    WindowOf(mTextAbove)->SetVisible(1);
    titleWindow->SetVisible(1);
    WindowOf(mTextBelow)->SetVisible(1);
}

// 0x5be460
void cTSWinProcLotIntro::AddFamilyPicture()
{
    if (!mFamily) return;
    const uint32_t memberCount = mFamily->CountMembers(gsc::kAllMembers);
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!services || memberCount == 0) return;
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());
    cRZAutoRefCount<cIGZLegacyImage> image;
    if (!thumbnails->GetFittedFamilyThumbnail(mFamily->GetFamilyId(), kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid,
                                              image.AsPPVoid())) {
        return;
    }
    if (!CreateObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, mFamilyPicture)) return;
    cIGZWin *const window = WindowOf(mFamilyPicture);
    window->SetSize(kFamilyPictureSize, kFamilyPictureSize);
    window->SetFlag(cGZWin::kFlagBlended, 1);
    window->SetFlag(cGZWin::kFlagBufferAlpha, 1);
    window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
    mFamilyPicture->SetImage(image.Get());
    AddChild(window);
}

// 0x5bece8
void cTSWinProcLotIntro::ShowPicture(uint32_t animationId, uint32_t imageId, cIGZLegacyImage *givenImage)
{
    CreateObject(cITSWinReiaPlayer::kClassId, cITSWinReiaPlayer::kIID, mAnimation);
    if (mAnimation) {
        const cGZPersistResourceKey key{0, kImageGroup, animationId, 0};
        const bool isThere = mAnimation->Play(&key);
        mAnimation->PlayUntil(0);
        if (isThere) {
            cIGZWin *const window = WindowOf(mAnimation);
            window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
            window->SetFlag(cGZWin::kFlagRaisable, 0);
            window->SetFlag(kMoveableWindowFlag, 0);
            AddChild(window);
        } else {
            mAnimation = nullptr;
        }
    }

    cRZAutoRefCount<cIGZLegacyImage> image(givenImage);
    if (!image && imageId != 0) {
        ui_image::LoadUIImageResource(imageId, cIGZBuffer::kIid, image.AsPPVoid(), kImageGroup);
    }
    if (image && CreateObject(cIGZWinBitmap::kClassID, cIGZWinBitmap::kIID, mPicture)) {
        mPicture->SetImage(image.Get());
        cIGZWin *const window = WindowOf(mPicture);
        window->SetFlag(cGZWin::kFlagIgnoresMouse, 1);
        window->SetFlag(cGZWin::kFlagBlended, 1);
        window->SetFlag(cGZWin::kFlagBufferAlpha, 0);
        const cGZRect bounds = *reinterpret_cast<const cGZRect *>(image->GetRect());
        window->SetSize(bounds.right - bounds.left, bounds.bottom - bounds.top);
        AddChild(window);
    }
    Layout(mWindow, nullptr);
}

// On foot, or on a broom.
void cTSWinProcLotIntro::ShowWalk(uint32_t animationId, cIGZLegacyImage *image)
{
    const uint32_t picture = mIsFlying ? kFlyingPicture : kWalkPicture;
    mIsWalking = false;
    mIsFlying = false;
    ShowPicture(animationId, picture, image);
}

void cTSWinProcLotIntro::ShowJourney(uint32_t animationId)
{
    cRZAutoRefCount<cIGZLegacyImage> vehicle;
    GetVehiclePicture(cIGZBuffer::kIid, vehicle.AsPPVoid());
    if (mIsWalking) {
        ShowWalk(animationId, vehicle.Get());
    } else if (mIsByShuttle) {
        mIsByShuttle = false;
        ShowPicture(kOutingAnimation, kShuttlePicture, nullptr);
    } else {
        ShowPicture(animationId, kCarPicture, vehicle.Get());
    }
}

// 0x5beaaf
uint32_t cTSWinProcLotIntro::GetNeighborhoodKind()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return 0;
    auto *const gameState = As<cITSGameStateController>(globals->GetGameStateController());
    if (!gameState) return 0;
    cITSNeighborhoodInfo *const info = gameState->GetNeighborhoodInfo();
    return info ? info->GetKind() : 0;
}

// 0x5be81c: a token that stands for a stored vehicle is made into an object for as long as its picture is taken.
bool cTSWinProcLotIntro::GetVehiclePicture(uint32_t iid, void **out)
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    auto *const objects = As<cIEdithObjectModule>(globals->GetObjectTable());
    if (!services || !services->GetService3() || !definitions || !objects) return false;
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());

    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    if (!neighborhood) return false;
    auto *const main = static_cast<cITSNeighborhood *>(neighborhood->GetDelegate());
    const uint32_t group = (main ? main : neighborhood)->GetPersistResource()->GetGroup();
    auto *const inventory = static_cast<cITSInventory *>(neighborhood->GetStateHelperOrDelegated());
    if (!inventory) return false;

    bool isRestorable = false; // ORIGINAL-BUG: 0x5be95b: once such a car was seen, every later token's object will do
    uint16_t number = 0;
    const cITSInventory::Iterator begin = inventory->TokensBegin(), end = inventory->TokensEnd();
    for (cITSInventory::Iterator it = begin; it != end; ++it) {
        ++number;
        cITSInventoryToken *const token = it->Get();
        if (!token) continue;
        const uint32_t guid = token->GetGuid();
        if (guid == kWitchFlight) mIsFlying = true;
        if (token->GetObjectId() == 0) continue;
        if (guid == kWalkingCar) mIsWalking = true;
        if (guid == kAirportShuttle) mIsByShuttle = true;
        if (guid == kRestorableCar) isRestorable = true;

        auto *const selector = static_cast<cITSObjectSelector *>(definitions->FindRecord(guid));
        if (!selector) continue;
        ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
        if (!definition) continue;
        if (!(definition->GetField(kFunctionField) & kVehicleFunction) && !isRestorable) continue;

        uint16_t placement[4] = {1, 0, 0, number};
        const int16_t id = objects->LoadObjectFromRecords(token->GetObjectId(), group, nullptr, placement);
        if (id == 0) continue;
        auto *const object = As<cITSObject>(objects->FindObject(id));
        if (!object) continue;
        cRZAutoRefCount<cIGZLegacyImage> image;
        if (thumbnails->RenderScaledPreview(selector, object->GetMaterialOverrideAt(0), object->GetMaterialOverrideAt(1),
                                            kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid, image.AsPPVoid())) {
            objects->DeleteObject(static_cast<uint16_t>(id));
            return image->QueryInterface(iid, out);
        }
        // ORIGINAL-BUG: 0x5bea3d: an object without a picture stays.
    }
    return false;
}

// ---- the load steps ----

void cTSWinProcLotIntro::PostDeferredStep()
{
    if (!mDeferredStep) return;
    MessageServer()->MessagePost(mDeferredStep.Get(), false);
    mDeferredStep = nullptr;
}

// 0x5be5b5
bool cTSWinProcLotIntro::DoMessage(void *anyMessage)
{
    auto *const message = static_cast<cIGZMessage2Standard *>(anyMessage);
    switch (message->GetType()) {
    case kMsgDeferredStep:
        message->GetIGZUnknown()->QueryInterface(cIGZMessage2::kIid, mDeferredStep.AsPPVoid());
        if (mStepCount > mStepsOfParts[mAnimationPart]) {
            // The step goes ahead once the next part of the animation has played (OnPainted).
            if (mAnimation) {
                const uint32_t lastFrame = mAnimation->GetFrameCount() - 1;
                mAnimation->PlayUntil(std::min(lastFrame, mAnimation->GetPlayUntil() + kFramesPerPart));
            }
            ++mAnimationPart;
        } else {
            PostDeferredStep();
        }
        ++mStepCount;
        return true;

    case kMsgShowScript:
        if (message->HasData1() && message->GetData1() == 1 && mAnimation) {
            cRZAutoRefCount<cIGZScriptableControlSet> script;
            if (LoadUIScript(kUIScript, nullptr, nullptr, script.AsOut(), true)) {
                script->SetOwnsWindows(false);
                if (auto *const window = As<ifaces::cIGZWin>(script->GetWindowAt(0))) WindowOf(mAnimation)->InsertChild(window);
            }
        }
        return true;

    // All is loaded: once the animation stands, the user interface is told.
    case kMsgSelectSomebody:
    case kMsgUnidentifiedReady: {
        const cRZAutoRefCount<cRZMessage2Standard> ready(new cRZMessage2Standard);
        ready->SetType(gsc::kMsgUserInterfaceReady);
        mDeferredStep = ready.Get();
        return true;
    }
    default:
        return false;
    }
}
