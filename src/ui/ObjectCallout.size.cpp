// The window of a callout that describes an object (src/ui/ObjectCallout.h).
#include "ui/ObjectCallout.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h" // cIGZPropertySetString
#include "gz/cIGZBuffer.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "ui/cTSUIThumbnailService.h"

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kMakerAttribute = 99; // the neighbour who crafted the object, 0 for a bought one
constexpr uint32_t kObjectPicture = 2;   // the instance of an object's own picture in its package
constexpr int32_t kPathGap = 5;
constexpr int32_t kPointerOverlap = 2;
constexpr int32_t kFrameOffset = 2;

// The developers' setting that shows the file an object comes from.
bool IsPathShown()
{
    ScopedRef service{};
    AcquireSettingsService(&service);
    gz::AnyBoolean shown(false);
    bool isSet = false;
    if (service.mObject) {
        const GZServiceString name("showObjectPath");
        isSet = static_cast<cIGZPropertySetString *>(service.mObject)->GetPropertyValue(&name, &shown);
    }
    service.ReleaseObject();
    return isSet && shown.mValue;
}

// Where the object comes from: its package's path without the first of the parts that '+' separates, each of the others on
// a line of its own.
cRZString PathTextOf(cITSObjectSelector *objectInfo)
{
    cRZString text;
    if (!IsPathShown() || !objectInfo) return text;
    cITSObjectFileRef *const package = objectInfo->GetSourceFileRef();
    if (!package) return text;
    cRZString rest;
    package->GetPath(&rest);
    cRZString part;
    rzini::SplitOff(rest, "+", part);
    while (!rest.IsEmpty()) {
        rzini::SplitOff(rest, "+", part);
        const bool isLast = part.IsEmpty();
        if (isLast && rest.IsEmpty()) break;
        text.Append(isLast ? rest : part);
        text += "\n";
        if (isLast) break;
    }
    return text;
}

ifaces::cIGZWin *WindowOf(cIGZWinText *text) { return As<ifaces::cIGZWin>(text->GetWindow()); }

void MoveBelow(cIGZWinText *text, int32_t top)
{
    ifaces::cIGZWin *const window = WindowOf(text);
    window->MoveTo(window->GetLeft(), top);
}

// The answer is where the text ends.
int32_t SetText(cIGZWinText *text, const cIGZString &caption)
{
    text->SetCaption(&caption);
    text->SizeToText(false, false);
    return WindowOf(text)->GetBottom();
}

} // namespace

ObjectCallout::ObjectCallout(ifaces::cIGZWin *window, ifaces::cIGZWin *pointer)
    : mWindow(window), mPointer(pointer), mName(TextControl(kNameText)), mDescription(TextControl(kDescriptionText)),
      mMaker(TextControl(kMakerText)), mPath(TextControl(kPathText))
{
}

cRZAutoRefCount<cIGZWinText> ObjectCallout::TextControl(uint32_t id) const
{
    cRZAutoRefCount<cIGZWinText> text;
    mWindow->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

void ObjectCallout::HideUnusedWindows() const
{
    for (const uint32_t id : {kUnusedWindow1, kUnusedWindow2}) {
        cRZAutoRefCount<ifaces::cIGZWin> unused;
        mWindow->GetChildInterface(id, kWindowIid, unused.AsPPVoid());
        if (unused) unused->Hide();
    }
}

int32_t ObjectCallout::ShowTexts(const cIGZString &name, const cIGZString &description, cITSObject *object,
                                 cITSObjectSelector *objectInfo) const
{
    HideUnusedWindows();
    int32_t bottom = 0;
    if (mName) bottom = SetText(mName.Get(), name);
    if (mDescription) {
        MoveBelow(mDescription.Get(), bottom);
        bottom = SetText(mDescription.Get(), description);
    }
    if (mMaker) bottom = ShowMaker(object, bottom);
    if (mPath) bottom = ShowPath(objectInfo, bottom);
    return bottom;
}

// The first name of the neighbour whose craft the object is; hidden for any other object.
int32_t ObjectCallout::ShowMaker(cITSObject *object, int32_t top) const
{
    ifaces::cIGZWin *const window = WindowOf(mMaker.Get());
    window->Hide();
    const uint16_t maker = object->GetAttribute(kMakerAttribute);
    if (!maker) return top;
    window->SetVisible(1);
    MoveBelow(mMaker.Get(), top);
    if (ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(static_cast<int16_t>(maker), 1)) {
        cRZString firstName;
        neighbor->GetPersonData()->GetFirstName(&firstName);
        mMaker->SetCaption(&firstName);
    }
    mMaker->SizeToText(false, false);
    return window->GetBottom();
}

int32_t ObjectCallout::ShowPath(cITSObjectSelector *objectInfo, int32_t top) const
{
    const cRZString path = PathTextOf(objectInfo);
    if (path.IsEmpty()) {
        WindowOf(mPath.Get())->Hide();
        return top;
    }
    WindowOf(mPath.Get())->SetVisible(1);
    MoveBelow(mPath.Get(), top + kPathGap);
    return SetText(mPath.Get(), path);
}

int32_t ObjectCallout::GetHeightFor(int32_t bottom) const
{
    int32_t height = bottom;
    if (mName) height += WindowOf(mName.Get())->GetTop();
    if (mPointer) height += mPointer->GetHeight() - kPointerOverlap;
    return height;
}

void ObjectCallout::ShowPicture(cITSObject *object) const
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return;
    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    if (const auto picture = MakeObjectPicture(thumbnails, control.Get(), object, kObjectPicture)) {
        window->SetVisible(1);
        control->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        window->Hide();
    }
}

void ObjectCallout::CenterPictureFrame() const
{
    const cRZAutoRefCount<ifaces::cIGZWin> frame(static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromID(kPictureFrame)));
    if (!frame) return;
    const int32_t pointerHeight = mPointer ? mPointer->GetHeight() : 0;
    const int32_t space = mWindow->GetHeight() - pointerHeight - frame->GetHeight();
    frame->MoveTo(frame->GetLeft(), space / 2 + kFrameOffset);
}
