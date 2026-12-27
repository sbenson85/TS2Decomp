// cTSWinProcMajorDescriptionPopup (src/ui/cTSWinProcMajorDescriptionPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcMajorDescriptionPopup.h"

#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/UINameText.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSUICollegeSupport.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICollegeMajorInfo.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcMajorDescriptionPopup_Constructor=??0cTSWinProcMajorDescriptionPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcMajorDescriptionPopup_Destructor=??1cTSWinProcMajorDescriptionPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMajorDescriptionPopup_vftable=??_7cTSWinProcMajorDescriptionPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMajorDescriptionPopup_popup_vftable=??_7cTSWinProcMajorDescriptionPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMajorDescriptionPopup_major_vftable=??_7cTSWinProcMajorDescriptionPopup@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint32_t kUITextGroup = 0x7f96c284;
constexpr uint32_t kBufferIid = 0x20732180;

// The names of the skills, by the bits the majors keep them as.
constexpr uint16_t kSkillNameTable = 0x88;
struct SkillName {
    uint32_t mSkill;
    uint16_t mEntry;
};
constexpr SkillName kSkillNames[] = {{1, 2}, {2, 3}, {4, 4}, {8, 5}, {0x10, 6}, {0x20, 7}, {0x40, 1}};

// Empty for a skill it does not know.
void GetSkillName(uint32_t skill, cRZString &name)
{
    for (const SkillName &known : kSkillNames) {
        if (known.mSkill == skill) name = TableText(kSkillNameTable, known.mEntry, kUITextGroup).ToChar();
    }
}

// The major of the Sim that is selected now, or null.
cITSUICollegeMajorInfo *SelectedMajor()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetUIBridge()) return nullptr;
    cITSPerson *const person = static_cast<cITSUIBridge *>(globals->GetUIBridge())->GetSelectedPerson();
    if (!person) return nullptr;
    cITSObjectSelector *const major = As<cITSObjectSelector>(person->GetMajorObjectInfo());
    if (!major || !GetUIServiceManager()) return nullptr;
    auto *const college = static_cast<cITSUICollegeSupport *>(GetUIServiceManager()->GetService8());
    return college ? college->GetMajorByGuid(major->GetGUID()) : nullptr;
}

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

} // namespace

cTSWinProcMajorDescriptionPopup::cTSWinProcMajorDescriptionPopup(uint32_t scriptInstance)
    : mScriptInstance(scriptInstance)
{
}

cTSWinProcMajorDescriptionPopup::~cTSWinProcMajorDescriptionPopup() {}

bool cTSWinProcMajorDescriptionPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMajorDescriptionPopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMajorDescriptionPopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcMajorDescriptionPopup::GetScriptInstance()
{
    return mScriptInstance != 0 ? mScriptInstance : kDefaultScriptInstance;
}

void cTSWinProcMajorDescriptionPopup::OnBeforeShow()
{
    cIGZWin *const window = static_cast<cIGZWin *>(mWindow.mObject);
    if (!window) return;
    int32_t height = window->GetHeight();
    if (cITSUICollegeMajorInfo *const major = SelectedMajor()) {
        height += ShowDescription(*major);
        ShowCourses(*major);
        height += ShowSkills(*major);
    }
    window->SetHeight(height);
    UpdateLayout();
}

int32_t cTSWinProcMajorDescriptionPopup::ShowDescription(cITSUICollegeMajorInfo &major)
{
    cIGZWin *const window = static_cast<cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cIGZWinText> name;
    if (window->GetChildInterface(kName, cIGZWinText::kIID, name.AsPPVoid()))
        name->SetCaption(ui_text::FormatMajorName(major.GetName()));

    cRZAutoRefCount<cIGZWinText> description;
    if (!window->GetChildInterface(kDescription, cIGZWinText::kIID, description.AsPPVoid())) return 0;
    const int32_t oldHeight = description->GetWindow()->GetHeight();
    description->SetCaption(major.GetDescription());
    description->SizeToText(false, false);
    const int32_t growth = description->GetWindow()->GetHeight() - oldHeight;
    if (growth == 0) return 0;
    for (uint32_t id = kFirstBelowDescription; id <= kLastBelowDescription; ++id) {
        if (cIGZWin *const child = As<cIGZWin>(window->GetChildWindowFromID(id))) child->MoveBy(0, growth);
    }
    return growth;
}

void cTSWinProcMajorDescriptionPopup::ShowCourses(cITSUICollegeMajorInfo &major)
{
    cIGZWin *const window = static_cast<cIGZWin *>(mWindow.mObject);
    for (uint32_t id = kFirstCourse; id <= kLastCourse; ++id) {
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (!window->GetChildInterface(id, cIGZWinBitmap::kIID, picture.AsPPVoid())) continue;
        WindowOf(picture.Get())->Hide();
        cRZString name;
        cGZPersistResourceKey icon{};
        if (!major.GetCourse(id - kFirstCourse, &name, &icon)) continue;
        cRZAutoRefCount<cIGZLegacyImage> image;
        if (cITSUIServiceManager *const services = GetUIServiceManager()) {
            if (auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3()))
                thumbnails->GetKeyThumbnail(&icon, kBufferIid, image.AsPPVoid());
        }
        picture->SetImage(image.Get());
        WindowOf(picture.Get())->SetCaption(&name);
        WindowOf(picture.Get())->SetVisible(1);
    }
}

int32_t cTSWinProcMajorDescriptionPopup::ShowSkills(cITSUICollegeMajorInfo &major)
{
    cIGZWin *const window = static_cast<cIGZWin *>(mWindow.mObject);
    int32_t growth = 0;
    for (uint32_t id = kFirstSkill; id <= kLastSkill; ++id) {
        cRZAutoRefCount<cIGZWinText> label;
        if (!window->GetChildInterface(id, cIGZWinText::kIID, label.AsPPVoid())) continue;
        uint32_t skill;
        if (major.GetSkill(id - kFirstSkill, &skill)) {
            cRZString name;
            GetSkillName(skill, name);
            label->SetCaption(&name);
            if (!label->GetWindow()->IsVisible()) {
                label->GetWindow()->SetVisible(1);
                growth += label->GetWindow()->GetHeight();
            }
        } else if (label->GetWindow()->IsVisible()) {
            label->GetWindow()->Hide();
            growth -= label->GetWindow()->GetHeight();
        }
    }
    return growth;
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcMajorDescriptionPopupAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
