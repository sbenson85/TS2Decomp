#pragma once
// The tags the HTML window knows (RVAs 1.18.0.187): their numbers, the table that finds one by its name, and the sets the
// parser asks what may stand where. The sets follow the entities of the HTML 4 DTD of the same names. The first
// cHTMLDocument made fills them (0x97e0b2, once); static initialisers construct them empty (XC slots 512 to 521).
#include "game/owned.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <unordered_set>

namespace htmltags {

// A tag's number, and that of the two things between tags. A closing tag is its opening tag's number plus one.
enum TagId : int32_t {
    kUnknown = 0, kEndOfPage = 1, kDoctype = 2, kText = 3, kHTML = 4, kHTMLEnd = 5, kHead = 6, kHeadEnd = 7,
    kBody = 8, kBodyEnd = 9, kTitle = 10, kTitleEnd = 11, kBase = 12, kStyle = 13, kStyleEnd = 14, kMeta = 15,
    kLink = 16, kIsIndex = 17, kTT = 18, kTTEnd = 19, kI = 20, kIEnd = 21, kB = 22, kBEnd = 23, kStrike = 24,
    kStrikeEnd = 25, kBig = 26, kBigEnd = 27, kSmall = 28, kSmallEnd = 29, kU = 30, kUEnd = 31, kFont = 32,
    kFontEnd = 33, kEM = 34, kEMEnd = 35, kStrong = 36, kStrongEnd = 37, kDFN = 38, kDFNEnd = 39, kCode = 40,
    kCodeEnd = 41, kSamp = 42, kSampEnd = 43, kKBD = 44, kKBDEnd = 45, kVar = 46, kVarEnd = 47, kCite = 48,
    kCiteEnd = 49, kAbbr = 50, kAbbrEnd = 51, kAcronym = 52, kAcronymEnd = 53, kA = 54, kAEnd = 55, kImg = 56,
    kObject = 57, kObjectEnd = 58, kBR = 59, kScript = 60, kScriptEnd = 61, kMap = 62, kMapEnd = 63, kQ = 64,
    kQEnd = 65, kSub = 66, kSubEnd = 67, kSup = 68, kSupEnd = 69, kSpan = 70, kSpanEnd = 71, kBDO = 72,
    kBDOEnd = 73, kBlink = 74, kBlinkEnd = 75, kInput = 76, kSelect = 77, kSelectEnd = 78, kOption = 79,
    kOptionEnd = 80, kOptGroup = 81, kOptGroupEnd = 82, kTextArea = 83, kTextAreaEnd = 84, kLabel = 85,
    kLabelEnd = 86, kButton = 87, kButtonEnd = 88, kH1 = 89, kH1End = 90, kH2 = 91, kH2End = 92, kH3 = 93,
    kH3End = 94, kH4 = 95, kH4End = 96, kH5 = 97, kH5End = 98, kH6 = 99, kH6End = 100, kP = 101, kPEnd = 102,
    kPre = 103, kPreEnd = 104, kUL = 105, kULEnd = 106, kOL = 107, kOLEnd = 108, kDL = 109, kDLEnd = 110,
    kDiv = 111, kDivEnd = 112, kNoScript = 113, kNoScriptEnd = 114, kBlockQuote = 115, kBlockQuoteEnd = 116,
    kForm = 117, kFormEnd = 118, kHR = 119, kTable = 120, kTableEnd = 121, kFieldSet = 122, kFieldSetEnd = 123,
    kAddress = 124, kAddressEnd = 125, kCenter = 126, kCenterEnd = 127, kDir = 128, kDirEnd = 129, kMenu = 130,
    kMenuEnd = 131, kCaption = 132, kCaptionEnd = 133, kCol = 134, kColGroup = 135, kColGroupEnd = 136,
    kTHead = 137, kTHeadEnd = 138, kTBody = 139, kTBodyEnd = 140, kTFoot = 141, kTFootEnd = 142, kTD = 143,
    kTDEnd = 144, kTH = 145, kTHEnd = 146, kTR = 147, kTREnd = 148, kLI = 149, kLIEnd = 150, kDT = 151,
    kDTEnd = 152, kDD = 153, kDDEnd = 154, kArea = 155, kFrameSet = 156, kFrameSetEnd = 157, kFrame = 158,
    kNoFrames = 159, kNoFramesEnd = 160, kNoBR = 161, kNoBREnd = 162,
};

// A tag's name ("/TABLE" for a closing one, in upper case) and its number.
struct Tag {
    Tag() : id(kUnknown) {}
    explicit Tag(const char *text, TagId number = kUnknown) : name(text), id(number) {}

    cRZString name; // +0x00
    TagId id;       // +0x20
};
static_assert(sizeof(Tag) == 0x24 && offsetof(Tag, id) == 0x20, "Tag layout");

// The hash of the names of tags and attributes: the sum of their characters.
struct NameHash {
    size_t operator()(const cRZString &name) const; // 0x97e5ab (__thiscall, ret 4)
    size_t operator()(const Tag &tag) const { return (*this)(tag.name); }
};
struct NameEqual {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString == b.mString; }
    bool operator()(const Tag &a, const Tag &b) const { return a.name.mString == b.name.mString; }
};

using TagTable = std::unordered_set<Tag, NameHash, NameEqual>;
using TagSet = std::set<int32_t>;
static_assert(sizeof(TagTable) == 0x20 && sizeof(TagSet) == 8);

// 0x981512 (__cdecl): puts every tag into Tags().
void __cdecl FillTagTable();
// 0x97e81d (__cdecl): fills the sets below.
void __cdecl FillTagSets();
// 0x97e7e9 (__cdecl): adds what is in `from` to `to`.
void __cdecl AddTags(TagSet &to, const TagSet &from);

} // namespace htmltags

TS2_OWNED_STATIC(htmltags::TagTable, 10f4eb8);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4ed8);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4ee0);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4ee8);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4ef0);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4ef8);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4f00);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4f08);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4f10);
TS2_OWNED_STATIC(htmltags::TagSet, 10f4f18);

namespace htmltags {

inline TagTable &Tags() { return ts2_rva_10f4eb8; }
inline TagSet &FontStyleTags() { return ts2_rva_10f4ed8; }   // TT, I, B, ...
inline TagSet &PhraseTags() { return ts2_rva_10f4ee0; }      // EM, STRONG, CODE, ...
inline TagSet &SpecialTags() { return ts2_rva_10f4ee8; }     // A, IMG, BR, ...
inline TagSet &FormControlTags() { return ts2_rva_10f4ef0; } // INPUT, SELECT, ...
inline TagSet &InlineTags() { return ts2_rva_10f4ef8; }      // text and the four above
inline TagSet &HeadingTags() { return ts2_rva_10f4f00; }     // H1 to H6
inline TagSet &ListTags() { return ts2_rva_10f4f08; }        // UL, OL
inline TagSet &BlockTags() { return ts2_rva_10f4f10; }       // P, TABLE, ..., the headings and the lists
inline TagSet &FlowTags() { return ts2_rva_10f4f18; }        // inline and block

} // namespace htmltags
