// What the parser of an HTML page makes its elements with: fonts and bullets; and the tags it passes over.
#include "gz/cHTMLDocument.h"

#include "gz/GZCOM.h"
#include "gz/cGZDrawContext.h"
#include "gz/cHTMLIMG.h"
#include "gz/cIGZFontSys.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>

namespace {

constexpr uint32_t kBufferClass = 0xc470d325; // cGZBuffer
constexpr uint32_t kDrawContextClass = 0xae6320e; // cGZDrawContext
constexpr uint32_t kDisplayFormat = 3; // cGZColorType: whatever the display's is
constexpr uint32_t kEllipse = 5;       // cIGZDrawContext::DrawPrimitives: between two corners

} // namespace

cIGZFont *cHTMLDocument::GetFont(const TextStyle &style)
{
    ScopedRef service;
    AcquireFontSysService(&service);
    auto *const fonts = static_cast<cIGZFontSys *>(service.mObject);
    const auto find = [&](const cRZString &face, uint32_t group) {
        return fonts->FindFont(&face, group, style.size, style.flags, true);
    };

    cIGZFont *font = nullptr;
    const std::string &faces = style.face.mString;
    cRZString face;
    uint32_t unusedSize;
    if (faces.empty() && (style.useDocumentFont & kProportionalFont)) {
        GetProportionalFont(&face, &unusedSize);
        font = find(face, 0);
    } else if (faces.empty() && (style.useDocumentFont & kFixedFont)) {
        GetFixedFont(&face, &unusedSize);
        font = find(face, 0);
    } else {
        size_t begin = 0;
        size_t comma = faces.find(',');
        while (!faces.empty()) {
            const size_t end = std::min(comma, faces.size());
            face.mString.assign(faces, begin, end - begin);
            font = find(face, 0);
            if (font || end == faces.size()) break;
            begin = end + 1;
            // ORIGINAL-BUG: the arguments are the wrong way round (0x97f1db), so no comma but the first is found and all that
            // follows it is asked for as one face
            comma = faces.find(static_cast<char>(begin), ',');
        }
        if (!font) font = find(cRZString(), style.useDocumentFont);
    }
    service.ReleaseObject();
    return font;
}

cIGZBuffer *cHTMLDocument::FindBullet(uint32_t size, BulletShape shape, uint32_t color)
{
    for (const Bullet &bullet : Bullets()) {
        if (bullet.shape == shape && bullet.size == size && bullet.color == color) return bullet.image;
    }
    return nullptr;
}

cIGZBuffer *cHTMLDocument::DrawBullet(uint32_t size, BulletShape shape, uint32_t color)
{
    cRZAutoRefCount<cIGZBuffer> image;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kBufferClass, cIGZBuffer::kIid, image.AsPPVoid()))) return nullptr;
    // The space around the disc keeps it off the text.
    if (!image->Init(size + 4, size + 2, kDisplayFormat, ColorFormatBits(kDisplayFormat))) return nullptr;
    cRZAutoRefCount<cIGZDrawContext> context;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kDrawContextClass, cIGZDrawContext::kIid, context.AsPPVoid()))) {
        return nullptr;
    }

    context->SetTarget(image.Get());
    context->SetColor(0);
    context->FillClip();
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    mGraphicSystem->ConvertNativeToRGB(color, &red, &green, &blue);
    context->SetColor(0xff000000u | red << 16 | green << 8 | blue);
    if (shape == kDisc) {
        const float corners[] = {0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size)};
        context->DrawPrimitives(kEllipse, corners, 2);
    }
    context = nullptr;
    image->AddRef(); // the list's
    Bullets().push_back({size, shape, color, image.Get()});
    return image.Get();
}

cHTMLIMG *cHTMLDocument::MakeBullet(BulletShape shape)
{
    const uint32_t size = std::max(mStyle.size / 2, 1u);
    cIGZBuffer *image = FindBullet(size, shape, mStyle.color);
    if (!image) image = DrawBullet(size, shape, mStyle.color);
    if (!image) return nullptr;

    auto *const bullet = new cHTMLIMG;
    bullet->mLineAlignment = mAlignment;
    bullet->SetImage(image, nullptr, 0);
    return bullet;
}

bool cHTMLDocument::SkipAddress(cHTMLContainerElement *) { return SkipTo(htmltags::kAddressEnd); }
bool cHTMLDocument::SkipBDO(cHTMLContainerElement *) { return SkipTo(htmltags::kBDOEnd); }
bool cHTMLDocument::SkipButton(cHTMLContainerElement *) { return SkipTo(htmltags::kButtonEnd); }
bool cHTMLDocument::SkipCaption(cHTMLContainerElement *) { return SkipTo(htmltags::kCaptionEnd); }
bool cHTMLDocument::SkipDir(cHTMLContainerElement *) { return SkipTo(htmltags::kDirEnd); }
bool cHTMLDocument::SkipFieldSet(cHTMLContainerElement *) { return SkipTo(htmltags::kFieldSetEnd); }
bool cHTMLDocument::SkipLabel(cHTMLContainerElement *) { return SkipTo(htmltags::kLabelEnd); }
bool cHTMLDocument::SkipMenu(cHTMLContainerElement *) { return SkipTo(htmltags::kMenuEnd); }
bool cHTMLDocument::SkipNoScript(cHTMLContainerElement *) { return SkipTo(htmltags::kNoScriptEnd); }
bool cHTMLDocument::SkipObject(cHTMLContainerElement *) { return SkipTo(htmltags::kObjectEnd); }
bool cHTMLDocument::SkipOptGroup(cHTMLContainerElement *) { return SkipTo(htmltags::kOptGroupEnd); }
bool cHTMLDocument::SkipQ(cHTMLContainerElement *) { return SkipTo(htmltags::kQEnd); }
bool cHTMLDocument::SkipSub(cHTMLContainerElement *) { return SkipTo(htmltags::kSubEnd); }
bool cHTMLDocument::SkipSup(cHTMLContainerElement *) { return SkipTo(htmltags::kSupEnd); }
bool cHTMLDocument::SkipTextArea(cHTMLContainerElement *) { return SkipTo(htmltags::kTextAreaEnd); }
