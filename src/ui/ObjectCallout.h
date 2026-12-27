#pragma once
#include "gz/cRZAutoRefCount.h"
#include "gz/cIGZWinText.h"

#include <cstdint>

class cIGZString;
class cITSObject;
class cITSObjectSelector;
namespace ifaces {
class cIGZWin;
}

// The window of a callout that describes an object: its name, its description, who made it, for the developers where it
// comes from, and its picture. Its script is the one that cTSWinProcInventoryPopup's callout has too.
// Inline in the game (cTSWinProcStackableInventoryPopup's 0x785351).
class ObjectCallout {
public:
    enum Control : uint32_t {
        kUnusedWindow1 = 0x1000, // always hidden
        kUnusedWindow2 = 0x2000,
        kNameText = 0x3000,
        kDescriptionText = 0x4000,
        kMakerText = 0x5000,
        kPathText = 0x6000,
        kPictureFrame = 0x8000,
        kPicture = 0x8001,
    };

    // `pointer`, the window's arrow, may be null.
    ObjectCallout(ifaces::cIGZWin *window, ifaces::cIGZWin *pointer);

    // The texts below each other. The answer is where the last one ends.
    int32_t ShowTexts(const cIGZString &name, const cIGZString &description, cITSObject *object,
                      cITSObjectSelector *objectInfo) const;
    // The height that a window needs whose content ends at `bottom`.
    int32_t GetHeightFor(int32_t bottom) const;
    void ShowPicture(cITSObject *object) const;
    void CenterPictureFrame() const;

private:
    cRZAutoRefCount<cIGZWinText> TextControl(uint32_t id) const;
    void HideUnusedWindows() const;
    int32_t ShowMaker(cITSObject *object, int32_t top) const;
    int32_t ShowPath(cITSObjectSelector *objectInfo, int32_t top) const;

    ifaces::cIGZWin *mWindow;
    ifaces::cIGZWin *mPointer;
    cRZAutoRefCount<cIGZWinText> mName;
    cRZAutoRefCount<cIGZWinText> mDescription;
    cRZAutoRefCount<cIGZWinText> mMaker;
    cRZAutoRefCount<cIGZWinText> mPath;
};
