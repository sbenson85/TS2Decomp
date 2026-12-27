#pragma once
// The window classes' handlers of cGZLegacyControl (lane MF, foundations F6 part 2) and the helpers they share.
// The registrations (src/gz/cGZLegacyControlRegistrations.h) store a handler per window class in the handlers table;
// Create (src/gz/cGZLegacyControl.size.cpp) calls it with `apply` true after making the window and with false after
// placing it (a LegacyHandler: cdecl; the result is not read, ours answers true). A handler asks the window for the
// class's face (QueryInterface, slot 0) and, with one, reads the class's attributes through the readers of
// src/gz/cGZLegacyControl.h and sets them on the face; the face is released at the end.
#include "gz/cGZLegacyControl.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZUIDefaults.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinButton.h"
#include "ui/cIGZWinCombo.h"
#include "ui/cIGZWinFileBrowser.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinFolders.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinLineInput.h"
#include "ui/cIGZWinListBox.h"
#include "ui/cIGZWinOptGrp.h"
#include "ui/cIGZWinOutline.h"
#include "ui/cIGZWinScrollbar.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cIGZWinSpinner.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cIGZWinTextTicker.h"
#include "ui/cIGZWinTreeView.h"

#include <list>

class cIGZFont;
class cIGZWin;
class cIGZWinTextEdit;
struct cGZRect;

// ---- attribute ids shared by the classes (the vocabulary names of RegisterCommonNames 0x85e431) -------------------------
namespace legacyattr {
constexpr uint32_t kFont = 0xf000;      // font: a uint32 font id, else a text (a font name)
constexpr uint32_t kBackColor = 0xf001; // bkgcolor: "(r,g,b)"
constexpr uint32_t kForeColor = 0xf002; // forecolor: "(r,g,b)"
constexpr uint32_t kNotify = 0xf003;    // notify
constexpr uint32_t kGutters = 0xf004;   // gutters: "(x,y)"
constexpr uint32_t kAlign = 0xf015;     // align: a uint32 (0xf008 is `center`)
constexpr uint32_t kAlignCenterWord = 0xf008;
constexpr uint32_t kStyle = 0xf005;     // style: a uint32 naming one style word per attribute (repeated)
constexpr uint32_t kImage = 0xf016;     // image: text "{group,instance}" (hex)
constexpr uint32_t kImageRect = 0xf018; // imagerect: text "(l,t,r,b)"

// The style words (values of a `style` attribute; the vocabulary names of RegisterCommonNames).
constexpr uint32_t kStyleLeft = 0xf006;
constexpr uint32_t kStyleRight = 0xf007;
constexpr uint32_t kStyleFlat = 0xf009;
constexpr uint32_t kStyleSunken = 0xf00b;
constexpr uint32_t kStyleRaised = 0xf00c;
constexpr uint32_t kStyleNoFill = 0xf00e;
constexpr uint32_t kStyleFill = 0xf00d;
} // namespace legacyattr

// cIGZWinText (the text window class's face) is in gz/cIGZWinText.h.

// cIGZWinScrollbar2 (the scroll bar window class 2's face) is in gz/cIGZWinScrollbar2.h.

// ---- helpers ------------------------------------------------------------------------------------------------------------

// 0x863f55 (cdecl): as FindUint32Attribute (the value must be a uint32 variant, type 6), the value read as a signed
// number (slot 80, AsSint32Ref).
bool __cdecl FindSint32Attribute(const cGZScriptAttributes *attributes, uint32_t id, int32_t *out);
// 0x863ee9 (cdecl): the attribute's text read as "(%d,%d,%d,%d)"; true when all four numbers were read (each read one
// is written, in order).
bool __cdecl FindRectAttribute(const cGZScriptAttributes *attributes, uint32_t id, int32_t *rect);
// 0x86dc44 (cdecl): the image resource {0x856ddbac, group, instance, 0} as a counted image (the caller releases it):
// through the UI script service's context (slot 3) when there is one or, without, the resource manager's resource
// 0x06f1568e (its slot 3 gives the image); null when not found.
cIGZLegacyImage *__cdecl LoadImageResource(uint32_t group, uint32_t instance);
// 0x86dbb5 (cdecl): the same for an image resource key as given (any type; LoadImageResource builds {0x856ddbac, group,
// instance, 0} and does this).
cIGZLegacyImage *__cdecl LoadImageByKey(const cGZPersistResourceKey *key);
// 0x86df76 (cdecl): sets the window's property 0xdaa3b860 + index to a new untyped 8-byte variant of (group, instance)
// (not released); true.
bool __cdecl SetImagePairProperty(ifaces::cIGZWin *window, uint32_t group, uint32_t instance, int32_t index);

// 0x86df41 (cdecl): sets the window's property 0xfaa3be85 + index to a new uint32 variant of `value`; true.
bool __cdecl SetUint32WindowProperty(ifaces::cIGZWin *window, uint32_t value, int32_t index);
// 0x86df0c (cdecl): sets the window's property 0xfaa3be85 + index to a new text variant of `text`; true.
bool __cdecl SetTextWindowProperty(ifaces::cIGZWin *window, const cRZString *text, int32_t index);

// ---- the handlers (LegacyHandler) ---------------------------------------------------------------------------------------

// 0x864376, GZWinBMP (type 0xc12cea13): apply sets the alpha (0xb00, clamped to 255), the notify / transparentbkg /
// edgeimage flags (0xf003, 0xb01, 0xb02), loads the image of the image attribute (0xf016), hands it to the face, sizes
// the window to it and keeps its key as properties; the second pass sets the image rectangle (0xf018) and its flag.
bool __cdecl ApplyBitmapProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x8674f6, GZWinFlatRect (type 0xc2afa76f): apply ORs the border / look bits of every uint32 `style` attribute (0xf005:
// left, top, right, bottom, all, lrb, trb, sunken, raised, nofill; others add nothing) into the face's style (always
// set, even 0), then sets the colour of each side whose attribute (0x200..0x203) reads as "(r,g,b)". The second pass
// does nothing.
bool __cdecl ApplyFlatRectProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86b2be, GZWinText (type 0x212cdc1f): apply sets the notify / wrapped (0x300) / opaque (0x301) flags (opaque off also
// sets window flag 0x20000), the font (0xf000: a uint32 id, else a name text; also kept as the window's font property),
// the text and background colours (0xf002, 0xf001: through the graphics system's native colour), the gutters (0xf004,
// (0, 0) without) and the text offsets (0x305); the second pass sets the alignment (0xf015). Either pass then sets the
// window's property 0xdacf8f9c to whether `autofit` (0x304) is there and, if it is, calls the face's SizeToText(false, false).
bool __cdecl ApplyTextProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86aa7f, GZWinSlider (type 0x21325208): apply sets the range (0xc00 "minmaxvalue", a pair, ordered low to high: the
// maximum then the minimum), the direction (0xc01: 0xc03 vertical is 2, any other value 1), and the image of the image
// attribute (0xf016; its rectangle 0xf018 or none), keeping its key as properties; the second pass sets the value from
// the initvalue attribute (0x40b, read through FindSint32Attribute).
bool __cdecl ApplySliderProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86a820, GZWinScrollbar (type 0x61325a2e): apply sets the range (0xc00, ordered), the direction (0xc01 as the
// slider's), the page size (0xd00), the line size (0xd01), the line / page counts (0xd02, a pair) and the image (0xf016,
// with the rectangle of 0xf018 else the image's own); the second pass sets the value (0x40b).
bool __cdecl ApplyScrollbarProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86a2a5, GZWinOutline (type 0x4303e5b6): apply ORs the look bits of every uint32 `style` attribute (0xf005: flat 1,
// sunken 2, raised 4, fill 0x20; others add nothing) into the face's style (only when not 0), sets the dark and light
// colours (0x1100, 0x1101: "(r,g,b)") and hands the face every `node` text (0x1102, up to 32, each "(x,y)"; a text that
// does not hold two numbers is not tested: the original leaves the numbers of the previous read) as one array. The second
// pass does nothing.
bool __cdecl ApplyOutlineProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86a4a8, GZWinScrollbar2 (type 0x4b42da5d): apply sets from the attributes 0x1700 orientation (vertical 0xc03 is
// true), 0x1701 value, 0x1702 minvalue, 0x1703 maxvalue, 0x1704 visiblerange, 0x1705 pageoverlap, 0x1706 increment (the
// numbers through FindSint32Attribute) and the three images 0x1707 arrowsimage, 0x1708 containerimage, 0x1709 thumbimage
// ("{type,group,instance}", all three hex numbers needed: the image is loaded by that key and the key kept as a property
// 0xbfa11d7 / 0x6bfa11e1 / 0xbfa11e2; with no such attribute the face's image is cleared). The second pass does nothing.
bool __cdecl ApplyScrollbar2Properties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x8676ea, GZWinFolders (type 0x78e8055): apply sets the font (0xf000 as a number: the face's and the window's font
// property; else as a text: the window's property only) and the image (0xf016 "{group,instance}": loaded, set on the face,
// its key kept as the window's property 0x2b4e9920 and the pair as 0xdaa3b860; the parse is not checked, so a text with
// fewer than two numbers is not tested: the original leaves uninitialised stack). The second pass clears the face's
// elements and adds every `listelement` (0x502) text.
bool __cdecl ApplyFoldersProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x865043, GZWinCombo (type 0x59b): apply sets the font (0xf000, as GZWinFolders' ApplyFoldersProperties), the arrow image
// 0x800 ("{group,instance}", both numbers needed; the rectangle 0x801 or none goes with it; the pair kept as the property
// 0xdaa3b860 even when no image is found), the button gutter 0x803 and the gutters 0xf004. The second pass sets the colours
// 0xf00f / 0xf010 / 0xf011 (indexes 0 / 1 / 2), 0x408 highlight, 0x40c outline, 0x802 arrow (each "(r,g,b)" converted to the
// graphics system's colour), the editable flag 0x400 (== 1), adds every 0x502 text (the value is used without a null check)
// and sets the initial selection 0x501.
bool __cdecl ApplyComboProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x868e93, GZWinListBox (type 0x598): apply sets the scroll bars (0x402 vscrollbar, default on; 0x401 hscrollbar, default off;
// each == 1), the font (0xf000, as GZWinFolders), the colours 0xf00f / 0xf010 / 0xf011 (indexes 0 / 1 / 2), 0x408 highlight,
// 0x40c outline colours ("(r,g,b)(r,g,b)": all six numbers needed), 0xf019 outline and 0xf00b sunken (each == 1), the pairs
// 0x500 scrollbar gutters and 0xf004 gutters, and 0x504 drop (== 1). The second pass adds every 0x502 text, calls the sort
// slots when 0x503 sort is 1, sets the initial selection 0x501, the line flags 0x505 and 0x506 (as given) and, by 0x304
// autofit, the window property 0xdacf8f9c (true with the three fit slots, else false).
bool __cdecl ApplyListBoxProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x8688a3, GZWinLineInput (type 0x21335c5a): apply sets the font (0xf000 uint32: the UI defaults service's font for it (its slot 5)
// on the face and SetUint32WindowProperty(window, v, 0); a text: SetTextWindowProperty; none: the default font "main9" looked up
// by name (service slot 38, then slot 5)), the colours 0xf00f / 0xf010 / 0xf011 (0xf00f..), 0xe03..0xe06 (border colours 0..3),
// 0xe07 (highlight fill), 0xe08 (highlight alpha, at most 255, as a float over 255), 0xe00 filled, 0xf005 style (0xe01 -> 2,
// 0xe02 -> 3, 0xf00a -> 1) and the 0xf004 text of one or three commas ("(a,b)" is read as (a,b,a,b), "(a,b,c,d)" as is; a
// text that does not give the numbers is not tested: the original leaves stack values). The second pass sets 0xe09 caret
// position, 0x400 editable, 0xe0a character limit and the 0xe0b selection pair as (first, second - first).
bool __cdecl ApplyLineInputProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86ac57, GZWinSpinner (type 0x612ce0c4): apply sets the digits side (0x1000), the flags outline (0xf019), fill (0xf00d),
// autonumber, autonumbercomma, autonumbercurrency (0x1001..0x1003), the font (0xf000, as GZWinLineInput's, the default
// "main9"), the colours 0xf00f / 0xf011 / 0xf010 (indexes 0 / 1 / 2), the image (0xf016, no rectangle; its key kept as the
// window's property 0x8bd1333a and the pair as 0xdaa3b860), the alignment (0xf015: left 0, right 2, centre 1) and the gutters
// (0xf004); then, when any of the outline colours 0x1006..0x100a is there, the four outline colours (0x1006 is the default
// of the other four). The second pass sets the range (0x1004), the step size (0x1005) and the value (0x40b). The image text
// is parsed unchecked: a text without both numbers leaves stack values in the original, which the tests never feed.
bool __cdecl ApplySpinnerProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x8645be, GZWinBtn (type 0x22ecfc47): apply sets the flags (toggle 0xa00, triggerondown 0xa01, showcaption 0xa02, fill
// 0xf00d [0 sets "no fill"], autosize 0xa03, wrapcaption 0xa04, shiftcaption 0xa05, tips 0xa06, tipsdelay 0xa07 and
// tipstimeout 0xa08 [0 sets "none"]), the look from the first style attribute (0xf005: label 0xa09 is 1, standard 0xa0a /
// 0xa0b 2, toggle 0xa00 / 0xa0c / 0xa0d 3, checkbox 0xa0e, radiobtn 0xa0f and radiocheck 0xa1b 4, others 0), the font
// (0xf000: a number goes to the face as given and is kept as the window's font property, a text is kept only, none sets
// the default font "main9"'s object), the colours 0xf00f..0xf014 (face indexes 0, 4, 2, 1, 5, 3), the gutters (0xf004: one
// comma "(a,b)", three "(a,b,c,d)"), the image (0xf016: loaded and set with the look and the image's own rectangle, its key
// kept as the property 0x2b343bec and the pair as 0xdaa3b860; without the attribute the look alone), the alignment (0xf015),
// the tip text (0xa10 text, or 0xa12 "{group,instance}" through LoadLocalizedText, its key kept as 0x2b340ffe), the tip
// offsets (0xa11), the tip flags (0xa18, default 0x1000000) and the sounds (0xa19, 0xa1a: "{group,instance}" kept as the
// properties 0xa5be39d / 0x4a5be2f8, the instance given to the face). The second pass sets the show-caption flag again.
// Texts parsed unchecked in the original (images, sounds, tip resource) are always whole in the tests.
bool __cdecl ApplyButtonProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86be58, GZWinTextTicker (type 0xe32f0b31): apply (the second pass does nothing) sets the speed (0x1200) and the frequency
// (0x1201), the font (0xf000, as GZWinSpinner's) and then walks the attribute list once in order: a bkgcolor (0xf001) and a
// forecolor (0xf002) text "(r,g,b)" set the colours the next messages are given (the background starts 0, the foreground
// 0xffffffff, so a message before the colours gets the defaults), and each message (0x1202 text) is handed to the face
// with the colours so far. The colour texts are parsed unchecked: one without three numbers leaves stack values in the
// original, which the tests never feed.
bool __cdecl ApplyTextTickerProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// One row of a flag table: the attribute that gives a flag its value and the flag's bit (a table ends with attribute 0).
struct LegacyFlagTableEntry {
    uint32_t attribute;
    uint32_t mask;
};

// 0x863aa8 (cdecl): `flags` after the table's attributes: for each entry whose attribute is a uint32 value the entry's
// bit is cleared and, when the value is 1, set again.
uint32_t __cdecl ApplyFlagTable(const LegacyFlagTableEntry *table, const cGZScriptAttributes *attributes, uint32_t flags);

// 0x86b5b0, GZWinTextEdit (type 0x231a1c58): apply sets the face's flags from the flag table (0x400, 0x300, 0x401, 0x402,
// 0xf019, 0x301, 0x403..0x406, 0x416..0x41a), the font (0xf000: a number is the face's font and the window's font
// property, a text only the property; none does nothing), the colours 0xf00f..0xf014 (face indexes 0, 2, 4, 1, 3, 5),
// the caret (0x407) and highlight (0x408) colours, the outline colour (0x40c, with the outline flag 0xf019 read
// unchecked), the prompt text (0x41b, or 0x41c "{group,instance}" through LoadLocalizedText with its key kept as
// 0xb1a4e021), the limits (0x409, 0x40a), the gutters (0xf004), the insert mode (0x40d: value 0 is true), 0x40e, 0x40f,
// 0x410, 0x411, and the two images (0x414 with rectangle 0x415, then 0x412 with 0x413: "{group,instance}" read to the
// end, the image given to the face if found, the key kept as 0x8b4bfefc / 0x8b4bfefd and the pair as the image
// properties 0 / 1). The second pass sets the autofit property 0xdacf8f9c to whether 0x304 is there and, if it is,
// calls the face's autofit. Texts parsed unchecked in the original (0x41c) and the unchecked outline flag are always
// whole in the tests.
bool __cdecl ApplyTextEditProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x86942b, GZWinOptGrp (type 0xa1336cc1): apply sets the flags maincaption / itemcaption / drawfill (0xf00..0xf02) and
// outline (0xf019) (each == 1), the gutters (0xf004), the label and button fonts (0xf03, 0xf04: a number is the UI
// defaults service's font for it, kept as the window's font property 0 / 1; a text only the property; none does nothing),
// the five colours 0xf05..0xf09 ("(r,g,b)", face indexes 0..4), the caption text resource (0xf0a "{group,instance}"
// through LoadLocalizedText to the face's window's caption; its pair kept as the property 0x4a4af4ac, the text parsed
// unchecked), the back image (0xf0b: loaded, given to the face if found, the pair and the key 0x2b343bec kept), the outline
// colours (0x40c, four "(r,g,b)": all twelve numbers needed) and the autofill (0xf0c: automatic 0xf0e with its size 0xf10,
// else manual). The second pass walks the attributes twice: each `option` (0xf0d, a text of "first:label:second:{g,i}:(l,t,r,b)")
// is added to the face (image and rectangle optional, the rectangle {0,0,1,1} without) and its option's window gets the image
// pair and the property 0xdab5167e true; then each optionmoveto (0xf11) and optionsetsize (0xf12) text
// "first:(x,y)" is passed on; the initial selection (0x501) ends it. Numbers before a ':' are parsed unchecked (a text
// without one leaves the previous value; the first value is the window pointer, the original reusing its argument slot),
// which the tests never feed.
bool __cdecl ApplyOptionGroupProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// ---- SC3WinGen (GZWinGen, type 0x4386d516; lane MK, F6 part 5) -------------------------------------------------------------

// The window procedure the generic window gets (vtable 0xe49270, 8 bytes: the vtable and a count). Its AddRef and Release go
// through the COM director's counting (AddRef and RemoveRef) and keep their own count; the last Release deletes it. Slots 0
// (shared 0x67546f: ids 1 and 0x22e85d8e answer true with the object, counted) and 3 (shared 0x1474b0: false) are the
// shared bodies the game's vtable points at; they are written here for the vtable only and not hooked. The object is
// made only by the generic window's handler (the vtable is stored there and in the destructor).
class cGZDummyWinProc : public cIGZWinProc {
public:
    static constexpr uint32_t kSize = 8;
    static constexpr uint32_t kQueryId = 0x22e85d8e; // answered besides 1
    static constexpr uint32_t kMessageA = 0xa2bf8ad0; // the two message types slot 4 answers true for
    static constexpr uint32_t kMessageB = 0xa2bf8ad1;
    cGZDummyWinProc() = default;
    bool QueryInterface(uint32_t riid, void **out) override; // shared 0x67546f
    uint32_t AddRef() override;                              // 0x85da25
    uint32_t Release() override;                             // 0x86de9e
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // 3: shared 0x1474b0: false
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t message, uint32_t, uint32_t, uint32_t) override; // 4: 0x863b3e
    virtual ~cGZDummyWinProc();                              // 5: the deleting destructor 0x85d9e6
    cGZDummyWinProc(const cGZDummyWinProc &) = delete;
    cGZDummyWinProc &operator=(const cGZDummyWinProc &) = delete;

    uint32_t mRefCount = 0; // +4
};

// 0x86d5ee, SC3WinGen (type 0x5386d516): apply sets the flags of moveable .. sidebar and paint (each from its own uint32
// attribute; titlebar, fill 0xf00d, outline 0xf019 and paint are set when the value is 0), the user data (0x10000), the
// background image (0xf016 "{group,instance}": loaded; given to the face with the blt type 0x10001 reduced to 0, 2 or 1 if
// found; the key 0xab428c5d and the pair kept), the gutters (0xf004) and a new cGZDummyWinProc as the window procedure.
// Apply false walks the attributes: divider (0x10002) texts "(%u,%d)" and bluebar (0x10003) texts "(%u,%d,%d,%d,%d)" are
// passed on. The group and instance of the image text are read unchecked after a failed parse only for the key.
bool __cdecl ApplyGenProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// GZWinCustom (type 0x678d1e84): nothing (the original registers the image's shared bare `ret`, 0x140fe0; the result
// is not read).
bool __cdecl ApplyCustomProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x866410, GZWinFileBrowser (type 0x3aa52e64; first pass only): the default path (0x1301), the default selection (0x1305
// .. 0x1307), the sorts (0x130c, 0x130d, 0x1312) and the columns (0x1319 .. 0x131b), read from the face, changed by the
// attributes that name a value and written back, three sections (the name, the extension, the drive) of font (a number: the UI
// defaults service's font, kept as the window's property; a text: the property only), six colours and an alignment, the plain
// numbers and colours after them (0x1334 .. 0x133f, 0x1341, 0xf019), the up folder's text (0x133d), the background image
// (0x1340 "{group,instance}") and the filters (0x1342 "pattern:number:{group,instance}", repeated; each with its image pair and
// key kept as the window's properties).
bool __cdecl ApplyFileBrowserProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// The native colour of the window's own slot 121 (cGZWin 0x931c34: the window's draw buffer, else the graphics system).
uint32_t WindowNativeColor(ifaces::cIGZWin *window, uint8_t red, uint8_t green, uint8_t blue);

// 0x867920, GZWinGrid (type 0xdaa6b9be). Apply: the colour 0x1601 (table index 0), the font (0xf000: a number gives the UI
// defaults service's font and is kept as the window's font property; a text is kept only; none sets the default font
// 0x68963c4c), 0x1602, 0x1603, the gutters (0xf004, zeros without), 0x1605 / 0x1606, the highlight (0x1616 == 1, colour
// 0x1604), the sizes 0x1607 / 0x1608, the scrollbars (0x1609: the original reads it unchecked, keeping the 0x1607 number
// without it), the offset (0x160a / 0x160b), then the flag word's bits (0x160c .. 0x1622: set for a value, cleared for 0;
// 0x160f also invalidates the window when cleared), then the cells (0x1625), columns (0x1626) and rows (0x1627). Apply
// false: the two colours 0x1623 / 0x1624 (black without) to SetBackColors.
bool __cdecl ApplyGridProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);

// 0x863ba3 (lane MM): a grid cell attribute's text "column,row,flags,data..." split at commas (at most 11 parts; fewer
// than 4: false, nothing but the parts read). The column and row are numbers (decimal, or hex after "0x"), the flags hex.
// Without the text flag 0x40000 the data is the next two parts joined by a comma (group,instance) into `resource`; with
// it, the next part alone is assigned to the resource's string. With the font flag 0x1000 the next part is a font name
// (the UI defaults' id for it goes to `fontId`) and the five after it are numbers for the font words.
bool __cdecl ParseGridCell(cRZString *text, uint32_t *column, uint32_t *row, uint32_t *flags, cRZString *resource,
                           uint32_t *fontId, uint32_t *fontWord0, uint32_t *fontWord1, uint32_t *fontWord2,
                           uint32_t *fontWord3, uint32_t *fontWord4);

// 0x86c19e, GZWinTreeView (type 0x3ae8bad2). Apply true: the flags (0x1401 .. 0x1404 set the face's flags 2, 4, 8, 0x10 to the
// number being nonzero), 0x1405, 0x1336, 0x1406, and the two colours 0x133f and 0x408. Apply false builds the tree and keeps
// its tables on the window as properties (each a number that is a pointer to a std::map the game's code reads in place):
//   - the images (0xf016, "name:{group,instance}:(l,t,r,b)", the rectangle optional): for each, the table 0x66c20802
//     (name -> group, instance; kept whether or not the image loads) and, when the image loads, the face's AddImage number in
//     0x46c207a5 (name -> number) and 0xc6c207c8 (number -> name);
//   - the root: 0x1407 text, the images 0x1408 .. 0x140b by name (0, 1, 2, 3 without), the colours 0x140c .. 0x140f, the font
//     0x1410 (a number: the UI defaults service's font and the window's font property; a text: the property only),
//     0x1411 expanded and 0x1412 selected;
//   - the nodes (0x1102, "name:text:parent:first|last|sorted:image0:image1:image2:image3:(color0):(color1):(color2):
//     (color3):font:expanded:selected"): the table name -> font number 0x86c21da0, then the nodes are made under their
//     parents depth first from "Root" (the children in list order); name -> node 0xe6c21d83 and node -> name 0x26c21e35.
// A position that is none of the three words keeps the previous node's (the first: stack leftovers in the original: zero here).
// The tables are never freed (the window's properties hold the pointers).
bool __cdecl ApplyTreeViewProperties(ifaces::cIGZWin *window, cGZScriptAttributes *attributes, bool apply);
