// The window classes' handlers of cGZLegacyControl, F6 part 5 (lane MK): the option group, then (further down) the rest of
// the list. Built for size, as the game's. src/gz/cGZLegacyHandlers.h has the faces and the handlers' notes.
#include "gz/cGZLegacyHandlersInternal.h"

#include "game/original.h"
#include "game/vtable.h" // As
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h" // cGZRect
#include "gz/cIGZCOMDirector.h"
#include "rz/StaticGetters.h" // GetCOMDirector
#include "ifaces/cIGZWin.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZIniFile.h" // cRZIniStringHelpers::SplitOff
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "rz/RZCOMDllDirectorShape.h"

#include <cstdio>

#pragma warning(disable : 4996) // sscanf, as the game calls it

using namespace legacyhandlers;

namespace {

// ---- GZWinOptGrp's attributes (RegisterOptGrp 0x8614af) ----
constexpr uint32_t kMainCaptionAttribute = 0xf00;
constexpr uint32_t kItemCaptionAttribute = 0xf01;
constexpr uint32_t kDrawFillAttribute = 0xf02;
constexpr uint32_t kOutlineAttribute = 0xf019;
constexpr uint32_t kLabelFontAttribute = 0xf03;
constexpr uint32_t kButtonFontAttribute = 0xf04;
constexpr uint32_t kLabelColorAttribute = 0xf05; // 0xf05..0xf09: consecutive
constexpr uint32_t kColorCount = 5;
constexpr uint32_t kCaptionResourceAttribute = 0xf0a;
constexpr uint32_t kBackImageAttribute = 0xf0b;
constexpr uint32_t kAutofillTypeAttribute = 0xf0c;
constexpr uint32_t kOptionAttribute = 0xf0d;
constexpr uint32_t kAutomaticAttribute = 0xf0e;
constexpr uint32_t kAutofillSizeAttribute = 0xf10;
constexpr uint32_t kOptionMoveToAttribute = 0xf11;
constexpr uint32_t kOptionSetSizeAttribute = 0xf12;
constexpr uint32_t kGroupColorsAttribute = 0x40c;
constexpr uint32_t kInitSelectionAttribute = 0x501;
constexpr uint32_t kCaptionKeyProperty = 0x4a4af4ac;
constexpr uint32_t kBackImageKeyProperty = 0x2b343bec;
constexpr uint32_t kOptionMarkProperty = 0xdab5167e;
constexpr uint32_t kUntypedBytes = 0x8000; // the bytes variants' tag (cRZVariant ORs in the array bit)
constexpr uint32_t kAutofillAutomatic = 0;
constexpr uint32_t kAutofillManual = 1;
constexpr char kOptionSeparator[] = ":";
constexpr int32_t kDefaultImageRect[4] = {0, 0, 1, 1};

struct FlagAttribute {
    uint32_t attribute;
    uint32_t mask;
};
constexpr FlagAttribute kFlagAttributes[] = {
    {kMainCaptionAttribute, cIGZWinOptGrp::kFlagMainCaption},
    {kItemCaptionAttribute, cIGZWinOptGrp::kFlagItemCaption},
    {kDrawFillAttribute, cIGZWinOptGrp::kFlagDrawFill},
    {kOutlineAttribute, cIGZWinOptGrp::kFlagOutline},
};

// SplitOff's out: raw memory until the callee constructs it.
struct SplitPiece {
    union {
        cRZString mText;
    };
    SplitPiece() {}
    SplitPiece(const SplitPiece &) = delete;
    SplitPiece &operator=(const SplitPiece &) = delete;
    ~SplitPiece() { mText.Destruct(); }
};

// The text of `rest` up to the first separator goes to `piece` (and leaves `rest`).
void TakePiece(LegacyText &rest, LegacyText &piece)
{
    SplitPiece split;
    reinterpret_cast<cRZIniStringHelpers *>(&rest.mText)->SplitOff(&split.mText, kOptionSeparator);
    piece.mText.mString = split.mText.mString;
}

// A font attribute of the group (a number: the UI defaults service's font on the face and the number kept as the window's
// font property `index`; a text: the property only; none: nothing).
template <class Set>
void ApplyGroupFont(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, uint32_t attribute, int32_t index,
                    LegacyText &text, Set set)
{
    uint32_t value;
    if (FindUint32Attribute(attributes, attribute, &value)) {
        set(UIDefaults()->GetFont(value));
        SetUint32WindowProperty(window, value, index);
    } else if (FindTextAttribute(attributes, attribute, &text.mText)) {
        SetTextWindowProperty(window, &text.mText, index);
    }
}

void ApplyGroupFirstPass(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, cIGZWinOptGrp *face)
{
    uint32_t value;
    for (const FlagAttribute &flag : kFlagAttributes) {
        if (FindUint32Attribute(attributes, flag.attribute, &value)) face->SetFlag(flag.mask, value == 1);
    }
    int32_t x, y;
    if (FindPairAttribute(attributes, legacyattr::kGutters, &x, &y)) face->SetGutters(x, y);

    LegacyText fontText;
    ApplyGroupFont(window, attributes, kLabelFontAttribute, 0, fontText,
                   [face](cIGZFont *font) { face->SetLabelFont(font); });
    ApplyGroupFont(window, attributes, kButtonFontAttribute, 1, fontText,
                   [face](cIGZFont *font) { face->SetButtonFont(font); });

    uint8_t red, green, blue;
    for (uint32_t i = 0; i < kColorCount; ++i) {
        if (FindColorAttribute(attributes, kLabelColorAttribute + i, &red, &green, &blue))
            face->SetColor(i, NativeColor(red, green, blue));
    }

    LegacyText captionKeyText;
    if (FindTextAttribute(attributes, kCaptionResourceAttribute, &captionKeyText.mText)) {
        // The parse is not checked: a text with no numbers leaves stack values in the original (0 here).
        uint32_t group = 0, instance = 0;
        std::sscanf(captionKeyText.Chars(), "{%x,%x}", &group, &instance);
        LegacyText caption;
        if (LoadLocalizedText(group, instance, caption.mText.AsInterface())) face->GetWindow()->SetCaption(&caption.mText);
        const uint32_t pair[2] = {group, instance};
        window->SetProperty(kCaptionKeyProperty, new cRZVariant(pair, sizeof(pair), kUntypedBytes));
    }

    LegacyText text;
    if (FindTextAttribute(attributes, kBackImageAttribute, &text.mText)) {
        uint32_t group, instance;
        if (std::sscanf(text.Chars(), "{%x,%x}", &group, &instance) == 2) {
            cIGZLegacyImage *const image = LoadImageResource(group, instance);
            if (image) face->SetBackImage(image);
            SetImagePairProperty(window, group, instance, 0);
            const cGZPersistResourceKey key{kResourceTypeImage, group, instance, 0};
            SetResourceKeyProperty(window, kBackImageKeyProperty, &key);
            if (image) image->Release();
        }
    }
    if (FindTextAttribute(attributes, kGroupColorsAttribute, &text.mText)) {
        int32_t c[12];
        if (std::sscanf(text.Chars(), "(%d,%d,%d)(%d,%d,%d)(%d,%d,%d)(%d,%d,%d)", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5],
                        &c[6], &c[7], &c[8], &c[9], &c[10], &c[11]) == 12) {
            // The original converts the last colour first.
            const uint32_t fourth = NativeColor(uint8_t(c[9]), uint8_t(c[10]), uint8_t(c[11]));
            const uint32_t third = NativeColor(uint8_t(c[6]), uint8_t(c[7]), uint8_t(c[8]));
            const uint32_t second = NativeColor(uint8_t(c[3]), uint8_t(c[4]), uint8_t(c[5]));
            const uint32_t first = NativeColor(uint8_t(c[0]), uint8_t(c[1]), uint8_t(c[2]));
            face->SetOutlineColors(first, second, third, fourth);
        }
    }

    if (FindUint32Attribute(attributes, kAutofillTypeAttribute, &value)) {
        if (value == kAutomaticAttribute) {
            if (FindUint32Attribute(attributes, kAutofillSizeAttribute, &value)) face->SetAutofill(kAutofillAutomatic, value);
        } else {
            face->SetAutofill(kAutofillManual, 0);
        }
    }
}

// The second pass: the group's options (0x86942b). The original's locals outlive the loops (the strings, the numbers);
// its first number lives in the window-pointer stack slot in the binary, whereas ours initializes it to 0 (deliberate
// deviation: avoids reading an indeterminate value when the option text does not parse).
void ApplyGroupSecondPass(ifaces::cIGZWin *, const cGZScriptAttributes *attributes, cIGZWinOptGrp *face)
{
    LegacyText piece, label, rest;
    int32_t first = 0;
    int32_t second = 0;
    uint32_t group = 0, instance = 0, groupCopy = 0;

    const uint32_t count = attributes->Size();
    for (uint32_t i = 0; i < count; ++i) {
        const cGZScriptAttribute &attribute = attributes->mBegin[i];
        if (attribute.mId != kOptionAttribute) continue;
        cIGZVariant *const item = static_cast<cIGZVariant *>(attribute.mValue);
        if (item->GetType() != kTextVariantType) continue;
        item->GetValString(*rest.mText.AsInterface(), 0, kTextSeparator);
        TakePiece(rest, piece);
        std::sscanf(piece.Chars(), "%d", &first);
        TakePiece(rest, label);
        TakePiece(rest, piece);
        std::sscanf(piece.Chars(), "%d", &second);
        TakePiece(rest, piece);
        cIGZLegacyImage *image = nullptr;
        if (std::sscanf(piece.Chars(), "{%x,%x}", &group, &instance) == 2) {
            groupCopy = group;
            image = LoadImageResource(group, instance);
        }
        piece.mText.mString = rest.mText.mString;
        int32_t rect[4] = {kDefaultImageRect[0], kDefaultImageRect[1], kDefaultImageRect[2], kDefaultImageRect[3]};
        int32_t parsed[4];
        if (std::sscanf(piece.Chars(), "(%d,%d,%d,%d)", &parsed[0], &parsed[1], &parsed[2], &parsed[3]) == 4) {
            for (int part = 0; part < 4; ++part) rect[part] = parsed[part];
        }
        face->AddOption(first, &label.mText, second, image, rect);
        cIGZWinOptionItem *option = nullptr;
        if (face->GetOption(first, &option)) {
            SetImagePairProperty(option->GetWindow(), groupCopy, instance, 0);
            cRZVariant *const mark = new cRZVariant(true);
            option->GetWindow()->SetProperty(kOptionMarkProperty, mark);
            option->Release();
            option = nullptr;
        }
        if (image) image->Release();
    }

    for (uint32_t i = 0; i < count; ++i) {
        const cGZScriptAttribute &attribute = attributes->mBegin[i];
        if (attribute.mId == kOptionMoveToAttribute) {
            cIGZVariant *const item = static_cast<cIGZVariant *>(attribute.mValue);
            if (item->GetType() == kTextVariantType) {
                item->GetValString(*rest.mText.AsInterface(), 0, kTextSeparator);
                TakePiece(rest, piece);
                std::sscanf(piece.Chars(), "%d", &first);
                int32_t x, y;
                if (std::sscanf(rest.Chars(), "(%d,%d)", &x, &y) == 2) face->MoveOption(first, x, y);
            }
        }
        if (attribute.mId == kOptionSetSizeAttribute) {
            cIGZVariant *const item = static_cast<cIGZVariant *>(attribute.mValue);
            if (item->GetType() == kTextVariantType) {
                item->GetValString(*rest.mText.AsInterface(), 0, kTextSeparator);
                TakePiece(rest, piece);
                std::sscanf(piece.Chars(), "%d", &first);
                int32_t x, y;
                if (std::sscanf(rest.Chars(), "(%d,%d)", &x, &y) == 2) face->SetOptionSize(first, x, y);
            }
        }
    }
    uint32_t value;
    if (FindUint32Attribute(attributes, kInitSelectionAttribute, &value)) face->SetInitialSelection(value);
}

} // namespace

bool __cdecl ApplyOptionGroupProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply)
{
    void *faceRaw = nullptr;
    cIGZWinOptGrp *face = nullptr;
    if (window->QueryInterface(cIGZWinOptGrp::kIID, &faceRaw)) {
        face = static_cast<cIGZWinOptGrp *>(faceRaw);
        if (apply)
            ApplyGroupFirstPass(window, attributes, face);
        else
            ApplyGroupSecondPass(window, attributes, face);
    }
    if (face) face->Release();
    return true;
}

// ---- cGZDummyWinProc (vtable 0xe49270) ---------------------------------------------------------------------------------

bool cGZDummyWinProc::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kQueryId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cGZDummyWinProc::AddRef()
{
    GetCOMDirector()->AddRef();
    return ++mRefCount;
}

uint32_t cGZDummyWinProc::Release()
{
    GetCOMDirector()->RemoveRef();
    if (mRefCount != 0) {
        --mRefCount;
        if (mRefCount != 0) return mRefCount;
    }
    delete this;
    return 0;
}

bool cGZDummyWinProc::DoWinProcMessage(ifaces::cIGZWin *, WindowMessage *)
{
    return false;
}

bool cGZDummyWinProc::HandlesMessage(ifaces::cIGZWin *, uint32_t message, uint32_t, uint32_t, uint32_t)
{
    return message == kMessageA || message == kMessageB;
}

cGZDummyWinProc::~cGZDummyWinProc() {}

// ---- SC3WinGen (0x86d5ee) ----------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kGenUserDataAttribute = 0x10000;
constexpr uint32_t kGenBlitTypeAttribute = 0x10001;
constexpr uint32_t kGenDividerAttribute = 0x10002;
constexpr uint32_t kGenBlueBarAttribute = 0x10003;
constexpr uint32_t kGenFillAttribute = 0xf00d;
constexpr uint32_t kGenImageKeyProperty = 0xab428c5d;

// A flag attribute: its uint32 sets the mask by being non-zero, or by being zero.
struct GenFlag {
    uint32_t attribute;
    uint32_t mask;
    bool onWhenZero;
};
constexpr GenFlag kGenFlags[] = {
    {0x10004, cIGZWinGen::kFlagMoveable, false},
    {0x10005, cIGZWinGen::kFlagSizeable, false},
    {0x10006, cIGZWinGen::kFlagDefaultKeys, false},
    {0x10007, cIGZWinGen::kFlagCloseVisible, false},
    {0x10008, cIGZWinGen::kFlagGoBackVisible, false},
    {0x10009, cIGZWinGen::kFlagMinMaxVisible, false},
    {0x1000a, cIGZWinGen::kFlagCloseDisabled, false},
    {0x1000b, cIGZWinGen::kFlagGoBackDisabled, false},
    {0x1000c, cIGZWinGen::kFlagMinMaxDisabled, false},
    {0x1000d, cIGZWinGen::kFlagNoTitleBar, true},
    {kGenFillAttribute, cIGZWinGen::kFlagNoFill, true},
    {kOutlineAttribute, cIGZWinGen::kFlagNoOutline, true},
    {0x1000e, cIGZWinGen::kFlagNoPaint, true},
    {0x1000f, cIGZWinGen::kFlagSideBar, false},
};

void ApplyGenFirstPass(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, cIGZWinGen *face)
{
    uint32_t value;
    for (const GenFlag &flag : kGenFlags) {
        if (FindUint32Attribute(attributes, flag.attribute, &value)) face->SetGenFlag(flag.mask, (value == 0) == flag.onWhenZero);
    }
    if (FindUint32Attribute(attributes, kGenUserDataAttribute, &value)) face->SetGenUserData(value);

    LegacyText text;
    if (FindTextAttribute(attributes, legacyattr::kImage, &text.mText)) {
        uint32_t group, instance;
        if (std::sscanf(text.Chars(), "{%x,%x}", &group, &instance) == 2) {
            cIGZLegacyImage *const image = LoadImageResource(group, instance);
            uint32_t type = 0;
            FindUint32Attribute(attributes, kGenBlitTypeAttribute, &type);
            if (image) face->SetBackImage((type == 0 || type == 2) ? int32_t(type) : 1, image);
            const cGZPersistResourceKey key{kResourceTypeImage, group, instance, 0};
            SetResourceKeyProperty(window, kGenImageKeyProperty, &key);
            SetImagePairProperty(window, group, instance, 0);
            if (image) image->Release();
        }
    }
    int32_t x, y;
    if (FindPairAttribute(attributes, legacyattr::kGutters, &x, &y)) face->SetGutters(x, y);
    face->SetWinProc(new cGZDummyWinProc);
}

void ApplyGenSecondPass(const cGZScriptAttributes *attributes, cIGZWinGen *face)
{
    const uint32_t count = attributes->Size();
    for (uint32_t i = 0; i < count; ++i) {
        const cGZScriptAttribute &attribute = attributes->mBegin[i];
        if (attribute.mId != kGenDividerAttribute && attribute.mId != kGenBlueBarAttribute) continue;
        cIGZVariant *const item = static_cast<cIGZVariant *>(attribute.mValue);
        if (!item || item->GetType() != kTextVariantType) continue;
        LegacyText text;
        item->GetValString(*text.mText.AsInterface(), 0, kTextSeparator);
        if (attribute.mId == kGenDividerAttribute) {
            uint32_t id;
            int32_t y;
            if (std::sscanf(text.Chars(), "(%u,%d)", &id, &y) == 2) face->AddDivider(id, y);
        } else {
            uint32_t id;
            cGZRect area;
            if (std::sscanf(text.Chars(), "(%u,%d,%d,%d,%d)", &id, &area.left, &area.top, &area.right, &area.bottom) == 5)
                face->AddBar(id, cIGZWinFlatRect::kFitNone, 0, &area);
        }
    }
}

} // namespace

bool __cdecl ApplyGenProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply)
{
    void *faceRaw = nullptr;
    cIGZWinGen *face = nullptr;
    if (window->QueryInterface(cIGZWinGen::kIID, &faceRaw)) {
        face = static_cast<cIGZWinGen *>(faceRaw);
        if (apply)
            ApplyGenFirstPass(window, attributes, face);
        else
            ApplyGenSecondPass(attributes, face);
    }
    if (face) face->Release();
    return true;
}

// ---- GZWinFileBrowser (0x866410) ---------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kBrowserDefaultPathAttribute = 0x1301;
constexpr uint32_t kBrowserSelectionKindAttribute = 0x1305;
constexpr uint32_t kBrowserSelectionNameAttribute = 0x1306;
constexpr uint32_t kBrowserSelectionExtensionAttribute = 0x1307;
constexpr uint32_t kBrowserFileSortAttribute = 0x130c;
constexpr uint32_t kBrowserSecondFileSortAttribute = 0x130d;
constexpr uint32_t kBrowserFolderSortAttribute = 0x1312;
constexpr uint32_t kBrowserFirstColumnAttribute = 0x1319;
constexpr uint32_t kBrowserSecondColumnAttribute = 0x131a;
constexpr uint32_t kBrowserThirdColumnAttribute = 0x131b;
constexpr uint32_t kBrowserIconWidthAttribute = 0x1334;
constexpr uint32_t kBrowserExtensionWidthAttribute = 0x1335;
constexpr uint32_t kBrowserRowHeightAttribute = 0x1336;
constexpr uint32_t kBrowserRowLinesAttribute = 0x1337;
constexpr uint32_t kBrowserRowLineColorAttribute = 0x1338;
constexpr uint32_t kBrowserColumnLinesAttribute = 0x1339;
constexpr uint32_t kBrowserColumnLineColorAttribute = 0x133a;
constexpr uint32_t kBrowserSelectedTextColorAttribute = 0x133b;
constexpr uint32_t kBrowserSelectedBackColorAttribute = 0x133c;
constexpr uint32_t kBrowserUpFolderTextAttribute = 0x133d;
constexpr uint32_t kBrowserVisibleDrivesAttribute = 0x133e;
constexpr uint32_t kBrowserBackColorAttribute = 0x133f;
constexpr uint32_t kBrowserBackImageAttribute = 0x1340;
constexpr uint32_t kBrowserTransparentAttribute = 0x1341;
constexpr uint32_t kBrowserFilterAttribute = 0x1342;
constexpr uint32_t kBrowserBackImageKeyProperty = 0xec64c1b3;
constexpr uint32_t kBrowserFilterKeyProperty = 0x2c64e5c4;
constexpr uint32_t kBrowserColorsPerSection = 6;

// The sections: a font attribute (the window's font property `property`), six consecutive colour attributes and an alignment.
struct BrowserSection {
    uint32_t fontAttribute;
    uint32_t colorAttribute;
    uint32_t alignAttribute;
    int32_t property;
};
constexpr BrowserSection kBrowserNameSection = {0x131c, 0x131d, 0x1323, 0};
constexpr BrowserSection kBrowserExtensionSection = {0x1324, 0x1325, 0x132b, 1};
constexpr BrowserSection kBrowserDriveSection = {0x132c, 0x132d, 0x1333, 2};

// An attribute whose uint32 names a choice by an id from a table: the number the id stands for.
struct ValueChoice {
    uint32_t id;
    uint32_t value;
};
constexpr ValueChoice kSelectionKindChoices[] = {
    {0x1302, 0},
    {0x1303, 1},
    {0x1304, 2},
};
constexpr ValueChoice kFileSortChoices[] = {
    {0x1308, 0},
    {0x1309, 1},
    {0x130a, 2},
    {0x130b, 3},
};
constexpr ValueChoice kFolderSortChoices[] = {
    {0x130e, 0},
    {0x130f, 1},
    {0x1310, 2},
    {0x1311, 3},
};
constexpr ValueChoice kColumnChoices[] = {
    {0x1313, 0},
    {0x1314, 1},
    {0x1315, 2},
    {0x1316, 5},
};
constexpr ValueChoice kAlignChoices[] = {
    {0x1317, 0},
    {0x1318, 1},
    {0xf006, 2},
    {0xf007, 4},
    {0xf008, 3},
};

// True with `value` set when the attribute is a uint32 that is one of the choices.
template <size_t N>
bool ChooseValue(const cGZScriptAttributes *attributes, uint32_t attribute, const ValueChoice (&choices)[N], uint32_t *value)
{
    uint32_t id;
    if (!FindUint32Attribute(attributes, attribute, &id)) return false;
    for (const ValueChoice &choice : choices) {
        if (choice.id == id) {
            *value = choice.value;
            return true;
        }
    }
    return false;
}

// A section: the font (set from the UI defaults service and kept as the window's property), the six colours, the alignment.
template <class SetFont, class SetColor, class SetAlign>
void ApplyBrowserSection(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, LegacyText &fontText,
                         const BrowserSection &section, SetFont setFont, SetColor setColor, SetAlign setAlign)
{
    ApplyGroupFont(window, attributes, section.fontAttribute, section.property, fontText, setFont);
    uint8_t red, green, blue;
    for (uint32_t i = 0; i < kBrowserColorsPerSection; ++i) {
        if (FindColorAttribute(attributes, section.colorAttribute + i, &red, &green, &blue))
            setColor(i, NativeColor(red, green, blue));
    }
    uint32_t align;
    if (ChooseValue(attributes, section.alignAttribute, kAlignChoices, &align)) setAlign(align);
}

// The filters: "pattern:number:{group,instance}" texts, each given with its icon; the image and the key kept per filter.
void ApplyBrowserFilters(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, cIGZWinFileBrowser *face,
                         LegacyText &text)
{
    const uint32_t count = attributes->Size();
    for (uint32_t i = 0; i < count; ++i) {
        const cGZScriptAttribute &attribute = attributes->mBegin[i];
        if (attribute.mId != kBrowserFilterAttribute) continue;
        cIGZVariant *const item = static_cast<cIGZVariant *>(attribute.mValue);
        if (item->GetType() != kTextVariantType) continue;
        item->GetValString(*text.mText.AsInterface(), 0, kTextSeparator);
        LegacyText pattern, numberText;
        TakePiece(text, pattern);
        TakePiece(text, numberText);
        int32_t number = 0;
        std::sscanf(numberText.Chars(), "%d", &number);
        uint32_t group, instance;
        cIGZLegacyImage *image = nullptr;
        if (std::sscanf(text.Chars(), "{%x,%x}", &group, &instance) == 2) {
            image = LoadImageResource(group, instance);
            SetImagePairProperty(window, group, instance, int32_t(i + 1));
            const cGZPersistResourceKey key{kResourceTypeImage, group, instance, 0};
            AppendFileBrowserKey(window, kBrowserFilterKeyProperty, int32_t(i), &key);
        }
        face->AddFilter(&pattern.mText, As<cIGZBuffer>(image), uint32_t(number), 0);
        if (image) image->Release();
    }
}

void ApplyBrowserFirstPass(ifaces::cIGZWin *window, const cGZScriptAttributes *attributes, cIGZWinFileBrowser *face)
{
    LegacyText text;
    if (FindTextAttribute(attributes, kBrowserDefaultPathAttribute, &text.mText)) face->SetDefaultPath(&text.mText);

    LegacyText nameText, extensionText;
    FindTextAttribute(attributes, kBrowserSelectionNameAttribute, &nameText.mText);
    FindTextAttribute(attributes, kBrowserSelectionExtensionAttribute, &extensionText.mText);
    uint32_t value;
    if (ChooseValue(attributes, kBrowserSelectionKindAttribute, kSelectionKindChoices, &value))
        face->SetDefaultSelection(value, &nameText.mText, &extensionText.mText);

    uint32_t files = 0, second = 0;
    face->GetFileSort(&files, &second);
    ChooseValue(attributes, kBrowserFileSortAttribute, kFileSortChoices, &files);
    ChooseValue(attributes, kBrowserSecondFileSortAttribute, kFileSortChoices, &second);
    face->SetFileSort(files, second);

    if (ChooseValue(attributes, kBrowserFolderSortAttribute, kFolderSortChoices, &value)) face->SetFolderSort(value);

    uint32_t firstColumn = 0, secondColumn = 0, thirdColumn = 0;
    face->GetColumns(&firstColumn, &secondColumn, &thirdColumn);
    ChooseValue(attributes, kBrowserFirstColumnAttribute, kColumnChoices, &firstColumn);
    ChooseValue(attributes, kBrowserSecondColumnAttribute, kColumnChoices, &secondColumn);
    ChooseValue(attributes, kBrowserThirdColumnAttribute, kColumnChoices, &thirdColumn);
    face->SetColumns(firstColumn, secondColumn, thirdColumn);

    LegacyText fontText;
    ApplyBrowserSection(
        window, attributes, fontText, kBrowserNameSection, [face](cIGZFont *font) { face->SetNameFont(font); },
        [face](uint32_t index, uint32_t color) { face->SetNameColor(index, color); }, [face](uint32_t align) { face->SetNameAlign(align); });
    ApplyBrowserSection(
        window, attributes, fontText, kBrowserExtensionSection, [face](cIGZFont *font) { face->SetExtensionFont(font); },
        [face](uint32_t index, uint32_t color) { face->SetExtensionColor(index, color); }, [face](uint32_t align) { face->SetExtensionAlign(align); });
    ApplyBrowserSection(
        window, attributes, fontText, kBrowserDriveSection, [face](cIGZFont *font) { face->SetDriveFont(font); },
        [face](uint32_t index, uint32_t color) { face->SetDriveColor(index, color); }, [face](uint32_t align) { face->SetDriveAlign(align); });

    if (FindUint32Attribute(attributes, kBrowserIconWidthAttribute, &value)) face->SetIconColumnWidth(int32_t(value));
    if (FindUint32Attribute(attributes, kBrowserExtensionWidthAttribute, &value)) face->SetExtensionColumnWidth(int32_t(value));
    if (FindUint32Attribute(attributes, kBrowserRowHeightAttribute, &value)) face->SetRowHeight(int32_t(value));

    uint8_t red, green, blue;
    bool hidden = false;
    uint32_t color = 0;
    // ORIGINAL-BUG: linegridenabled=yes and columngridenabled=yes hide the lines: the browser takes the word for "hidden".
    face->GetRowLines(&hidden, &color);
    if (FindUint32Attribute(attributes, kBrowserRowLinesAttribute, &value)) hidden = value != 0;
    if (FindColorAttribute(attributes, kBrowserRowLineColorAttribute, &red, &green, &blue))
        color = NativeColor(red, green, blue);
    face->SetRowLines(hidden, color);

    face->GetColumnLines(&hidden, &color);
    if (FindUint32Attribute(attributes, kBrowserColumnLinesAttribute, &value)) hidden = value != 0;
    if (FindColorAttribute(attributes, kBrowserColumnLineColorAttribute, &red, &green, &blue))
        color = NativeColor(red, green, blue);
    face->SetColumnLines(hidden, color);

    uint32_t selectedText = 0, selectedBack = 0;
    face->GetSelectedColors(&selectedText, &selectedBack);
    if (FindColorAttribute(attributes, kBrowserSelectedTextColorAttribute, &red, &green, &blue))
        selectedText = NativeColor(red, green, blue);
    if (FindColorAttribute(attributes, kBrowserSelectedBackColorAttribute, &red, &green, &blue))
        selectedBack = NativeColor(red, green, blue);
    face->SetSelectedColors(selectedText, selectedBack);

    if (FindTextAttribute(attributes, kBrowserUpFolderTextAttribute, &text.mText)) face->SetUpFolderText(&text.mText);
    if (FindUint32Attribute(attributes, kBrowserVisibleDrivesAttribute, &value)) face->SetVisibleDrives(value);
    if (FindColorAttribute(attributes, kBrowserBackColorAttribute, &red, &green, &blue))
        face->SetBackColor(NativeColor(red, green, blue));
    if (FindUint32Attribute(attributes, kBrowserTransparentAttribute, &value)) face->SetBackgroundTransparent(value != 0);
    if (FindUint32Attribute(attributes, kOutlineAttribute, &value)) face->SetOutline(value != 0);

    if (FindTextAttribute(attributes, kBrowserBackImageAttribute, &text.mText)) {
        uint32_t group, instance;
        if (std::sscanf(text.Chars(), "{%x,%x}", &group, &instance) == 2) {
            cIGZLegacyImage *const image = LoadImageResource(group, instance);
            if (image) face->SetBackImage(As<cIGZBuffer>(image));
            SetImagePairProperty(window, group, instance, 0);
            const cGZPersistResourceKey key{kResourceTypeImage, group, instance, 0};
            SetResourceKeyProperty(window, kBrowserBackImageKeyProperty, &key);
            if (image) image->Release();
        }
        ApplyBrowserFilters(window, attributes, face, text);
    }
}

} // namespace

bool __cdecl ApplyFileBrowserProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply)
{
    void *faceRaw = nullptr;
    cIGZWinFileBrowser *face = nullptr;
    if (window->QueryInterface(cIGZWinFileBrowser::kIID, &faceRaw)) {
        face = static_cast<cIGZWinFileBrowser *>(faceRaw);
        if (apply) ApplyBrowserFirstPass(window, attributes, face);
    }
    if (face) face->Release();
    return true;
}
