// The album windows' shared code (src/ui/AlbumPictures.h).
#include "ui/AlbumPictures.h"

#include "gz/GZCOM.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "misc/HexParse.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

namespace nTSUI::album {

namespace {

constexpr uint32_t kJpegFormat = 2; // of Gimex
constexpr uint32_t kArgbFormat = 9, kArgbBits = 32; // of cIGZBuffer

// The eight digits that begin `fromEnd` characters before the end.
uint32_t NumberBeforeEnd(const cRZString &text, uint32_t fromEnd)
{
    const cRZString tail = BuiltString([&](cRZString *out) { Sub(text).Right(out, fromEnd); });
    return hexparse::ParseHex32(BuiltString([&](cRZString *out) { Sub(tail).Left(out, 8); }).ToChar());
}

} // namespace

uint32_t PictureNumber(const cRZString &fileName) { return NumberBeforeEnd(fileName, sizeof "00000000.jpg" - 1); }
uint32_t PictureAlbumId(const cRZString &fileName) { return NumberBeforeEnd(fileName, sizeof "00000000_00000000.jpg" - 1); }

cRZString SplitOff(cRZString &text, const char *delimiter)
{
    cRZString before;
    rzini::SplitOff(text, delimiter, before);
    return before;
}

cIAlbumManager *AlbumManager()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cIAlbumManager *>(services->GetService5()) : nullptr;
}

cRZAutoRefCount<cIGZBuffer> LoadedPicture(const cRZString &path)
{
    cRZAutoRefCount<cIGZBuffer> picture;
    LoadPicture(path.ToChar(), kJpegFormat, picture.AsOut());
    return picture;
}

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<ifaces::cIGZWin *>(bitmap->GetWindow()); }

void ShowPicture(cIGZWinBitmap *bitmap, cIGZBuffer *picture, uint32_t width, uint32_t height, cIGZBuffer *mask)
{
    cRZAutoRefCount<cIGZBuffer> scaled;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, scaled.AsPPVoid());
    scaled->Init(width, height, kArgbFormat, kArgbBits);
    ui_image::ResampleBuffer(scaled.Get(), picture, false);
    if (mask) ui_image::ApplyAlphaMask(mask, scaled.Get());
    bitmap->SetImage(reinterpret_cast<cIGZLegacyImage *>(scaled.Get()));
    WindowOf(bitmap)->SetVisible(1);
}

void ShowPicture(cIGZWinBitmap *bitmap, cIGZBuffer *picture, cIGZBuffer *mask)
{
    ifaces::cIGZWin *const window = WindowOf(bitmap);
    ShowPicture(bitmap, picture, window->GetWidth(), window->GetHeight(), mask);
}

void KindBadges::Show(const cRZString &letter) const
{
    const struct {
        const char *letter;
        cIGZWinBitmap *badge;
    } badges[] = {{"t", tropical}, {"m", mountain}, {"f", farEast}};
    for (const auto &kind : badges) {
        if (letter.mString == kind.letter) {
            WindowOf(kind.badge)->SetVisible(1);
        } else {
            WindowOf(kind.badge)->Hide();
        }
    }
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

void Post(const cRZAutoRefCount<cRZMessage2Standard> &message)
{
    MessageServer()->MessagePost(message.Get(), false);
}

void Post(uint32_t type) { Post(NewMessage(type)); }

void Post(uint32_t type, uint32_t data1)
{
    const auto message = NewMessage(type);
    message->SetData1(data1);
    Post(message);
}

} // namespace nTSUI::album
