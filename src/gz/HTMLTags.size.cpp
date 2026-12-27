#include "gz/HTMLTags.h"

namespace htmltags {
namespace {

struct TagEntry {
    const char *name;
    TagId id;
};
constexpr TagEntry kTags[] = {
    {"!DOCTYPE", kDoctype}, {"HTML", kHTML}, {"/HTML", kHTMLEnd}, {"HEAD", kHead}, {"/HEAD", kHeadEnd},
    {"BODY", kBody}, {"/BODY", kBodyEnd}, {"TITLE", kTitle}, {"/TITLE", kTitleEnd}, {"BASE", kBase},
    {"STYLE", kStyle}, {"/STYLE", kStyleEnd}, {"META", kMeta}, {"LINK", kLink}, {"ISINDEX", kIsIndex}, {"TT", kTT},
    {"/TT", kTTEnd}, {"I", kI}, {"/I", kIEnd}, {"B", kB}, {"/B", kBEnd}, {"STRIKE", kStrike},
    {"/STRIKE", kStrikeEnd}, {"BIG", kBig}, {"/BIG", kBigEnd}, {"SMALL", kSmall}, {"/SMALL", kSmallEnd}, {"U", kU},
    {"/U", kUEnd}, {"FONT", kFont}, {"/FONT", kFontEnd}, {"EM", kEM}, {"/EM", kEMEnd}, {"STRONG", kStrong},
    {"/STRONG", kStrongEnd}, {"DFN", kDFN}, {"/DFN", kDFNEnd}, {"CODE", kCode}, {"/CODE", kCodeEnd},
    {"SAMP", kSamp}, {"/SAMP", kSampEnd}, {"KBD", kKBD}, {"/KBD", kKBDEnd}, {"VAR", kVar}, {"/VAR", kVarEnd},
    {"CITE", kCite}, {"/CITE", kCiteEnd}, {"ABBR", kAbbr}, {"/ABBR", kAbbrEnd}, {"ACRONYM", kAcronym},
    {"/ACRONYM", kAcronymEnd}, {"A", kA}, {"/A", kAEnd}, {"IMG", kImg}, {"OBJECT", kObject},
    {"/OBJECT", kObjectEnd}, {"BR", kBR}, {"SCRIPT", kScript}, {"/SCRIPT", kScriptEnd}, {"MAP", kMap},
    {"/MAP", kMapEnd}, {"Q", kQ}, {"/Q", kQEnd}, {"SUB", kSub}, {"/SUB", kSubEnd}, {"SUP", kSup}, {"/SUP", kSupEnd},
    {"SPAN", kSpan}, {"/SPAN", kSpanEnd}, {"BDO", kBDO}, {"/BDO", kBDOEnd}, {"BLINK", kBlink},
    {"/BLINK", kBlinkEnd}, {"INPUT", kInput}, {"SELECT", kSelect}, {"/SELECT", kSelectEnd}, {"OPTION", kOption},
    {"/OPTION", kOptionEnd}, {"OPTGROUP", kOptGroup}, {"/OPTGROUP", kOptGroupEnd}, {"TEXTAREA", kTextArea},
    {"/TEXTAREA", kTextAreaEnd}, {"LABEL", kLabel}, {"/LABEL", kLabelEnd}, {"BUTTON", kButton},
    {"/BUTTON", kButtonEnd}, {"H1", kH1}, {"/H1", kH1End}, {"H2", kH2}, {"/H2", kH2End}, {"H3", kH3},
    {"/H3", kH3End}, {"H4", kH4}, {"/H4", kH4End}, {"H5", kH5}, {"/H5", kH5End}, {"H6", kH6}, {"/H6", kH6End},
    {"P", kP}, {"/P", kPEnd}, {"PRE", kPre}, {"/PRE", kPreEnd}, {"UL", kUL}, {"/UL", kULEnd}, {"OL", kOL},
    {"/OL", kOLEnd}, {"DL", kDL}, {"/DL", kDLEnd}, {"DIV", kDiv}, {"/DIV", kDivEnd}, {"NOSCRIPT", kNoScript},
    {"/NOSCRIPT", kNoScriptEnd}, {"BLOCKQUOTE", kBlockQuote}, {"/BLOCKQUOTE", kBlockQuoteEnd}, {"FORM", kForm},
    {"/FORM", kFormEnd}, {"HR", kHR}, {"TABLE", kTable}, {"/TABLE", kTableEnd}, {"FIELDSET", kFieldSet},
    {"/FIELDSET", kFieldSetEnd}, {"ADDRESS", kAddress}, {"/ADDRESS", kAddressEnd}, {"CENTER", kCenter},
    {"/CENTER", kCenterEnd}, {"DIR", kDir}, {"/DIR", kDirEnd}, {"MENU", kMenu}, {"/MENU", kMenuEnd},
    {"CAPTION", kCaption}, {"/CAPTION", kCaptionEnd}, {"COL", kCol}, {"COLGROUP", kColGroup},
    {"/COLGROUP", kColGroupEnd}, {"THEAD", kTHead}, {"/THEAD", kTHeadEnd}, {"TBODY", kTBody}, {"/TBODY", kTBodyEnd},
    {"TFOOT", kTFoot}, {"/TFOOT", kTFootEnd}, {"TD", kTD}, {"/TD", kTDEnd}, {"TH", kTH}, {"/TH", kTHEnd},
    {"TR", kTR}, {"/TR", kTREnd}, {"LI", kLI}, {"/LI", kLIEnd}, {"DD", kDD}, {"/DD", kDDEnd}, {"DT", kDT},
    {"/DT", kDTEnd}, {"AREA", kArea}, {"FRAMESET", kFrameSet}, {"/FRAMESET", kFrameSetEnd}, {"FRAME", kFrame},
    {"NOFRAMES", kNoFrames}, {"/NOFRAMES", kNoFramesEnd}, {"NOBR", kNoBR}, {"/NOBR", kNoBREnd},
};

} // namespace

// 0x97e5ab: characters above 0x7f count as negative numbers.
size_t NameHash::operator()(const cRZString &name) const
{
    size_t sum = 0;
    for (const char c : name.mString) sum += c;
    return sum;
}

void __cdecl FillTagTable()
{
    for (const TagEntry &tag : kTags) Tags().insert(Tag(tag.name, tag.id));
}

void __cdecl AddTags(TagSet &to, const TagSet &from)
{
    for (const int32_t tag : from) to.insert(tag);
}

void __cdecl FillTagSets()
{
    FontStyleTags().insert({kTT, kI, kB, kStrike, kBig, kSmall, kFont, kU});
    PhraseTags().insert({kEM, kStrong, kDFN, kCode, kSamp, kKBD, kVar, kCite, kAbbr, kAcronym});
    SpecialTags().insert({kA, kImg, kObject, kBR, kScript, kMap, kQ, kSub, kSup, kSpan, kBDO, kBlink});
    FormControlTags().insert({kInput, kSelect, kTextArea, kLabel, kButton});

    InlineTags().insert(kText);
    AddTags(InlineTags(), FontStyleTags());
    AddTags(InlineTags(), PhraseTags());
    AddTags(InlineTags(), SpecialTags());
    AddTags(InlineTags(), FormControlTags());

    HeadingTags().insert({kH1, kH2, kH3, kH4, kH5, kH6});
    ListTags().insert({kUL, kOL});

    BlockTags().insert(kP);
    AddTags(BlockTags(), HeadingTags());
    AddTags(BlockTags(), ListTags());
    BlockTags().insert(
        {kPre, kDL, kDiv, kNoScript, kBlockQuote, kForm, kHR, kTable, kFieldSet, kAddress, kCenter});

    AddTags(FlowTags(), InlineTags());
    AddTags(FlowTags(), BlockTags());
}

} // namespace htmltags
