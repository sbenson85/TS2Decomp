// cTSWinProcGraphicsOptionsDialog (src/ui/cTSWinProcGraphicsOptionsDialog.h).
#include "ui/cTSWinProcGraphicsOptionsDialog.h"

#include "app/AppDebugger.h" // AllocateListNodes, ListHeader, DestroyStringListNodes
#include "app/AppInit.h"     // GetAppOptionList
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZCursor.h" // cRZCursorAdapters::AcquireGraphicSystem
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "gz/cGZWinCtrlMgr.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUIPaintingService.h" // ui_image::LoadUIImageResource
#include "ui/cTSUIServiceManager.h"  // AcquireSettingsService

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGraphicsOptionsDialog_vftable=??_7cTSWinProcGraphicsOptionsDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGraphicsOptionsDialog_face_vftable=??_7cTSWinProcGraphicsOptionsDialog@@6BcITSWinProcGraphicsOptionsDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcGraphicsOptionsDialog_Constructor=??0cTSWinProcGraphicsOptionsDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGraphicsOptionsDialog_Destructor=??1cTSWinProcGraphicsOptionsDialog@@UAE@XZ")

namespace {

constexpr uint32_t kDialogScriptId = 0x49060f00;
constexpr uint32_t kMsgResizeChild = 0xa2bf8ad3;
constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kCommandSliderChange = 0x887113a4;

constexpr uint32_t kChildOkButton = 0xa000;
constexpr uint32_t kChildCancelButton = 0xa001;
constexpr uint32_t kChildApplyButton = 0xa002;
constexpr uint32_t kChildOptionsContainer = 0xa003;
constexpr uint32_t kChildOptionBase = 0xb000;
constexpr uint32_t kChildFooterAnchor = 0xc000;

constexpr uint32_t kCheckImageId = 0x1005;
constexpr uint32_t kSliderImageId = 0xcbf33422;
constexpr uint32_t kImageResourceIid = 0x20732180;
constexpr uint32_t kImageGroupId = 0x499db772;
constexpr uint32_t kOptionsIniListId = 0xac4f294e;
constexpr uint32_t kOptionFontId = 0xc8963c5c;

constexpr uint32_t kWinBtnClsid = 0x22ecfc47;
constexpr uint32_t kWinTextClsid = 0x592;
constexpr uint32_t kWinSliderClsid = 0x21325208;

constexpr uint32_t kOptionTypeBool = 1;
constexpr uint32_t kOptionTypeBoolString = 2;
constexpr uint32_t kOptionTypeSlider = 3;
constexpr uint8_t kWhiteChannel = 0xff;

ifaces::cIGZWin *AsWinIface(void *win)
{
    return static_cast<ifaces::cIGZWin *>(win);
}

cTSWinProcGraphicsOptionsDialog *FromFace(void *face)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(static_cast<cITSWinProcGraphicsOptionsDialog *>(face));
}

// Service-allocated std::list<GZServiceString> for GetAppOptionList (matches 0x20e147 / 0x20fadb).
struct OptionPathList {
    struct Node {
        Node *mNext;
        Node *mPrev;
        GZServiceString mText;
    };
    static_assert(sizeof(Node) == 0x20, "list node layout");

    appdebugger::ListHeader list{nullptr, 0};
    OptionPathList()
    {
        auto *sentinel = static_cast<Node *>(appdebugger::AllocateListNodes(1, 0));
        sentinel->mNext = sentinel;
        sentinel->mPrev = sentinel;
        list.mHead = sentinel;
    }
    ~OptionPathList()
    {
        appdebugger::DestroyStringListNodes(&list, list.mHead);
        FreeThroughAllocatorService(list.mHead, 1);
    }
    OptionPathList(const OptionPathList &) = delete;
    OptionPathList &operator=(const OptionPathList &) = delete;
};

struct ScopedSettings {
    ScopedRef ref{nullptr};
    ScopedSettings() { AcquireSettingsService(&ref); }
    ~ScopedSettings() { ref.ReleaseObject(); }
    cIGZPropertySetString *Get() const { return static_cast<cIGZPropertySetString *>(ref.mObject); }
    ScopedSettings(const ScopedSettings &) = delete;
    ScopedSettings &operator=(const ScopedSettings &) = delete;
};

struct ScopedGraphicSys {
    ScopedRef ref{nullptr};
    ScopedGraphicSys() { cRZCursorAdapters::AcquireGraphicSystem(&ref, nullptr); }
    ~ScopedGraphicSys() { ref.ReleaseObject(); }
    nGZGraphic4::cIGZGraphicSystem *Get() const { return static_cast<nGZGraphic4::cIGZGraphicSystem *>(ref.mObject); }
    ScopedGraphicSys(const ScopedGraphicSys &) = delete;
    ScopedGraphicSys &operator=(const ScopedGraphicSys &) = delete;
};

} // namespace

// 0x7ae819 (80 bytes)
cTSWinProcGraphicsOptionsDialog::cTSWinProcGraphicsOptionsDialog()
    : mOptions(), mWindow(nullptr), mModalActive(0), mCheckImage{nullptr}, mSliderImage{nullptr}
{
}

// 0x7ae8d7 (89 bytes; deleting 0x7ae935)
cTSWinProcGraphicsOptionsDialog::~cTSWinProcGraphicsOptionsDialog()
{
    if (mSliderImage.mObject) static_cast<cIGZUnknown *>(mSliderImage.mObject)->Release();
    if (mCheckImage.mObject) static_cast<cIGZUnknown *>(mCheckImage.mObject)->Release();
}

// 0x7af847 (61 bytes)
bool cTSWinProcGraphicsOptionsDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcGraphicsOptionsDialog::kIid) {
        *ppv = static_cast<cITSWinProcGraphicsOptionsDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// 0x7af3ae (173 bytes)
bool cTSWinProcGraphicsOptionsDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgResizeChild) {
        if (mWindow) {
            if (auto *child = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kChildFooterAnchor))) {
                const int32_t ch = child->GetHeight();
                const int32_t cw = child->GetWidth();
                const int32_t bottom = window->GetHeight() - 10;
                const int32_t right = window->GetWidth() - 10;
                const int32_t top = window->GetHeight() - 10 - ch;
                const int32_t left = window->GetWidth() - 10 - cw;
                child->SetArea(left, top, right, bottom);
            }
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// 0x7afc79 (369 bytes)
bool cTSWinProcGraphicsOptionsDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    mCheckImage.Assign(nullptr);
    void *rawCheck = nullptr;
    ui_image::LoadUIImageResource(kCheckImageId, kImageResourceIid, &rawCheck, kImageGroupId);
    mCheckImage.mObject = rawCheck;

    mSliderImage.Assign(nullptr);
    void *rawSlider = nullptr;
    ui_image::LoadUIImageResource(kSliderImageId, kImageResourceIid, &rawSlider, kImageGroupId);
    mSliderImage.mObject = rawSlider;

    cRZString path;
    OptionPathList paths;
    appinit::GetAppOptionList(kOptionsIniListId, &paths.list, 1, 0, -1);

    auto *sentinel = static_cast<OptionPathList::Node *>(paths.list.mHead);
    for (OptionPathList::Node *node = sentinel->mNext; node != sentinel; node = node->mNext) {
        path.mString.assign(node->mText.c_str());
        if (cRZFile::PathExists(*path.AsInterface())) {
            cRZIniFile ini;
            ini.SetPath(*path.AsInterface());
            cRZString section("DialogEntries");
            ini.ForEachKey(*section.AsInterface(), &ParseOptionKeyCallback, this);
            SyncFromSettings();
            return true;
        }
    }
    return false;
}

// 0x7afeee (9 bytes)
bool cTSWinProcGraphicsOptionsDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

// 0x7afebb (51 bytes)
bool cTSWinProcGraphicsOptionsDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonCommand(window, message);
    if (message->param1 == kCommandSliderChange) return OnSliderCommand(window, message);
    return false;
}

// 0x7afdea (209 bytes)
bool cTSWinProcGraphicsOptionsDialog::OnButtonCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const uint32_t id = message->param2;
    if (id >= kChildOptionBase) {
        const uint32_t idx = id - kChildOptionBase;
        if (idx < mOptions.size() && mOptions[idx].mControlId == id) {
            cRZAutoRefCount<cIGZWinBtn> btn;
            if (mWindow->GetChildInterface(mOptions[idx].mControlId, cIGZWinBtn::kIID, btn.AsPPVoid())) {
                mOptions[idx].mBoolValue = btn->IsChecked() ? 1u : 0u;
                mOptions[idx].mDirty = 1u;
            }
            return true;
        }
    }
    if (id == kChildOkButton) {
        ApplySettings();
        ServiceCallWithHeld(window, 0);
        return true;
    }
    if (id == kChildCancelButton) {
        ServiceCallWithHeld(window, 0);
        return true;
    }
    if (id == kChildApplyButton) {
        ApplySettings();
        return true;
    }
    return false;
}

// 0x7afef7 (190 bytes)
bool cTSWinProcGraphicsOptionsDialog::OnSliderCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    const uint32_t id = message->param2;
    if (id >= kChildOptionBase) {
        const uint32_t idx = id - kChildOptionBase;
        if (idx < mOptions.size() && mOptions[idx].mControlId == id) {
            cRZAutoRefCount<cIGZWinSlider> slider;
            if (mWindow->GetChildInterface(mOptions[idx].mControlId, cIGZWinSlider::kIID, slider.AsPPVoid())) {
                mOptions[idx].mIntValue = static_cast<uint32_t>(slider->GetValue());
                mOptions[idx].mDirty = 1u;
            }
            // DEVIATION(ub): 0x7aff76 calls SetValue without checking slider != nullptr; guarded here against null deref.
            if (slider) {
                slider->SetValue(static_cast<int32_t>(mOptions[idx].mIntValue + 1));
                slider->SetValue(static_cast<int32_t>(mOptions[idx].mIntValue));
            }
            return true;
        }
    }
    return false;
}

// 0x7af45b (367 bytes)
bool cTSWinProcGraphicsOptionsDialog::LoadDialog(cIGZScriptableControlSet **out)
{
    if (!out) return false;
    if (!LoadUIScript(kDialogScriptId, nullptr, nullptr, out, true) || !*out) return false;
    auto *rootWin = static_cast<ifaces::cIGZWin *>(static_cast<void *>((*out)->GetWindowAt(0)));
    if (!rootWin) return false;

    if (auto *parent = static_cast<ifaces::cIGZWin *>(rootWin->GetParent())) {
        parent->RemoveChild(rootWin);
    }

    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!rootWin->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    if (!host->SetWinProc(static_cast<cRZWinProc4 *>(this))) return false;

    ServiceQueryHolder wmHolder;
    wmHolder.QueryWithIdsA();
    if (auto *wm = static_cast<ifaces::cIGZWinMgr *>(wmHolder.mObject)) {
        if (wm->GetMainWindow()) {
            auto *mainWinA = static_cast<ifaces::cIGZWin *>(wm->GetMainWindow());
            auto *mainWinB = static_cast<ifaces::cIGZWin *>(wm->GetMainWindow());
            const int32_t mh = mainWinA->GetHeight();
            const int32_t mw = mainWinB->GetWidth();
            const int32_t rh = rootWin->GetHeight();
            const int32_t rw = rootWin->GetWidth();
            rootWin->MoveTo((mw - rw) / 2, (mh - rh) / 2);
        }
    }
    wmHolder.ReleaseObject();
    return true;
}

// 0x7afb98 (95 bytes)
void cTSWinProcGraphicsOptionsDialog::ShowModal()
{
    if (!mWindow || mModalActive != 0) return;
    ServiceQueryHolder wmHolder;
    wmHolder.QueryWithIdsA();
    if (auto *wm = static_cast<ifaces::cIGZWinMgr *>(wmHolder.mObject)) {
        mModalActive = 1u;
        SyncFromSettings();
        wm->DoModal(mWindow);
        mModalActive = 0u;
    }
    wmHolder.ReleaseObject();
}

// 0x7ae97d (2060 bytes)
bool cTSWinProcGraphicsOptionsDialog::AddOptionControl(uint32_t type, const cIGZString *key, const cIGZString *label,
                                                       int32_t minVal, int32_t maxVal)
{
    const uint32_t controlId = static_cast<uint32_t>(mOptions.size()) + kChildOptionBase;
    OptionEntry entry;
    entry.mType = type;
    entry.mKey = *key;
    entry.mControlId = controlId;
    entry.mDirty = 0;

    if (!mWindow) return false;
    auto *container = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kChildOptionsContainer));
    if (!container) return false;

    if (type == kOptionTypeBool || type == kOptionTypeBoolString) {
        cRZAutoRefCount<cIGZWinBtn> btn;
        cIGZCOM *com = GZCOM();
        if (!com->GetClassObject(kWinBtnClsid, cIGZWinBtn::kIID, btn.AsPPVoid())) return false;
        if (!mWindow->InsertChild(AsWinIface(btn->GetWindow()))) return false;

        AsWinIface(btn->GetWindow())->SetID(controlId);
        {
            auto *btnWin = AsWinIface(btn->GetWindow());
            const int32_t w = container->GetRight() - container->GetLeft();
            btnWin->SetWidth(w);
        }
        {
            auto *img = static_cast<cIGZLegacyImage *>(mCheckImage.mObject);
            auto *btnWin = AsWinIface(btn->GetWindow());
            btnWin->SetHeight(img->GetHeight());
        }
        btn->SetImage(4, static_cast<cIGZLegacyImage *>(mCheckImage.mObject), nullptr);
        btn->SetCaption(label);
        btn->SetMargins2(3, 3);
        btn->SetColorRGB(0, 0xffffffffu);
        btn->SetColorRGB(2, 0xff000000u);

        if (auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            auto *font = As<cIGZFont>(ctrlMgr->GetFont(kOptionFontId));
            btn->SetFont(font);
        }

        const int32_t btnH = AsWinIface(btn->GetWindow())->GetHeight();
        container->SetHeight(container->GetHeight() + btnH + 5);
        mWindow->SetHeight(mWindow->GetHeight() + btnH + 5);

        auto *btnWinA = AsWinIface(btn->GetWindow());
        auto *btnWinB = AsWinIface(btn->GetWindow());
        const int32_t h = btnWinA->GetHeight();
        const int32_t y = container->GetBottom() - 2 - h;
        const int32_t x = container->GetLeft();
        btnWinB->MoveTo(x, y);

        mOptions.push_back(entry);
        return true;
    }

    if (type != kOptionTypeSlider) return false;

    cRZAutoRefCount<cIGZWinText> textLabel;
    if (GZCOM()->GetClassObject(kWinTextClsid, cIGZWinText::kIID, textLabel.AsPPVoid())) {
        if (mWindow->InsertChild(AsWinIface(textLabel->GetWindow()))) {
            textLabel->SetFill(false);
            textLabel->SetAlignment(1);
            textLabel->SetCaption(label);
            textLabel->SizeToText(true, false);
            ScopedGraphicSys gfx;
            if (gfx.Get()) {
                const uint32_t white = gfx.Get()->ConvertRGBToNative(kWhiteChannel, kWhiteChannel, kWhiteChannel);
                textLabel->SetTextColor(white);
            }
            if (auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
                auto *font = As<cIGZFont>(ctrlMgr->GetFont(kOptionFontId));
                textLabel->SetFont(font);
            }
        }
    }

    cRZAutoRefCount<cIGZWinFlatRect> tickContainer;
    const uint32_t range = static_cast<uint32_t>(maxVal - minVal);
    if (range <= 20u) {
        if (GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, tickContainer.AsPPVoid())) {
            if (mWindow->InsertChild(AsWinIface(tickContainer->GetWindow()))) {
                tickContainer->SetStyle(cIGZWinFlatRect::kNoFill);
                AsWinIface(tickContainer->GetWindow())->SetWidth(container->GetWidth());
                AsWinIface(tickContainer->GetWindow())->SetHeight(4);
                const uint32_t containerW = static_cast<uint32_t>(container->GetWidth());
                // DEVIATION(ub): 0x7aebb4 divides by `range` when range == 0; guard against division by zero.
                const uint32_t step = (range != 0u) ? ((containerW - 10u) / range) : 0u;
                const uint32_t tickCount = range + 1u;
                int32_t tickX = 5;
                for (uint32_t i = 0; i < tickCount; ++i) {
                    cRZAutoRefCount<cIGZWinFlatRect> tick;
                    if (GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, tick.AsPPVoid())) {
                        AsWinIface(tick->GetWindow())->SetFlag(0x10000, 1);
                        if (AsWinIface(tickContainer->GetWindow())->InsertChild(AsWinIface(tick->GetWindow()))) {
                            AsWinIface(tick->GetWindow())->SetWidth(1);
                            AsWinIface(tick->GetWindow())->SetHeight(4);
                            tick->SetBackgroundColor(0, 0, 0);
                            AsWinIface(tick->GetWindow())->MoveTo(tickX, 0);
                        }
                    }
                    tickX += static_cast<int32_t>(step);
                }
            }
        }
    }

    cRZAutoRefCount<cIGZWinSlider> slider;
    if (GZCOM()->GetClassObject(kWinSliderClsid, cIGZWinSlider::kIID, slider.AsPPVoid())) {
        AsWinIface(slider->GetWindow())->SetFlag(0x10000, 1);
        AsWinIface(slider->GetWindow())->SetFlag(0x20000, 1);
        if (mWindow->InsertChild(AsWinIface(slider->GetWindow()))) {
            AsWinIface(slider->GetWindow())->SetID(controlId);
            AsWinIface(slider->GetWindow())->SetWidth(container->GetWidth());
            slider->SetMin(minVal);
            slider->SetMax(maxVal);
            slider->SetDirection(1);
            slider->SetImage(static_cast<cIGZLegacyImage *>(mSliderImage.mObject), nullptr);
        }
    }

    if (!slider || !textLabel) return false;

    const int32_t labelH = AsWinIface(textLabel->GetWindow())->GetHeight();
    const int32_t sliderH = AsWinIface(slider->GetWindow())->GetHeight();
    const int32_t addedH = labelH + sliderH + 12;
    container->SetHeight(container->GetHeight() + addedH);
    mWindow->SetHeight(mWindow->GetHeight() + addedH);

    {
        auto *sWinA = AsWinIface(slider->GetWindow());
        auto *sWinB = AsWinIface(slider->GetWindow());
        const int32_t sh = sWinA->GetHeight();
        const int32_t y = container->GetBottom() - 4 - sh;
        const int32_t x = container->GetLeft();
        sWinB->MoveTo(x, y);
    }
    {
        auto *sWin = AsWinIface(slider->GetWindow());
        auto *tWinA = AsWinIface(textLabel->GetWindow());
        auto *tWinB = AsWinIface(textLabel->GetWindow());
        const int32_t sh = sWin->GetHeight();
        const int32_t th = tWinA->GetHeight();
        const int32_t y = container->GetBottom() - 7 - sh - th;
        const int32_t x = container->GetLeft();
        tWinB->MoveTo(x, y);
    }
    if (tickContainer) {
        auto *tcWin = AsWinIface(tickContainer->GetWindow());
        const int32_t y = container->GetBottom() - 3;
        const int32_t x = container->GetLeft();
        tcWin->MoveTo(x, y);
    }

    mOptions.push_back(entry);
    return true;
}

// 0x7af189 (549 bytes)
void cTSWinProcGraphicsOptionsDialog::ApplySettings()
{
    ScopedSettings settings;
    cIGZPropertySetString *props = settings.Get();
    if (!props) return;

    for (auto &opt : mOptions) {
        if (!opt.mDirty) continue;
        opt.mDirty = 0;
        if (opt.mType == kOptionTypeBool) {
            GZServiceString key(opt.mKey.ToChar());
            gz::AnyBoolean val(opt.mBoolValue);
            props->SetProperty(&key, &val);
        } else if (opt.mType == kOptionTypeBoolString) {
            cRZString text(opt.mBoolValue ? "true" : "false");
            GZServiceString key(opt.mKey.ToChar());
            gz::AnyString val(*text.AsInterface());
            props->SetProperty(&key, &val);
        } else if (opt.mType == kOptionTypeSlider) {
            GZServiceString key(opt.mKey.ToChar());
            gz::AnyUint32 val(opt.mIntValue);
            props->SetProperty(&key, &val);
        }
    }
}

// 0x7af88c (780 bytes)
void cTSWinProcGraphicsOptionsDialog::SyncFromSettings()
{
    if (!mWindow) return;
    ScopedSettings settings;
    cIGZPropertySetString *props = settings.Get();
    if (!props) return;

    for (auto &opt : mOptions) {
        opt.mDirty = 0;
        if (opt.mType == kOptionTypeBool) {
            cRZAutoRefCount<cIGZWinBtn> btn;
            if (mWindow->GetChildInterface(opt.mControlId, cIGZWinBtn::kIID, btn.AsPPVoid())) {
                gz::AnyBoolean val(0);
                GZServiceString key(opt.mKey.ToChar());
                const bool found = props->GetPropertyValue(&key, &val);
                opt.mBoolValue = found ? val.mValue : 0u;
                btn->SetOnState(opt.mBoolValue);
            }
        } else if (opt.mType == kOptionTypeBoolString) {
            cRZAutoRefCount<cIGZWinBtn> btn;
            if (mWindow->GetChildInterface(opt.mControlId, cIGZWinBtn::kIID, btn.AsPPVoid())) {
                gz::AnyString val;
                GZServiceString key(opt.mKey.ToChar());
                const bool found = props->GetPropertyValue(&key, &val);
                if (!found) {
                    opt.mBoolValue = 0u;
                    btn->SetOnState(0u);
                } else {
                    cRZString copy(*val.mString);
                    opt.mBoolValue = (copy.mString == "true") ? 1u : 0u;
                    btn->SetOnState(opt.mBoolValue);
                }
            }
        } else if (opt.mType == kOptionTypeSlider) {
            cRZAutoRefCount<cIGZWinSlider> slider;
            if (mWindow->GetChildInterface(opt.mControlId, cIGZWinSlider::kIID, slider.AsPPVoid())) {
                gz::AnyUint32 val(0);
                GZServiceString key(opt.mKey.ToChar());
                const bool found = props->GetPropertyValue(&key, &val);
                if (!found) {
                    opt.mIntValue = static_cast<uint32_t>(slider->GetMin());
                    slider->SetValue(slider->GetMin());
                } else {
                    opt.mIntValue = val.mValue;
                    slider->SetValue(static_cast<int32_t>(opt.mIntValue));
                }
            }
        }
    }
}

// 0x7af5ca (637 bytes, __cdecl)
void __cdecl cTSWinProcGraphicsOptionsDialog::ParseOptionKeyCallback(const cIGZString *key, const cIGZString *value,
                                                                     void *context)
{
    if (!context) return;
    cRZString lowerKey(*static_cast<const cRZString *>(key));
    rzstring::LowerCase(lowerKey);
    if (lowerKey.mString != "addoption") return;

    cRZString rest(*static_cast<const cRZString *>(value));
    cRZString token;

    rzini::SplitOff(rest, ",", token);
    rzini::TrimBoth(token);
    uint32_t type = kOptionTypeBool;
    const uint32_t parsedType = StringKeyParser::ParseNumber(token.ToChar());
    if (parsedType == kOptionTypeBoolString) type = kOptionTypeBoolString;
    else if (parsedType == kOptionTypeSlider) type = kOptionTypeSlider;

    rzini::SplitOff(rest, ",", token);
    rzini::TrimBoth(token);
    cRZString optKey(token);

    rzini::SplitOff(rest, ",", token);
    rzini::TrimBoth(token);
    cRZString optLabel(token);

    rzini::SplitOff(rest, ",", token);
    rzini::TrimBoth(token);
    const int32_t minVal = static_cast<int32_t>(StringKeyParser::ParseNumber(token.ToChar()));

    token.mString.assign(rest.mString);
    rzini::TrimBoth(token);
    const int32_t maxVal = static_cast<int32_t>(StringKeyParser::ParseNumber(token.ToChar()));

    static_cast<cTSWinProcGraphicsOptionsDialog *>(context)->AddOptionControl(type, optKey.AsInterface(),
                                                                              optLabel.AsInterface(), minVal, maxVal);
}

namespace cTSWinProcGraphicsOptionsDialogAdapters {

cTSWinProcGraphicsOptionsDialog *__fastcall DeletingDestruct(void *self, void *, uint32_t flags)
{
    auto *obj = static_cast<cTSWinProcGraphicsOptionsDialog *>(self);
    obj->cTSWinProcGraphicsOptionsDialog::~cTSWinProcGraphicsOptionsDialog();
    if (flags & 1u) ::operator delete(obj);
    return obj;
}

bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::QueryInterface(riid, ppv);
}

bool __fastcall DoWinProcMessage(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::DoWinProcMessage(window, message);
}

bool __fastcall OnGenMessage5(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::OnGenMessage5(window, message);
}

bool __fastcall OnGenMessage6(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::OnGenMessage6(window, message);
}

bool __fastcall OnCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::OnCommand(window, message);
}

bool __fastcall OnButtonCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::OnButtonCommand(window, message);
}

bool __fastcall OnSliderCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)
        ->cTSWinProcGraphicsOptionsDialog::OnSliderCommand(window, message);
}

bool __fastcall LoadDialog(void *face, void *, cIGZScriptableControlSet **out)
{
    return FromFace(face)->cTSWinProcGraphicsOptionsDialog::LoadDialog(out);
}

void __fastcall ShowModal(void *face, void *)
{
    FromFace(face)->cTSWinProcGraphicsOptionsDialog::ShowModal();
}

bool __fastcall AddOptionControl(void *self, void *, uint32_t type, const cIGZString *key, const cIGZString *label,
                                 int32_t minVal, int32_t maxVal)
{
    return static_cast<cTSWinProcGraphicsOptionsDialog *>(self)->AddOptionControl(type, key, label, minVal, maxVal);
}

void __fastcall ApplySettings(void *self, void *)
{
    static_cast<cTSWinProcGraphicsOptionsDialog *>(self)->ApplySettings();
}

void __fastcall SyncFromSettings(void *self, void *)
{
    static_cast<cTSWinProcGraphicsOptionsDialog *>(self)->SyncFromSettings();
}

} // namespace cTSWinProcGraphicsOptionsDialogAdapters
