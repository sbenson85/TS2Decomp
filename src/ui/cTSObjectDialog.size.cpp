// cTSObjectDialog (src/ui/cTSObjectDialog.h). Built /O1 as the game's.
#include "ui/cTSObjectDialog.h"

#include "game/vtable.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFloatConstants.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ui/DialogPrimitiveParameters.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinListBox.h"

#include <bit>
#include <cstring>

#pragma comment(linker, "/alternatename:_cTSObjectDialog_Constructor=??0cTSObjectDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSObjectDialog_Destructor=??1cTSObjectDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSObjectDialog_vftable=??_7cTSObjectDialog@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kWrapperClass = 0x1797f002; // cTSWinObjectDialogWrapper
constexpr uint32_t kBufferClass = 0xc470d325;
constexpr uint32_t kDrawContextClass = 0xae6320e;

constexpr uint32_t kDialogWindowId = 0xec360e31;
constexpr uint32_t kTextEditId = 999;
constexpr uint32_t kPictureButtonImage = 0x11110002;
constexpr uint32_t kTextBackgroundColor = 0x44440000; // a colour id
constexpr uint32_t kKeyEnter = 0x0d;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeySpace = 0x20;

constexpr uint16_t kDialogTextTable = 0x12d; // the dialog primitive's private strings
constexpr uint16_t kLabelTextTable = 0x8e;   // the button labels of the game's own texts
constexpr uint32_t kLabelTextGroup = 0x7fa7dc7c;
constexpr uint32_t kGlobalsGroup = 0x7fd46cd0; // of the globals' object file

// Entries of the label table, by what the button is there for.
constexpr uint16_t kOnlyButtonLabel = 1;
constexpr uint16_t kThirdButtonLabel = 2;
constexpr uint16_t kFirstButtonLabel = 3;
constexpr uint16_t kSecondButtonLabel = 4;

// The images a dialog's picture is made of.
constexpr uint32_t kPictureBackground = 0xe9000005;
constexpr uint32_t kPictureOverlay = 0xe9000006;
constexpr uint32_t kPictureMask = 0xe9000007;
constexpr uint32_t kThumbnailSize = 40;

using BufferRef = cRZAutoRefCount<cIGZBuffer>;

int32_t &TimeoutBase() { return ts2_rva_10dc514; }
int32_t &TimeoutPerCharacter() { return ts2_rva_10dc518; }

void LoadTimeouts()
{
    auto *const system = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    auto *const client = static_cast<cTSConstantsClient *>(system->GetAutonomyConstants());
    void *const segment = client->GetSegment();
    const uint16_t table = client->GetTableId();
    cTSFloatConstants constants;
    constants.Load(segment, table);
    TimeoutBase() = static_cast<int32_t>(constants.GetFloat("dialog TimeOut Default Milliseconds", 4000.0f, true));
    TimeoutPerCharacter() =
        static_cast<int32_t>(constants.GetFloat("dialog TimeOut Multipler Milliseconds", 40.0f, true));
    if (constants.IsDirty()) constants.Save(segment, table);
}

bool LoadImage(uint32_t id, BufferRef &image)
{
    return ui_image::LoadUIImageResource(id, cIGZBuffer::kIid, image.AsPPVoid(), cTSUIWinListBox::kImageGroupId);
}

// The 40 x 40 thumbnail of the selector's object, or of the Sim it stands for. `isPrebuilt` is set for one that came
// from a file.
void LoadThumbnail(cITSUIThumbnailService *thumbnails, cITSObjectSelector *selector, BufferRef &image, bool *isPrebuilt)
{
    if (selector->IsPortalType()) {
        const uint32_t guid = selector->GetGUID();
        if (TSGlobals()->GetObjectTable()->FindObjectByHandle(guid)) {
            thumbnails->GetRealtimeSimThumbnail(guid, kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid,
                                                image.AsPPVoid(), true, nullptr);
        } else {
            thumbnails->GetScaledSimThumbnail(guid, kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid, image.AsPPVoid(),
                                              true, true);
        }
    } else if (auto *const master = As<cITSObjectSelector>(selector->GetMaster())) {
        thumbnails->GetScaledCatalogThumbnail(isPrebuilt, master, kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid,
                                              image.AsPPVoid(), true, 0);
    }
}

// The bounds of `image` moved to the middle of `picture`.
cGZRect CenteredIn(cIGZBuffer *picture, cIGZBuffer *image)
{
    cGZRect area = *image->GetBoundsPtr();
    const int32_t dy = static_cast<int32_t>((picture->GetHeight() - image->GetHeight()) / 2) - area.top;
    const int32_t dx = static_cast<int32_t>((picture->GetWidth() - image->GetWidth()) / 2) - area.left;
    area.left += dx;
    area.top += dy;
    area.right += dx;
    area.bottom += dy;
    return area;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSObjectDialog *__cdecl cTSObjectDialog::Create() { return new cTSObjectDialog; }

cTSObjectDialog::cTSObjectDialog() {}

cTSObjectDialog::~cTSObjectDialog() noexcept
{
    mPicture = nullptr;
    mWrapper = nullptr;
}

bool cTSObjectDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIidUnknown && riid != cITSObjectDialog::kIID) return false;
    *ppv = static_cast<cITSObjectDialog *>(this);
    AddRef();
    return true;
}

uint32_t cTSObjectDialog::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) delete this;
    return count;
}

// ---- what the dialog says --------------------------------------------------------------------------------------------

void cTSObjectDialog::UnidentifiedObjectDialog4(uint32_t selector)
{
    mSelector = std::bit_cast<cITSObjectSelector *>(selector);
}

void cTSObjectDialog::SetTarget(cTSObject *target)
{
    mTarget = As<ifaces::cTSObject>(target);
    mSelector = mTarget ? As<cITSObjectSelector>(mTarget->GetObjectInfo()) : nullptr;
}

cTSObject *cTSObjectDialog::GetTarget() { return As<cTSObject>(mTarget); }

void cTSObjectDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    using Parameters = DialogPrimitiveParameters;
    const auto &dialog = *static_cast<const Parameters *>(parameters);
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);

    mUnidentifiedEC = false;
    mUnidentifiedED = false;
    mSelector->CopyCatalogName(&mTitle);
    mType = dialog.mType;
    mAnswerIgnored = dialog.HasOption(Parameters::kIgnoreAnswer);
    mModal = !dialog.HasOption(Parameters::kNotModal);
    mStackObjectId = static_cast<int16_t>(frame->GetStackObjectId());

    auto *const behavior = As<ifaces::cTSBehavior>(frame->GetOwner());
    uint32_t group = behavior->GetPrivateGroup();
    if (dialog.HasFlag(Parameters::kTextsFromObjectFile)) {
        auto *const record =
            As<cITSObjectSelector>(TSGlobals()->GetObjectDefTable()->FindRecord(behavior->GetOwner()));
        cITSObjectFileRef *const file = record->GetFileRef();
        group = file ? file->GetGroup() : 0;
    } else if (dialog.HasFlag(Parameters::kTextsFromGlobals)) {
        group = kGlobalsGroup;
    }

    const auto entryOr = [&](uint8_t flag, uint32_t argument, uint32_t entry) {
        return dialog.HasFlag(flag) ? static_cast<uint32_t>(mTarget->GetArgument(argument)) : entry;
    };
    const uint32_t message = entryOr(Parameters::kMessageFromArgument, 0, dialog.mMessage);
    const uint32_t title = entryOr(Parameters::kTitleFromArgument, 3, dialog.mTitle);
    const uint32_t third = entryOr(Parameters::kThirdLabelFromArgument, 4, dialog.GetThirdLabel());
    const uint32_t second = entryOr(Parameters::kSecondLabelFromArgument, 2, dialog.mSecondLabel);
    const uint32_t first = entryOr(Parameters::kFirstLabelFromArgument, 1, dialog.mFirstLabel);

    // ORIGINAL-BUG: this drops the catalog name copied above, so a dialog without a title of its own shows none.
    mTitle.mString.clear();
    mMessage.mString.clear();
    AppendDialogText(group, &mMessage, message, nullptr);
    if (title != 0) AppendDialogText(group, &mTitle, title, nullptr);
    LoadLabels(group, first, second, third);

    if (!mTarget) return;
    void *named = nullptr;
    for (cRZString *const text : {&mFirstLabel, &mSecondLabel, &mThirdLabel, &mTitle, &mMessage})
        mTarget->ExpandStringTokens(text, 0, frame, nullptr, &named);

    cITSObjectSelector *const icon = FindIcon(dialog, frame, static_cast<cITSObjectSelector *>(named));
    mPicture = nullptr;
    if (icon) LoadPicture(icon);
    mPictureArea = {};
}

void cTSObjectDialog::LoadLabels(uint32_t group, uint32_t first, uint32_t second, uint32_t third)
{
    cRZString standard;
    uint16_t firstDefault = kOnlyButtonLabel;
    switch (mType) {
    case kThreeButtons:
        LoadDefaultLabel(&standard, kThirdButtonLabel);
        AppendDialogText(group, &mThirdLabel, third, standard.ToChar());
        [[fallthrough]];
    case kTwoButtons:
        LoadDefaultLabel(&standard, kSecondButtonLabel);
        AppendDialogText(group, &mSecondLabel, second, standard.ToChar());
        firstDefault = kFirstButtonLabel;
        break;
    case kNotice:
    case kTextEntry:
    case kNoTimeout: break;
    default: return;
    }
    LoadDefaultLabel(&standard, firstDefault);
    AppendDialogText(group, &mFirstLabel, first, standard.ToChar());
}

// `named` is what the tokens of the texts named last, or null.
cITSObjectSelector *cTSObjectDialog::FindIcon(const DialogPrimitiveParameters &dialog, ifaces::cTSTreeStackElem *frame,
                                              cITSObjectSelector *named) const
{
    using Icon = DialogPrimitiveParameters::Icon;
    cITSGlobals *const globals = TSGlobals();
    switch (dialog.GetIcon()) {
    case Icon::kStackObject: {
        if (named) return named;
        auto *const object = static_cast<ifaces::cTSObject *>(globals->GetObjectTable()->FindObject(mStackObjectId));
        return object ? As<cITSObjectSelector>(As<cITSObjectSelector>(object->GetObjectInfo())->GetMaster()) : nullptr;
    }
    case Icon::kNeighbor: {
        ifaces::cITSNeighbor *const neighbor = globals->GetNeighborManager()->GetNeighbor(mStackObjectId, 1);
        return neighbor ? As<cITSObjectSelector>(neighbor->GetPersonData()) : nullptr;
    }
    case Icon::kScriptOwner:
        return As<cITSObjectSelector>(globals->GetObjectDefTable()->FindSelectorOfOwner(frame->GetOwner()));
    // ORIGINAL-BUG: the icon the script names (entry mIconName of its string table) is never shown. The original expands
    // the tokens of a copy taken before the name is loaded and puts that empty copy back over the name (0x615cf4 to
    // 0x615d6d), so its reader of the name (0x615e8a to 0x616025) always finds none.
    case Icon::kNamed:
    default: return nullptr;
    }
}

void cTSObjectDialog::AppendDialogText(uint32_t group, cIGZString *out, uint32_t entry, const char *fallback)
{
    cRZString text;
    if (group != 0) {
        const TableText loaded(kDialogTextTable, static_cast<uint16_t>(entry), group);
        if (loaded.mLoaded) text.mString = loaded.mString.mString;
    }
    if (text.Strlen() != 0) {
        out->Append(text.ToChar(), text.Strlen());
    } else if (fallback) {
        out->Append(fallback, static_cast<uint32_t>(std::strlen(fallback)));
    }
}

void cTSObjectDialog::LoadDefaultLabel(cRZString *label, uint16_t entry)
{
    label->Copy(TableText(kLabelTextTable, entry, kLabelTextGroup).mString);
}

bool cTSObjectDialog::LoadPicture(cITSObjectSelector *selector)
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    auto *const thumbnails = services ? As<cITSUIThumbnailService>(services->GetService3()) : nullptr;
    if (!thumbnails) return true;
    BufferRef image;
    bool isPrebuilt = false;
    LoadThumbnail(thumbnails, selector, image, &isPrebuilt);
    if (!image) return true;

    BufferRef mask;
    BufferRef background;
    BufferRef overlay;
    if (!LoadImage(kPictureMask, mask) || !LoadImage(kPictureBackground, background) ||
        !LoadImage(kPictureOverlay, overlay)) {
        return true;
    }

    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kBufferClass, cIGZBuffer::kIid, mPicture.AsPPVoid())))
        return false;
    const cGZColorType format = image->GetNativeColorType();
    cRZAutoRefCount<cIGZDrawContext> context;
    if (!mPicture->Init(mask->GetWidth(), mask->GetHeight(), format.format, format.bits) ||
        !static_cast<uint8_t>(
            GZCOM()->GetClassObject(kDrawContextClass, cIGZDrawContext::kIid, context.AsPPVoid()))) {
        mPicture = nullptr;
        return false;
    }

    context->SetTarget(mPicture.Get());
    context->SetBlendMode(cIGZDrawContext::kBlendNone);
    context->DrawTextureStretched(background.Get(), background->GetBoundsPtr(), mPicture->GetBoundsPtr());
    context->SetBlendMode(cIGZDrawContext::kBlendAlpha);
    context->SetTextureModulate(true);
    context->SetPremultipliedAlpha(!isPrebuilt);
    context->SetColor(0xffffffff);
    const cGZRect area = CenteredIn(mPicture.Get(), image.Get());
    context->DrawTextureStretched(image.Get(), image->GetBoundsPtr(), &area);
    context->SetPremultipliedAlpha(false);
    context->DrawTextureStretched(overlay.Get(), overlay->GetBoundsPtr(), mPicture->GetBoundsPtr());
    context->SetTarget(nullptr);
    if (mask->GetWidth() == mPicture->GetWidth() && mask->GetHeight() == mPicture->GetHeight())
        ui_image::ApplyAlphaMask(mask.Get(), mPicture.Get());
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSObjectDialog::Show()
{
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(kWrapperClass, cITSWinObjectDialogWrapper::kIID, mWrapper.AsPPVoid()))) {
        return mModal;
    }
    mWrapper->SetObjectDialog(this);
    mWrapper->GetPictureDialog()->SetModeless(!mModal);
    mWrapper->GetWindow()->SetID(kDialogWindowId);
    FillWindow();
    mState = kOpen;

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    const bool modal = mModal;
    const cRZAutoRefCount<cITSObjectDialog> self(this);
    if (toolbar) {
        toolbar->RunPaused(mWrapper->GetWindow(), mModal, 2);
        if (modal) mWrapper->GetWindow()->Teardown();
    }
    return modal;
}

void cTSObjectDialog::FillWindow()
{
    if (!mWrapper) return;
    cITSWinPictureDialog *const dialog = mWrapper->GetPictureDialog();
    cIGZWin *const window = dialog ? mWrapper->GetWindow() : nullptr;
    if (!window) return;
    if (TimeoutBase() == 0) LoadTimeouts();

    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    ServiceQueryHolder controls{};
    controls.QueryWithIdsC();
    if (auto *const manager = static_cast<cIGZWinCtrlMgr *>(controls.mObject))
        manager->GetColorRGB(kTextBackgroundColor, &red, &green, &blue);
    controls.ReleaseObject();
    window->SetNativeBackgroundColor(window->ConvertRGBToNative(red, green, blue));

    if (!mUnidentifiedED) dialog->SetTitle(&mTitle);
    if (mPicture) {
        if (mPictureArea.left != mPictureArea.right) {
            dialog->SetPicture(mPicture.Get(), &mPictureArea);
        } else {
            dialog->SetWholePicture(mPicture.Get());
        }
    }

    if (mModal) {
        dialog->AddButton(&mFirstLabel, kFirstButton);
    } else if (mUnidentifiedEC) {
        dialog->AddPictureButton(kFirstButton, kPictureButtonImage);
    } else {
        dialog->AddCloseBox(kFirstButton);
    }
    const uint32_t type = GetType();
    uint32_t lastButton = kFirstButton;
    if (type == kTwoButtons || type == kThreeButtons) {
        dialog->AddButton(&mSecondLabel, kSecondButton);
        lastButton = kSecondButton;
    }
    if (type == kThreeButtons) {
        dialog->AddButton(&mThirdLabel, kThirdButton);
        lastButton = kThirdButton;
    }
    dialog->SetMessage(&mMessage);
    if (type == kTextEntry) {
        const cRZString empty;
        dialog->AddTextEdit(&empty, kTextEditId);
    }

    if (type != kNoTimeout && !mUnidentifiedEC) {
        dialog->SetTimeout(lastButton, static_cast<uint32_t>(TimeoutBase()) +
                                           mMessage.Strlen() * static_cast<uint32_t>(TimeoutPerCharacter()));
    }
    dialog->SetKeyForButton(kFirstButton, kKeyEnter);
    dialog->SetKeyForButton(lastButton, kKeyEscape);
    if (lastButton == kFirstButton) dialog->SetKeyForButton(kFirstButton, kKeySpace);
}

// ButtonPressed (0x6152f0): the shared interface still has the slot by its number.
void cTSObjectDialog::UnidentifiedObjectDialog3(uint32_t buttonId)
{
    if (buttonId >= kFirstButton && buttonId <= kThirdButton) mState = mAnswerIgnored ? kClosed : buttonId;
    if (GetType() == kTextEntry) {
        cRZString text;
        if (cITSWinPictureDialog *const dialog = mWrapper->GetPictureDialog()) dialog->GetEditText(kTextEditId, &text);
        mTypedText.mString = text.mString;
    }
    if (!mModal) CloseWindow();
}

void cTSObjectDialog::Accept()
{
    mState = kClosed;
    if (mWrapper && !mModal) CloseWindow();
}

void cTSObjectDialog::MarkClosed()
{
    if (mState >= kFirstButton && mState <= kThirdButton) mState = kClosed;
}

// Takes the window of a dialog that is not modal off the screen.
void cTSObjectDialog::CloseWindow()
{
    mWrapper->ClearObjectDialog();
    cIGZWin *const window = mWrapper->GetWindow();
    if (auto *const parent = As<cIGZWin>(window->GetParent())) {
        parent->DestroyWindow(As<ifaces::cIGZWin>(window));
    } else {
        ServiceQueryHolder windows{};
        windows.QueryWithIdsA();
        if (auto *const manager = static_cast<ifaces::cIGZWinMgr *>(windows.mObject))
            manager->DestroyWindow(mWrapper->GetWindow());
        windows.ReleaseObject();
    }
    mWrapper = nullptr;
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSObjectDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
void __fastcall Adapters::ButtonPressed(Self *self, void *, uint32_t buttonId)
{
    self->Self::UnidentifiedObjectDialog3(buttonId);
}
void __fastcall Adapters::SetTarget(Self *self, void *, cTSObject *target) { self->Self::SetTarget(target); }
void __fastcall Adapters::Bind(Self *self, void *, cITSObjectHandle *object, const void *parameters)
{
    self->Self::Bind(object, parameters);
}
bool __fastcall Adapters::Show(Self *self) { return self->Self::Show(); }
void __fastcall Adapters::Accept(Self *self) { self->Self::Accept(); }
void __fastcall Adapters::MarkClosed(Self *self) { self->Self::MarkClosed(); }
cTSObjectDialog *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSObjectDialog::~cTSObjectDialog(); // not through the table: this is its slot 13
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::IsAnswerIgnored(Self *self) { return self->Self::IsAnswerIgnored(); }
bool __fastcall Adapters::LoadPicture(Self *self, void *, cITSObjectSelector *selector, uint32_t)
{
    return self->LoadPicture(selector);
}
void __fastcall Adapters::FillWindow(Self *self) { self->FillWindow(); }
void __fastcall Adapters::LoadDefaultLabel(Self *self, void *, cRZString *label, uint32_t entry)
{
    self->LoadDefaultLabel(label, static_cast<uint16_t>(entry));
}
void __cdecl Adapters::AppendDialogText(uint32_t group, cIGZString *out, uint32_t entry, const char *fallback, uint32_t)
{
    cTSObjectDialog::AppendDialogText(group, out, entry, fallback);
}
