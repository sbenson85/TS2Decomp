#pragma once
// What the storytelling album's viewer, bins and thumbnails share: the album manager, the parts of a picture's file name,
// showing a picture in a script's bitmap window, and the messages the windows post each other.
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinBitmap.h"

#include <cstdint>

class cIGZMessageServer2;

namespace ifaces {
class cIGZWin;
}

namespace nTSUI {
class cIAlbumManager;
}

namespace nTSUI::album {

// A picture's files are "<letter>snapshot_<album>_<number>.jpg" and "<letter>thumbnail_<album>_<number>.jpg", the numbers
// hexadecimal. The letter is the kind of neighbourhood it was taken in (GetNeighborhoodKindLetter); older ones have none.
inline constexpr char kSnapshotPrefix[] = "snapshot_";
inline constexpr char kThumbnailPrefix[] = "thumbnail_";

uint32_t PictureNumber(const cRZString &fileName);
uint32_t PictureAlbumId(const cRZString &fileName);

// What comes before `delimiter` in `text`, which keeps what comes after it. Without the delimiter `text` stays whole and the
// answer is empty.
cRZString SplitOff(cRZString &text, const char *delimiter);

// The UI's album manager; null without the UI services.
cIAlbumManager *AlbumManager();

// The picture file at `path`; null when it does not load.
cRZAutoRefCount<cIGZBuffer> LoadedPicture(const cRZString &path);

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap);

// Shows `picture` in a bitmap window, scaled to `width` by `height` and with the alpha of `mask`, when there is one.
void ShowPicture(cIGZWinBitmap *bitmap, cIGZBuffer *picture, uint32_t width, uint32_t height, cIGZBuffer *mask);
// The same, scaled to the window's own size.
void ShowPicture(cIGZWinBitmap *bitmap, cIGZBuffer *picture, cIGZBuffer *mask);

// Shows the badge of the holiday destination a picture's letter stands for and hides the others.
struct KindBadges {
    cIGZWinBitmap *tropical;
    cIGZWinBitmap *mountain;
    cIGZWinBitmap *farEast;

    void Show(const cRZString &letter) const;
};

// What the album's windows tell each other (types of standard messages).
enum AlbumMessage : uint32_t {
    kMsgSnapshotPicked = 0x0977cae0,       // data 1 the snapshot's place in its bin, the string its thumbnail's file name
    kMsgDeleteSnapshot = 0xad6c1a20,       // the bin's delete button; data 1 the selected snapshot
    kMsgShotPicked = 0xcdecfa41,           // a shot of the album's
    kMsgBlogEntryPicked = 0x2dee4658,      // data 1 the entry's index
    kMsgAlbumEntryRemoved = 0xcded0e1a,
    kMsgHighlightBlogEntry = 0x0dee4650,   // shows the blog's selected entry as such
    kMsgViewerClosed = 0x4cd707dd,
};
cIGZMessageServer2 *MessageServer();
cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type);
void Post(const cRZAutoRefCount<cRZMessage2Standard> &message);
void Post(uint32_t type);
void Post(uint32_t type, uint32_t data1);

} // namespace nTSUI::album
