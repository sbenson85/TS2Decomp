// The legacy script writer's common attributes (lane WA, foundations): src/gz/cGZLegacyScriptWriter.h. Built for size, as
// the game's.
#include "gz/cGZLegacyScriptWriter.h"

#include "gz/cGZLegacyControl.h" // cGZLegacyTextList
#include "gz/cGZLegacyScriptWriterInternal.h"
#include "ifaces/cIGZWin.h"
#include "rz/cIGZVariant.h"

#include <cstdint>

namespace {

using legacy_script::Of;
using legacy_script::Text;

constexpr uint32_t kCaptionResourceProperty = 0x0b31771a;
constexpr uint32_t kTooltipProperty = 0xbaca6879;
constexpr uint32_t kTooltipSourceHasTexts = 0x10; // in the variant's type tag
constexpr uint32_t kWParamPropertyFirst = 0x03000000;
constexpr uint32_t kWParamPropertyLast = 0x0300ffff;

enum VariantTag : uint32_t {
    kTagBool = 1,
    kTagUint8 = 2,
    kTagSint8 = 3,
    kTagUint16 = 4,
    kTagSint16 = 5,
    kTagUint32 = 6,
    kTagSint32 = 7,
    kTagUint64 = 8,
    kTagSint64 = 9,
    kTagFloat32 = 10,
    kTagFloat64 = 11,
    kTagCharArray = 0x800c,
    kTagRZCharArray = 0x800e,
};

// A copy of a counted text, the way the original builds it (0x144f2a), destroyed at the end of the scope.
struct CopiedText {
    union {
        cRZString mText;
    };
    explicit CopiedText(const cIGZString &source) { mText.Construct(source); }
    CopiedText(const CopiedText &) = delete;
    CopiedText &operator=(const CopiedText &) = delete;
    ~CopiedText() { mText.Destruct(); }
};

// The tooltip texts' attribute names, in the order of the texts.
constexpr const char *kTooltipNames[8] = {"comments",    "commentslmd", "commentsrmd", "commentslmu",
                                          "commentsrmu", "commentsmm",  "commentsku",  "commentskd"};

// The yes/no flags the window writes whatever their value (mask and attribute name), then the ones written only when
// they are set (the default is "no").
struct WindowFlag {
    uint32_t mask;
    const char *name;
};
constexpr WindowFlag kAlwaysFlags[] = {
    {0x1, "winflag_visible"},          {0x2, "winflag_enabled"},        {0x100, "winflag_moveable"},
    {0x800, "winflag_sortable"},       {0x10000, "winflag_pbuff"},      {0x20000, "winflag_pbufftrans"},
    {0x40000, "winflag_pbufferase"},   {0x4, "winflag_alphablend"},     {0x8000, "winflag_acceptfocus"},
    {0x80000, "winflag_mousetrans"},   {0x200000, "winflag_ignoremouse"},
};
constexpr WindowFlag kChangedFlags[] = {
    {0x40, "winflag_premulalpha"},       {0x8000000, "winflag_delayedplot"},   {0x80, "winflag_container"},
    {0x20, "winflag_fadeeffects"},       {0x10, "winflag_relativeright"},      {0x2000000, "winflag_relativewidth"},
    {0x800000, "winflag_relativebottom"}, {0x1000000, "winflag_relativeheight"},
};

} // namespace

bool __cdecl WriteWindowPropertyVisitor(ifaces::cIGZWin *, uint32_t id, cIGZVariant *value, cRZString *out)
{
    if (id < kWParamPropertyFirst || id > kWParamPropertyLast) return true;

    LegacyText formatted;
    switch (value->GetType()) {
    case kTagBool:
        // ORIGINAL-BUG: 0x86e80d reads AsUint32Ref (slot 78, 0x138) as a 32-bit int with %d rather than
        // AsBoolRef (slot 68).
        formatted.mText.Sprintf("0x%08x,bool,%d", id, *value->AsUint32Ref());
        break;
    case kTagUint8:
        formatted.mText.Sprintf("0x%08x,uint8,%u", id, static_cast<uint32_t>(*value->AsUint8Ref()));
        break;
    case kTagSint8:
        formatted.mText.Sprintf("0x%08x,sint8,%d", id, static_cast<int32_t>(*value->AsSint8Ref()));
        break;
    case kTagUint16:
        formatted.mText.Sprintf("0x%08x,uint16,%u", id, static_cast<uint32_t>(*value->AsUint16Ref()));
        break;
    case kTagSint16:
        formatted.mText.Sprintf("0x%08x,sint16,%d", id, static_cast<int32_t>(*value->AsSint16Ref()));
        break;
    case kTagUint32:
        formatted.mText.Sprintf("0x%08x,uint32,%u", id, *value->AsUint32Ref());
        break;
    case kTagSint32:
        formatted.mText.Sprintf("0x%08x,sint32,%d", id, *value->AsSint32Ref());
        break;
    case kTagUint64:
        formatted.mText.Sprintf("0x%08x,uint64,%llu", id, *value->AsUint64Ref());
        break;
    case kTagSint64:
        formatted.mText.Sprintf("0x%08x,sint64,%lld", id, *value->AsSint64Ref());
        break;
    case kTagFloat32:
        formatted.mText.Sprintf("0x%08x,float32,%f", id, static_cast<double>(*value->AsFloat32Ref()));
        break;
    case kTagFloat64:
        formatted.mText.Sprintf("0x%08x,float64,%f", id, *value->AsFloat64Ref());
        break;
    case kTagCharArray:
    case kTagRZCharArray: {
        LegacyText text;
        value->GetValString(text.mText, 0, ' ');
        formatted.mText.Sprintf("0x%08x,string,%s", id, text.mText.ToChar());
        break;
    }
    default:
        return true;
    }

    AppendQuotedAttribute(out, Of(Text("wparam")), &formatted.mText);
    return true;
}

void __cdecl WriteWindowAttributes(ifaces::cIGZWin *window, cRZString *out)
{
    if (window->GetID() != 0) AppendHexAttribute(out, Of(Text("id")), window->GetID());

    // The area: the getters are called bottom first.
    const int32_t bottom = window->GetBottom();
    const int32_t right = window->GetRight();
    const int32_t top = window->GetTop();
    const int32_t left = window->GetLeft();
    AppendRectAttribute(out, Of(Text("area")), left, top, right, bottom);

    // The fill colour.
    uint8_t red, green, blue;
    window->GetBackgroundRGB(&red, &green, &blue);
    AppendColorAttribute(out, Of(Text("fillcolor")), red, green, blue);

    if (static_cast<cIGZString *>(window->GetCaption())->Strlen() != 0) {
        CopiedText caption(*static_cast<cIGZString *>(window->GetCaption()));
        AppendQuotedAttribute(out, Of(Text("caption")), &caption.mText);
    }

    uint32_t resource[4] = {};
    if (GetKeyProperty(window, kCaptionResourceProperty, resource) && (resource[2] != 0 || resource[1] != 0))
        AppendKeyAttribute(out, Of(Text("captionres")), resource[1], resource[2]);

    // The tooltip texts: the property's variant, when it has texts, gives a list of eight; each non-empty one is written.
    cIGZVariant *value = nullptr;
    if (window->GetProperty(kTooltipProperty, &value)) {
        if (value->GetType() & kTooltipSourceHasTexts) {
            void *rawList = nullptr;
            if (value->GetValUnknown(1, &rawList)) {
                auto *const list = static_cast<cGZLegacyTextList *>(rawList);
                for (int i = 0; i < 8; ++i) {
                    cRZString *tooltipText = &list->mTexts.mFirst[i];
                    if (tooltipText->Strlen() != 0) AppendQuotedAttribute(out, Of(Text(kTooltipNames[i])), tooltipText);
                }
                list->Release();
            }
        }
        value->Release();
    }

    window->VisitProperties(reinterpret_cast<void *>(&WriteWindowPropertyVisitor), out);

    for (const WindowFlag &flag : kAlwaysFlags) {
        Text name(flag.name);
        AppendBoolAttribute(out, Of(name), window->IsFlagSet(flag.mask));
    }
    for (const WindowFlag &flag : kChangedFlags) {
        Text name(flag.name);
        AppendChangedBoolAttribute(out, Of(name), window->IsFlagSet(flag.mask), false);
    }
}
