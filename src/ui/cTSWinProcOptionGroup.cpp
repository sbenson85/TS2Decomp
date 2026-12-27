#include "ui/cTSWinProcOptionGroup.h"

#include "gz/cGZAny.h"
#include "ui/cGZWinMsgBox.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSProductInfo.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdlib>
#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcOptionGroup_Constructor=??0cTSWinProcOptionGroup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOptionGroup_Destructor=??1cTSWinProcOptionGroup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionGroup_vftable=??_7cTSWinProcOptionGroup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOptionGroup_face_vftable=??_7cTSWinProcOptionGroup@@6BcITSWinProcOptionGroup@@@")

namespace {

constexpr uint32_t kAutoLoginStringGroup = 0x7fa7dc7c;
constexpr uint16_t kAutoLoginDialogTable = 0x16;
constexpr uint16_t kAutoLoginDialogBodyEntry = 0x0d;
constexpr uint16_t kAutoLoginDialogTitleTable = 1;
constexpr uint32_t kMsgBoxFlagsYesNo = 3;
constexpr char kAutoLoginOptionName[] = "autoLogin";

} // namespace

cTSWinProcOptionGroup::cTSWinProcOptionGroup() = default;

cTSWinProcOptionGroup::~cTSWinProcOptionGroup() noexcept = default;

cITSWinProcOptionGroup *__cdecl cTSWinProcOptionGroup::Create()
{
    cTSWinProcOptionGroup *obj = new cTSWinProcOptionGroup();
    return obj ? static_cast<cITSWinProcOptionGroup *>(obj) : nullptr;
}

bool cTSWinProcOptionGroup::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcOptionGroup::kIID) {
        *ppv = static_cast<cITSWinProcOptionGroup *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcOptionGroup::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgScrollbarChanged) {
        if (mSlider.Get() != nullptr && mControlType == kControlSlider) {
            ScopedRef settingsRef;
            AcquireSettingsService(&settingsRef);
            auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
            if (settings != nullptr && !mOptionName.IsEmpty() && mSlider.Get() != nullptr) {
                GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
                gz::AnyUint32 value(static_cast<uint32_t>(mSlider->Value()));
                settings->SetProperty(&key, &value);
            }
            settingsRef.ReleaseObject();
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcOptionGroup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return false;

    mValueType = kValueNone;
    mControlType = kControlNone;

    auto *caption = static_cast<cIGZString *>(mWindow->GetCaption());
    cRZString remaining(*caption);
    if (!remaining.IsEmpty()) {
        cRZString token;
        rzini::SplitOff(remaining, ":", token);
        if (!token.IsEmpty()) {
            rzstring::LowerCase(token);
            if (token.IsEqual("radio", 0xffffffffu, true)) {
                mControlType = kControlRadio;
            } else if (token.IsEqual("radiooption", 0xffffffffu, true)) {
                mControlType = kControlRadioOption;
            } else if (token.IsEqual("slider", 0xffffffffu, true)) {
                mControlType = kControlSlider;
            }

            if (mControlType != kControlNone) {
                cRZString namePart;
                rzini::SplitOff(remaining, ":", namePart);
                mOptionName.mString = namePart.mString;

                if (!mOptionName.IsEmpty()) {
                    if (mControlType == kControlRadio || mControlType == kControlRadioOption) {
                        cRZString typePart;
                        rzini::SplitOff(remaining, ":", typePart);
                        token.mString = typePart.mString;
                        if (!token.IsEmpty()) {
                            rzstring::LowerCase(token);
                            if (token.IsEqual("bool", 0xffffffffu, true)) {
                                mValueType = kValueBool;
                            } else if (token.IsEqual("int", 0xffffffffu, true)) {
                                mValueType = kValueInt;
                            }

                            if (mValueType != kValueNone) {
                                bool done = false;
                                while (!done && !remaining.IsEmpty()) {
                                    cRZString valPart;
                                    rzini::SplitOff(remaining, ":", valPart);
                                    if (valPart.IsEmpty()) {
                                        valPart.mString = remaining.mString;
                                        done = true;
                                    }
                                    if (valPart.IsEmpty()) {
                                        done = true;
                                    } else {
                                        OptionEntry entry;
                                        const int32_t parsed = std::atoi(valPart.ToChar());
                                        entry.mUintValue = static_cast<uint32_t>(parsed);
                                        entry.mBoolValue = (parsed != 0);
                                        mOptions.push_back(entry);
                                    }
                                }
                            }
                        }
                    } else if (mControlType == kControlSlider) {
                        mValueType = kValueInt;
                        cRZString minStr;
                        rzini::SplitOff(remaining, ":", minStr);
                        cRZString maxStr(remaining.mString);
                        if (!minStr.IsEmpty() && !maxStr.IsEmpty()) {
                            const int32_t minVal = std::atoi(minStr.ToChar());
                            const int32_t maxVal = std::atoi(maxStr.ToChar());
                            if (mWindow->GetChildInterface(1, cIGZWinScrollbar2::kIID, mSlider.AsPPVoid())) {
                                mSlider->SetMinValue(minVal, true);
                                mSlider->SetMaxValue(maxVal, true);
                            }
                        }
                    }
                }
            }
        }
    }

    uint32_t index = 0;
    while (true) {
        cRZAutoRefCount<cIGZWinBtn> btn;
        const uint32_t childId = index + 1;
        if (!mWindow->GetChildInterface(childId, cIGZWinBtn::kIID, btn.AsPPVoid())) break;
        if (index < mOptions.size()) {
            mOptions[index].mButton = btn;
            btn->GetWindow()->SetFlag(2, 1);
        } else {
            btn->GetWindow()->SetFlag(2, 0);
        }
        index = childId;
    }

    if (mOptionName.IsEqual(kAutoLoginOptionName, 0xffffffffu, true)) {
        mWindow->Hide();
    }

    return true;
}

bool cTSWinProcOptionGroup::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcOptionGroup::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    return false;
}

bool cTSWinProcOptionGroup::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (mControlType != kControlRadio && mControlType != kControlRadioOption) return false;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    if (settings != nullptr && mValueType != kValueNone && !mOptionName.IsEmpty()) {
        const uint32_t index = static_cast<uint32_t>(message->param2) - 1;
        if (index < mOptions.size()) {
            bool proceed = true;
            if (mOptionName.IsEqual(kAutoLoginOptionName, 0xffffffffu, true) && mOptions[index].mBoolValue) {
                auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
                if (toolbar != nullptr) {
                    cTSString body;
                    body.Construct(kAutoLoginDialogTable, kAutoLoginDialogBodyEntry, kAutoLoginStringGroup,
                                   cTSString::kStringTableType);
                    cTSString title;
                    title.Construct(kAutoLoginDialogTitleTable,
                                    static_cast<uint16_t>(cTSProductInfo::RunningProduct() + 1),
                                    kAutoLoginStringGroup, cTSString::kStringTableType);
                    const uint32_t response =
                        toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), kMsgBoxFlagsYesNo, 0, 0);
                    title.Destruct();
                    body.Destruct();
                    if (response != cGZWinMsgBox::kButtonYes) {
                        Update();
                        proceed = false;
                    }
                }
            }

            if (proceed) {
                if (mControlType == kControlRadio) {
                    if (mValueType == kValueBool) {
                        GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
                        gz::AnyBoolean value(mOptions[index].mBoolValue ? 1u : 0u);
                        settings->SetProperty(&key, &value);
                    } else if (mValueType == kValueInt) {
                        GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
                        gz::AnyUint32 value(mOptions[index].mUintValue);
                        settings->SetProperty(&key, &value);
                    }
                } else if (mControlType == kControlRadioOption) {
                    cITSGlobals *globals = TSGlobals();
                    cITSConfigurationManager *configMgr = static_cast<cITSConfigurationManager *>(globals->GetConfigurationManager());
                    if (mValueType == kValueBool || mValueType == kValueInt) {
                        // ORIGINAL(0x649e91..0x649eba): both value types pass the uint32 entry at +0.
                        configMgr->SetOptionValue(mOptionName.ToChar(), mOptions[index].mUintValue);
                    }
                }
                Update();
            }

            settingsRef.ReleaseObject();
            return true;
        }
    }
    settingsRef.ReleaseObject();
    return false;
}

void cTSWinProcOptionGroup::Update()
{
    if (mControlType == kControlRadio || mControlType == kControlRadioOption) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        if (settings != nullptr && mValueType != kValueNone && !mOptionName.IsEmpty()) {
            gz::AnyBoolean boolValue(0);
            gz::AnyUint32 uintValue(0);

            if (mControlType == kControlRadio) {
                if (mValueType == kValueBool) {
                    GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
                    settings->GetPropertyValue(&key, &boolValue);
                } else if (mValueType == kValueInt) {
                    GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
                    settings->GetPropertyValue(&key, &uintValue);
                }
            } else if (mControlType == kControlRadioOption) {
                cITSGlobals *globals = TSGlobals();
                cITSConfigurationManager *configMgr = static_cast<cITSConfigurationManager *>(globals->GetConfigurationManager());
                uint32_t outVal = 0;
                if (mValueType == kValueBool) {
                    configMgr->GetOptionValue(mOptionName.ToChar(), &outVal);
                    boolValue.mValue = (outVal == 1) ? 1 : 0;
                } else if (mValueType == kValueInt) {
                    configMgr->GetOptionValue(mOptionName.ToChar(), &outVal);
                    uintValue.mValue = outVal;
                }
            }

            for (size_t i = 0; i < mOptions.size(); ++i) {
                cIGZWinBtn *btn = mOptions[i].mButton.Get();
                if (btn == nullptr) continue;
                bool matched = false;
                if (mValueType == kValueBool) {
                    matched = ((boolValue.mValue != 0) == mOptions[i].mBoolValue);
                } else if (mValueType == kValueInt) {
                    matched = (uintValue.mValue == mOptions[i].mUintValue);
                } else {
                    continue;
                }
                btn->SetStyle(cIGZWinBtn::kStyleOn, matched ? 1u : 0u);
            }
        }
        settingsRef.ReleaseObject();
    } else if (mControlType == kControlSlider) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        auto *settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
        if (settings != nullptr && !mOptionName.IsEmpty() && mSlider.Get() != nullptr) {
            gz::AnyUint32 uintValue(0);
            GZServiceString key(mOptionName.mString.c_str(), mOptionName.mString.size());
            settings->GetPropertyValue(&key, &uintValue);
            mSlider->SetValue(static_cast<int32_t>(uintValue.mValue), false);
        }
        settingsRef.ReleaseObject();
    }
}

using Adapters = cTSWinProcOptionGroupAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}

cTSWinProcOptionGroup *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcOptionGroup::~cTSWinProcOptionGroup();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(cTSWinProcOptionGroup));
    return self;
}

bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}

bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}

bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}

void __fastcall Adapters::Update(cITSWinProcOptionGroup *face)
{
    static_cast<Self *>(face)->Self::Update();
}
