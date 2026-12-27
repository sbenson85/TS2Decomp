// The page of a college student or graduate of cTSWinProcPanelJob (src/ui/cTSWinProcPanelJob.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelJob.h"

#include "game/vtable.h"
#include "gz/TiledBlit.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/RZTextParse.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h"
#include "ui/PanelJobParts.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinAnimatedBMP.h"

#include <algorithm>

using panel_job::FindDescendant;
using panel_job::Format;
using panel_job::kCollegeTexts;
using panel_job::Text;
using panel_job::WindowOf;

namespace {

// The controls of the page.
enum Control : uint32_t {
    kMajorPicture = 0x2ea70170,
    kYear = 0x2ea70172, // for a graduate, the honours
    kGradePoints = 0x2ea70173,
    kTask = 0x2ea70174,
    kExamHours = 0x2ea70175,
    kFinalGrade = 0x2ea70176, // only its size is set here
    kFinalGradeButton = 0x2ea70177,
    kGrade = 0x2ea70178,
    kScoreScale = 0x2ea70180, // as high as all the points of a semester
    kSemesters = 0x2ea70181,  // the column of the semesters, the first at the bottom
    kClassBarHost = 0x2ea70183,
    kSemesterLinesPicture = 0x2ea70185,
    kOldClassBarHost = 0x2ea7018a,
    kPassMark = 0x2ecd4029, // at the points it takes to pass
    kFailingPicture = 0x6ece8347,
    kPassingPicture = 0x8ece8354,
};

// The two windows as high as the semesters so far, each with the one that takes its place when the animation of a new
// semester has played.
struct LevelWindows {
    uint32_t mShown, mNext;
};
constexpr LevelWindows kLevelWindows[] = {{0x2ea70184, 0x2ea70189}, {0x2ea70182, 0x2ea70188}};

// Texts of kCollegeTexts.
constexpr uint16_t kHonoursTexts[] = {0xb, 0xc, 0xd}; // by cITSPerson::RankPersonData53, from 1
constexpr uint16_t kGraduatedText = 0xe;              // with honours
constexpr uint16_t kPlainlyGraduatedText = 0x1a;
constexpr uint16_t kYearTexts[] = {1, 3, 5, 7};
constexpr uint16_t kGradePointsText = 9; // whole and tenth
constexpr uint16_t kNoGradePointsText = 0x25;
constexpr uint16_t kGradeScaleText = 0x22;
constexpr uint16_t kFinalGradeText = 0xa;
constexpr uint16_t kFinalGradeTooltip = 0x19;
constexpr uint16_t kExamHoursTooltip = 0x15;

constexpr uint16_t kExamTakenFlag = 0x20; // of cITSPerson::GetPersonDataAD

// Shows or hides a window at once, although it fades otherwise.
void SetVisibleAtOnce(cIGZWin *window, bool visible)
{
    window->SetFlag(cGZWin::kFlagFades, 0);
    if (visible) window->SetVisible(1);
    else window->Hide();
}

void Fade(cIGZWin *window, bool visible)
{
    window->SetFlag(cGZWin::kFlagFades, 1);
    if (visible) window->SetVisible(1);
    else window->Hide();
}

// The lowest and the highest grade point average there is and one between them, as the game's texts give them for the
// language. Without a middle one it is below both, which InterpolatePersonData53 takes for none.
struct GradeScale {
    float mLowest = 0.0f, mHighest = 4.0f, mMiddle;

    GradeScale()
    {
        cRZString rest(Text(kCollegeTexts, kGradeScaleText).ToChar());
        cRZString number;
        const auto parse = [](const cRZString &text) { return static_cast<float>(rztext::ParseDouble(text.ToChar())); };
        const auto cutNumber = [&] {
            rzini::SplitOff(rest, ",", number);
            return !number.IsEmpty();
        };
        bool hasMiddle = false;
        if (cutNumber()) {
            mLowest = parse(number);
            if (cutNumber()) {
                mHighest = parse(number);
                hasMiddle = !rest.IsEmpty();
            } else if (!rest.IsEmpty()) {
                mHighest = parse(rest);
            }
        }
        mMiddle = hasMiddle ? parse(rest) : std::min(mHighest, mLowest) - 1.0f;
    }
};

// A bar of the class performance in the window `id`; false, with nothing in `bar`, when either is not there.
bool MakeClassBar(cIGZWin *page, uint32_t id, cRZAutoRefCount<cITSWinProcStepFillBar> &bar)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!page->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, host.AsPPVoid())) return false;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid,
                                                      bar.AsPPVoid())))
        return false;
    bar->SetOrientation(0);
    bar->SetStyle(1);
    host->SetWinProc(bar->AsWinProc());
    return true;
}

// The image of the bitmap window `id`, asked for once.
void LoadImage(cIGZWin *page, uint32_t id, cRZAutoRefCount<cIGZBuffer> &image)
{
    if (image) return;
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (page->GetChildInterfaceRecursive(id, cIGZWinBitmap::kIID, bitmap.AsPPVoid()))
        bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
}

// A new buffer in the colours of `like`; false when it cannot be made.
bool MakeBuffer(int32_t width, int32_t height, cIGZBuffer *like, cRZAutoRefCount<cIGZBuffer> &buffer)
{
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, buffer.AsPPVoid()))) return false;
    const cGZColorType colors = like->GetNativeColorType();
    return buffer->Init(width, height, colors.format, colors.bits);
}

constexpr uint32_t kDrawLock = 0x8010;

} // namespace

// The student's class performance and how far the studies are.
struct cTSWinProcPanelJob::Studies {
    int16_t mPerformance, mMostPerformance;
    int16_t mPassingPerformance;
    int32_t mSemester, mSemesterCount;
    cIGZWin *mColumn;
    int32_t mSemesterHeight;
    cGZRect mArea; // of the column, from the bottom up to the semester
};

void cTSWinProcPanelJob::ShowStudent(cIGZWin *page, bool newSim)
{
    if (!mPerson || !page) return;
    HideJobParts(false);
    cIGZWin *const studies = As<cIGZWin>(page->GetChildWindowFromID(kStudies));
    if (!studies) return;
    if (mPerson->GetMajorObjectInfo()) {
        studies->SetVisible(1);
        ShowStudies(studies, newSim);
    } else {
        studies->Hide();
    }
}

void cTSWinProcPanelJob::ShowStudies(cIGZWin *page, bool newSim)
{
    if (!page || !mPerson) return;
    ShowMajor(page);
    ShowGradePoints(page);
    const bool studying = !HasGraduated();
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(page);
    SetChildFlagNotify(window, kTask, studying, 0);
    SetChildFlagNotify(window, kExamHours, studying && !mShowsCustomText, 0);
    SetChildFlagNotify(window, kFinalGradeButton, studying, 0);
    SetChildFlagNotify(window, kFinalGrade, studying, 0);
    SetChildFlagNotify(window, kGrade, studying, 0);
    SetChildFlagNotify(window, kScoreScale, studying, 0);
    if (!studying) return;
    ShowSemesterWork(page);
    ShowProgress(page, newSim);
}

// The major with its picture, and the year or, for a graduate, the honours.
void cTSWinProcPanelJob::ShowMajor(cIGZWin *page)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (page->GetChildInterfaceRecursive(kMajorPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()))
        panel_job::ShowPicture(picture.Get(), mPerson->GetMajorObjectInfo());

    cRZAutoRefCount<cIGZWin> name;
    if (page->GetChildInterfaceRecursive(kMajorName, cIGZWin::kIid, name.AsPPVoid())) {
        cRZString major;
        mPerson->CopyMajorName(&major);
        name->SetCaption(ui_text::FormatMajorName(&major));
    }

    cRZAutoRefCount<cIGZWin> label;
    if (!page->GetChildInterfaceRecursive(kYear, cIGZWin::kIid, label.AsPPVoid())) return;
    if (!HasGraduated()) {
        const int year = std::clamp<int>(static_cast<int16_t>(mPerson->GetSemesterYear()), 1, 4);
        label->SetCaption(Text(kCollegeTexts, kYearTexts[year - 1]).AsInterface());
    } else if (const int16_t honours = mPerson->RankPersonData53()) {
        cRZString honoursText;
        if (honours >= 1 && honours <= 3) honoursText = Text(kCollegeTexts, kHonoursTexts[honours - 1]).ToChar();
        cRZString text;
        Format(text, kCollegeTexts, kGraduatedText, honoursText.ToChar());
        label->SetCaption(&text);
    } else {
        label->SetCaption(Text(kCollegeTexts, kPlainlyGraduatedText).AsInterface());
    }
}

void cTSWinProcPanelJob::ShowGradePoints(cIGZWin *page)
{
    cRZAutoRefCount<cIGZWin> label;
    if (!page->GetChildInterfaceRecursive(kGradePoints, cIGZWin::kIid, label.AsPPVoid())) return;
    const GradeScale scale;
    int16_t tenths = 0;
    cRZString text;
    if (mPerson->InterpolatePersonData53(scale.mLowest, scale.mHighest, scale.mMiddle, &tenths))
        Format(text, kCollegeTexts, kGradePointsText, tenths / 10, tenths % 10);
    else
        text = Text(kCollegeTexts, kNoGradePointsText).ToChar();
    label->SetCaption(&text);
}

// What there is to do this semester, when the exam is, and the grades.
void cTSWinProcPanelJob::ShowSemesterWork(cIGZWin *page)
{
    cRZAutoRefCount<cIGZWin> task;
    if (page->GetChildInterfaceRecursive(kTask, cIGZWin::kIid, task.AsPPVoid())) {
        cRZString text;
        if (mShowsCustomText) text.Copy(mCustomText);
        else mPerson->GetMajorSemesterText1(&text);
        task->SetCaption(&text);
    }

    cRZAutoRefCount<cIGZWin> examHours;
    if (page->GetChildInterfaceRecursive(kExamHours, cIGZWin::kIid, examHours.AsPPVoid())) {
        const int32_t start = mPerson->GetMajorConstant1002();
        const panel_job::Hours hours(start, mPerson->GetMajorConstant1003Total() - start);
        cRZString text;
        Format(text, panel_job::kJobTexts, panel_job::kHoursText, hours.mStart.ToChar(), hours.mEnd.ToChar());
        examHours->SetCaption(&text);
        Format(text, kCollegeTexts, kExamHoursTooltip, hours.mStart.ToChar(), hours.mEnd.ToChar());
        panel_job::SetTooltip(examHours.Get(), text);
    }

    const bool examTaken = (mPerson->GetPersonDataAD() & kExamTakenFlag) != 0;
    SetChildFlagNotify(As<ifaces::cIGZWin>(page), kFinalGradeButton, examTaken, 0);
    SetChildFlagNotify(As<ifaces::cIGZWin>(page), kFinalGrade, examTaken, 0);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (examTaken && page->GetChildInterfaceRecursive(kFinalGradeButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
        button->GetWindow()->SetCaption(Text(kCollegeTexts, kFinalGradeText).AsInterface());
        button->SizeToFit();
        cRZString tooltip;
        Format(tooltip, kCollegeTexts, kFinalGradeTooltip, panel_job::GradeText(mPerson->RankMajorConstant2002()).ToChar());
        button->SetTooltip(&tooltip);
        cRZAutoRefCount<cIGZWin> frame;
        if (page->GetChildInterfaceRecursive(kFinalGrade, cIGZWin::kIid, frame.AsPPVoid())) {
            frame->SetWidth(button->GetWindow()->GetWidth());
            frame->SetHeight(button->GetWindow()->GetHeight());
        }
    }

    cRZAutoRefCount<cIGZWin> grade;
    if (page->GetChildInterfaceRecursive(kGrade, cIGZWin::kIid, grade.AsPPVoid()))
        grade->SetCaption(panel_job::GradeText(mPerson->RankPersonData04()).AsInterface());
}

// ---- the progress ----------------------------------------------------------------------------------------------------

void cTSWinProcPanelJob::ShowProgress(cIGZWin *page, bool newSim)
{
    Studies studies;
    studies.mPassingPerformance = mPerson->GetMajorConstant2002_1();
    studies.mSemesterCount = static_cast<int16_t>(mPerson->FindMajorConstantAbove999());
    studies.mSemester = std::min<int32_t>(static_cast<int16_t>(mPerson->GetReversedADNibble()), studies.mSemesterCount);
    studies.mMostPerformance = mPerson->GetMajorConstantForAD();
    studies.mPerformance = std::min(static_cast<int16_t>(mPerson->GetPersonData04()), studies.mMostPerformance);
    studies.mColumn = FindDescendant(page, kSemesters);
    if (!studies.mColumn) return;
    // DEVIATION(ub-fix): 0x657119 divides by the number of semesters, which is 0 for a major without any (custom
    // content); there is no progress to show then.
    if (studies.mSemesterCount <= 0) return;
    const int32_t height = studies.mColumn->GetHeight();
    studies.mSemesterHeight = height / studies.mSemesterCount;
    const int32_t restHeight = height % studies.mSemesterCount;
    studies.mArea = {studies.mColumn->GetLeft(),
                     studies.mColumn->GetBottom() - studies.mSemesterHeight * studies.mSemester - restHeight,
                     studies.mColumn->GetRight(), studies.mColumn->GetBottom()};

    const bool newCount = newSim || studies.mSemesterCount != mShownSemesterCount;
    const bool newSemester = newCount || studies.mSemester != mShownSemester;
    if (newSemester) MoveLevelWindows(page, studies, newSim);
    if (newSemester || studies.mPerformance != mShownPerformance) UpdateClassBar(page, studies, newSim);
    if (mClassBar) {
        mClassBar->SetMin(0);
        mClassBar->SetMax(studies.mMostPerformance);
        mClassBar->SetStep(studies.mMostPerformance);
        mClassBar->SetValue(studies.mPerformance, false, !newSim);
    }
    if (newSemester) MovePassMark(page, studies);
    if (newCount) DrawSemesterLines(page, studies);
    mShownSemester = studies.mSemester;
    mShownSemesterCount = studies.mSemesterCount;
    mShownPerformance = studies.mPerformance;
}

// Shows how far the studies are: at once for another Sim, with an animation when the Sim has got there now.
void cTSWinProcPanelJob::MoveLevelWindows(cIGZWin *page, const Studies &studies, bool newSim)
{
    cRZAutoRefCount<cITSWinAnimatedBMP> animation;
    if (!page->GetChildInterfaceRecursive(kLevelAnimation, cITSWinAnimatedBMP::kIid, animation.AsPPVoid())) return;
    if (newSim) {
        animation->Stop();
    } else {
        cIGZWin *const window = As<cIGZWin>(animation->GetWindow());
        const int32_t margin = window->GetBottom() - studies.mColumn->GetBottom();
        const cGZRect area = {window->GetLeft(), studies.mArea.top - margin - 1, window->GetRight(),
                              studies.mArea.bottom + margin};
        window->SetAreaRect(&area.left);
        window->SetUserData(reinterpret_cast<uint32_t>(PanelWindow()));
        animation->Start();
    }
    for (const LevelWindows &windows : kLevelWindows) {
        cIGZWin *const shown = FindDescendant(page, windows.mShown);
        cIGZWin *const next = FindDescendant(page, windows.mNext);
        if (shown) {
            // DEVIATION(ub-fix): 0x657295 and 0x657301 take the area of the next window without a look whether it is there.
            if (newSim) shown->SetAreaRect(&studies.mArea.left);
            else if (next) shown->SetAreaRect(next->GetAreaPtr());
            SetVisibleAtOnce(shown, true);
        }
        if (next) {
            next->SetAreaRect(&studies.mArea.left);
            SetVisibleAtOnce(next, false);
        }
    }
}

void cTSWinProcPanelJob::FinishLevelAnimation()
{
    if (mOldClassBar) Fade(WindowOf(mOldClassBar.Get()), false);
    if (mClassBar) Fade(WindowOf(mClassBar.Get()), true);
    // DEVIATION(ub-fix): 0x655544 asks the Sim without a look whether it is still there; the animation may outlast it.
    if (!PanelWindow() || !mPerson) return;
    cIGZWin *const page = FindDescendant(PanelWindow(), HasGraduated() ? kGraduatePage : kStudentPage);
    cIGZWin *const studies = page ? As<cIGZWin>(page->GetChildWindowFromID(kStudies)) : nullptr;
    if (!studies) return;
    const auto fadeOver = [studies](const LevelWindows &windows) {
        if (cIGZWin *const shown = FindDescendant(studies, windows.mShown)) Fade(shown, false);
        if (cIGZWin *const next = FindDescendant(studies, windows.mNext)) Fade(next, true);
    };
    fadeOver(kLevelWindows[1]);
    fadeOver(kLevelWindows[0]);
}

// Makes the bar and its image fit the performance and the semester. When only the semester is new, the last bar stays
// until the animation has played.
void cTSWinProcPanelJob::UpdateClassBar(cIGZWin *page, const Studies &studies, bool newSim)
{
    if (!mClassBar && MakeClassBar(page, kClassBarHost, mClassBar)) mClassBarImage = mClassBar->GetImage();
    if (studies.mPerformance != mShownPerformance) {
        const bool passing = studies.mPerformance > studies.mPassingPerformance;
        cRZAutoRefCount<cIGZBuffer> &image = passing ? mPassingImage : mFailingImage;
        LoadImage(page, passing ? kPassingPicture : kFailingPicture, image);
        mClassBarImage = image;
    }
    if (!mOldClassBar) MakeClassBar(page, kOldClassBarHost, mOldClassBar);

    const bool keepsOld = !newSim && studies.mPerformance == mShownPerformance;
    if (keepsOld) {
        const cRZAutoRefCount<cITSWinProcStepFillBar> old = mOldClassBar;
        mOldClassBar = mClassBar;
        mClassBar = old;
    }
    cITSWinProcStepFillBar *const hidden = (keepsOld ? mClassBar : mOldClassBar).Get();
    cITSWinProcStepFillBar *const shown = (keepsOld ? mOldClassBar : mClassBar).Get();
    if (hidden) SetVisibleAtOnce(WindowOf(hidden), false);
    if (shown) SetVisibleAtOnce(WindowOf(shown), true);
    if (!mClassBar) return;
    WindowOf(mClassBar.Get())->SetAreaRect(&studies.mArea.left);
    if (mClassBarImage) FrameClassBar(studies);
}

void cTSWinProcPanelJob::FrameClassBar(const Studies &studies)
{
    cRZAutoRefCount<cIGZBuffer> image;
    if (!MakeBuffer(studies.mArea.right - studies.mArea.left, studies.mArea.bottom - studies.mArea.top, mClassBarImage.Get(),
                    image))
        return;
    if (image->Lock(kDrawLock)) {
        cGZRect piece = *mClassBarImage->GetBoundsPtr();
        piece.right /= 3;
        piece.bottom /= 3;
        BlitNinePieces(image.Get(), mClassBarImage.Get(), &piece, image->GetBoundsPtr(), true);
        image->Unlock(kDrawLock);
    }
    mClassBar->SetImage(image.Get());
}

void cTSWinProcPanelJob::MovePassMark(cIGZWin *page, const Studies &studies)
{
    constexpr int32_t kAllPoints = 1000;
    constexpr int32_t kMarkRise = 2; // so that its middle is at the points
    cRZAutoRefCount<cIGZWinBitmap> mark;
    if (!page->GetChildInterfaceRecursive(kPassMark, cIGZWinBitmap::kIID, mark.AsPPVoid())) return;
    cRZAutoRefCount<cIGZWin> scale;
    if (!page->GetChildInterfaceRecursive(kScoreScale, cIGZWin::kIid, scale.AsPPVoid())) return;
    const int32_t y = scale->GetHeight() * (kAllPoints - studies.mPassingPerformance) / kAllPoints;
    WindowOf(mark.Get())->MoveTo(WindowOf(mark.Get())->GetLeft(), y - kMarkRise);
}

// Draws a line between each two semesters.
void cTSWinProcPanelJob::DrawSemesterLines(cIGZWin *page, const Studies &studies)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!page->GetChildInterfaceRecursive(kSemesterLinesPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    WindowOf(picture.Get())->SetAreaRect(studies.mColumn->GetAreaPtr());
    if (!mSemesterLine) picture->GetImage(cIGZBuffer::kIid, mSemesterLine.AsPPVoid());
    if (!mSemesterLine) return;
    if (!mSemesterLines &&
        MakeBuffer(studies.mColumn->GetWidth(), studies.mColumn->GetHeight(), mSemesterLine.Get(), mSemesterLines))
        picture->SetImage(panel_job::AsImage(mSemesterLines.Get()));
    if (!mSemesterLines || !mSemesterLines->Lock(kDrawLock)) return;
    mSemesterLines->Fill(0, nullptr);
    for (int32_t semester = 1; semester < studies.mSemesterCount; ++semester) {
        const int32_t y = semester * studies.mSemesterHeight - 1;
        const auto width = static_cast<int32_t>(mSemesterLine->GetWidth());
        const auto height = static_cast<int32_t>(mSemesterLine->GetHeight());
        const cGZRect line = {0, y, width, y + height};
        mSemesterLines->Blt(mSemesterLine.Get(), mSemesterLine->GetBoundsPtr(), &line, nullptr);
    }
    mSemesterLines->Unlock(kDrawLock);
    WindowOf(picture.Get())->SetNeedsRedraw();
}
