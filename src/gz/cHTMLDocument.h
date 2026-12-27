#pragma once
// cHTMLDocument (0x24c bytes, RVAs 1.18.0.187): a page of the HTML window (cGZWinHTML): its source, the parser that turns
// it into elements, and the images it waits for.
//
// The parser is one member function for each tag. Each is called with its opening tag just read and adds what it makes to
// `parent`; it answers false when the page ends before the tag is closed, or when there is nothing to show. A tag that ends
// an element without being its own closing tag (the next LI after an LI) is pushed back for the caller.
//
//   cHTMLDocument.size.cpp          the reader: source to tags, attributes and text; making, setting up and shutting down
//   cHTMLDocumentImages.size.cpp    the images of the page, and the messages about them and about the layout
//   cHTMLDocumentPage.size.cpp      the page as a whole: DOCTYPE, HEAD and what is in it, BODY
//   cHTMLDocumentBlocks.size.cpp    headings, paragraphs, lists, forms
//   cHTMLDocumentInlines.size.cpp   text, styles, links, images
//   cHTMLDocumentTables.size.cpp    TABLE
//   cHTMLDocumentParts.size.cpp     fonts and bullets, and the tags that are passed over
//   cHTMLDocumentEntities.size.cpp  the names of characters
#include "gz/HTMLTags.h"
#include "gz/HTMLText.h"
#include "gz/cHTMLImageRequester.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"
#include "ui/cHTMLElement.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

class cGZWinHTML;
class cHTMLAnchor;
class cHTMLBODY;
class cHTMLContainerElement;
class cHTMLHR;
class cHTMLIMG;
class cHTMLLink;
class cHTMLMETA;
class cHTMLTABLE;
class cHTMLTR;
class cIGZBuffer;
class cIGZFont;
class cIGZGimexFactory;
class cIGZWWWSystem;
struct cGZWWWOperation;
namespace ifaces {
class cIGZGraphicSystem;
}

// The page as its window sees it (iid 0xe0eca23a, 28 slots; the RVAs are cHTMLDocument's).
class cIHTMLDocument : public cIGZUnknown {
public:
    virtual ~cIHTMLDocument() = default;                                    // slot 3, 0x97e63b
    virtual const cRZString *GetSource() = 0;                               // slot 4, 0x97f13f
    virtual void SetSource(const cRZString *source) = 0;                    // slot 5, 0x986f8f (ret 4)
    virtual int32_t GetFontSizes(uint32_t *sizes, int32_t count) = 0;       // slot 6, 0x97f287 (ret 8)
    virtual void SetFontSizes(const uint32_t *sizes, int32_t count) = 0;    // slot 7, 0x986fa8 (ret 8)
    virtual bool Parse() = 0;                                               // slot 8, 0x985c33
    virtual bool SetSourceAndParse(const cRZString *source) = 0;            // slot 9, 0x985c19 (ret 4)
    virtual bool ParseDoctype() = 0;                                        // slot 10, 0x985ab7
    virtual bool ParseHTML() = 0;                                           // slot 11, 0x984c98
    virtual bool ParsePlainText() = 0;                                      // slot 12, 0x9869c4
    virtual cHTMLBODY *GetBody() = 0;                                       // slot 13, 0x149d00 (folded)
    virtual cHTMLAnchor *FindAnchor(const cRZString *name) = 0;             // slot 14, 0x97f00c (ret 4)
    // Slots 15 and 16: the window lays the page out before it draws it (0x9799ff), and again when an image has come that
    // changes the size of its element.
    virtual bool IsLaidOut() = 0;                                           // slot 15, 0x418a40 (folded)
    virtual void SetLaidOut(bool isLaidOut) = 0;                            // slot 16, 0x983617 (ret 4)
    virtual void RequestImage(cHTMLImageRequester *requester, const cRZString *url) = 0; // slot 17, 0x986bed (ret 8)
    virtual void DropImages() = 0;                                          // slot 18, 0x97e6ae
    virtual void PostRepaint() = 0;                                         // slot 19, 0x9834ae: message 0xae0b7b00
    virtual void PostLayout() = 0;                                          // slot 20, 0x983455: message 0xae0b7b01
    virtual uint32_t GetActiveLinkColor() = 0;                              // slot 21, 0x97f0c5
    virtual uint32_t GetVisitedLinkColor() = 0;                             // slot 22, 0x98140c
    virtual bool HasBlinkingText() = 0;                                     // slot 23, 0x983507: a BLINK
    virtual bool GetBaseURL(cRZString *url) = 0;                            // slot 24, 0x97f0cb (ret 4)
    // The same body as slot 24, GetBaseURL (0x97f0cb); nothing calls it.
    virtual bool GetUnidentified25(cRZString *url) = 0;                     // slot 25
    virtual void GetProportionalFont(cRZString *face, uint32_t *size) = 0;  // slot 26, 0x97f11d (ret 8); eax-ignored: GetFont drops it
    virtual void GetFixedFont(cRZString *face, uint32_t *size) = 0;         // slot 27, 0x97f0f8 (ret 8); eax-ignored: GetFont drops it
};

class cHTMLDocument : public cIHTMLDocument, public cIGZMessageTarget2, public cHTMLImageSource {
public:
    static constexpr uint32_t kLayoutMessage = 0xae0b7b01;
    static constexpr uint32_t kRepaintMessage = 0xae0b7b00;
    static constexpr uint32_t kIid = 0xe0eca23a;              // cIHTMLDocument
    static constexpr uint32_t kMessageTargetIid = 0x452294aa; // cIGZMessageTarget2

    static constexpr int32_t kFontSizeCount = 7; // <FONT SIZE=0> to 6
    static constexpr int32_t kDefaultFontSize = 3;

    struct Font {
        cRZString face; // +0x00
        uint32_t size;  // +0x20
    };

    enum FontChoice : uint32_t {
        kProportionalFont = 1,
        kFixedFont = 2,
        // UNKNOWN: what 8 stands for, here and in kCodeFont: GetFont only passes it on to the font lookup (0x97f22c)
        // and no code tests it
        kHeadingFont = 9,
        kCodeFont = 0xa,
    };
    enum FontStyle : uint32_t { kBold = 1, kItalic = 2, kUnderlined = 4, kStruckThrough = 8 };

    // How text is drawn; the parser keeps those of the open tags on a stack.
    struct TextStyle {
        cRZString face;               // +0x00 empty: the document's
        uint32_t useDocumentFont;     // +0x20 FontChoice; the font group to choose from when no face is there
        uint32_t size;                // +0x24
        uint32_t color;               // +0x28 the graphics system's
        uint32_t flags;               // +0x2c FontStyle
        bool keepSpace;               // +0x30
        bool isLink;                  // +0x31

        TextStyle &operator=(const TextStyle &other); // 0x97e535 (__thiscall, ret 4)
    };

    // An image of the page: there, or on its way.
    struct Image {
        cIGZBuffer *image;                        // +0x00 counted; null until it has come
        std::vector<cHTMLImageRequester *> requesters; // +0x04
        uint32_t request;                         // +0x10 the WWW system's number for it; 0 when it is over
    };
    struct TextLess {
        bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
    };

    using Attributes = std::unordered_map<cRZString, cRZString, htmltags::NameHash, htmltags::NameEqual>;

    cHTMLDocument();                    // 0x97e0b2
    ~cHTMLDocument() noexcept override; // 0x97e3e8; deleting slot 3, 0x97e63b

    // 0x981431 (__thiscall, ret 0x14): once, before anything is parsed. `url` is the page's own; the faces are left as they
    // are for an empty text. `wwwSystem` may be null: then nothing that must be fetched is shown. Always true.
    bool Init(cGZWinHTML *window, cIGZWWWSystem *wwwSystem, const cRZString &url, const cRZString &proportionalFace,
              const cRZString &fixedFace);
    // 0x98713f (__thiscall): lets go of everything Init (0x981431) took and the parser made, once. Always true.
    bool Shutdown();

    // 0x9870ea (__thiscall, ret 4): where the page is from, which is also what its links are relative to until a BASE.
    void SetURL(const cRZString &url);
    // 0x986f0d (__thiscall, ret 4): always true.
    bool SetBaseURL(const cRZString &url);

    // cIGZUnknown, for both faces that have it
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x986b73
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1 (folded)
    uint32_t Release() override;                             // slot 2, 0x986bce

    // cIHTMLDocument
    const cRZString *GetSource() override { return &mSource; }
    void SetSource(const cRZString *source) override { mSource.mString = source->mString; }
    int32_t GetFontSizes(uint32_t *sizes, int32_t count) override;
    void SetFontSizes(const uint32_t *sizes, int32_t count) override;
    bool Parse() override;
    bool SetSourceAndParse(const cRZString *source) override;
    bool ParseDoctype() override;
    bool ParseHTML() override;
    bool ParsePlainText() override;
    cHTMLBODY *GetBody() override { return mBody; }
    cHTMLAnchor *FindAnchor(const cRZString *name) override;
    bool IsLaidOut() override { return mIsLaidOut; }
    void SetLaidOut(bool isLaidOut) override { mIsLaidOut = isLaidOut; }
    void RequestImage(cHTMLImageRequester *requester, const cRZString *url) override;
    void DropImages() override;
    void PostRepaint() override;
    void PostLayout() override;
    uint32_t GetActiveLinkColor() override { return ActiveLinkColor(); }
    uint32_t GetVisitedLinkColor() override { return VisitedLinkColor(); }
    bool HasBlinkingText() override { return mHasBlinkingText; }
    bool GetBaseURL(cRZString *url) override;
    bool GetUnidentified25(cRZString *url) override;
    void GetProportionalFont(cRZString *face, uint32_t *size) override;
    void GetFixedFont(cRZString *face, uint32_t *size) override;

    // cIGZMessageTarget2: slot 3, 0x97ef91. True for the messages it knows: an image has come (from the WWW system), and
    // the two it posts to itself.
    bool DoMessage(void *message) override;

    // cHTMLImageSource: slot 0, 0x97e750. The last requester of an image that has not come cancels it.
    void CancelImage(cHTMLImageRequester *requester) override;

    // 0x981218 (__thiscall, ret 4): reads on to the next tag, or to the text before it, into mTag, mAttributes and mText;
    // with `skipText` text is passed over. mTag.id says which it was: kText, kEndOfPage, or a tag (kUnknown for one that
    // is not in the table, and for a '<' that is never closed). Comments are passed over.
    void NextToken(bool skipText);
    // 0x98732c (__thiscall, ret 4): reads on until just past a tag. False when the page ends first.
    bool SkipTo(htmltags::TagId tag);
    // 0x9872ef (__thiscall)
    void SkipSpace();
    // 0x984272 (__thiscall): reads the text up to the next tag into mText, without its comments. False when there is none.
    bool ReadText();
    // 0x9838eb (__thiscall): takes mAttributeText apart into mAttributes, using it up. A DOCTYPE's is left as it is.
    void ParseAttributes();
    // 0x97f047 (__thiscall, ret 0xc): an attribute of the current tag, removed from it with `remove`. `value` is empty,
    // and the answer false, when the tag has none.
    bool TakeAttribute(const char *name, cRZString *value, bool remove);

    // 0x97f2d5 (__thiscall, ret 8): the character that a name stands for ("amp"), or "?" for one that is not known.
    cRZString GetEntity(const cRZString &name);
    // 0x97f146 (__thiscall, ret 4): the font for a style, counted for the caller: the first of its faces there is, else the
    // font system's own choice.
    cIGZFont *GetFont(const TextStyle &style);

    enum BulletShape : uint32_t {
        kDisc = 0,
        // Any other shape makes an empty image (0x97eedd); the only call (0x985207) passes 0.
    };
    // 0x97ed75 (__thiscall, ret 4): the bullet of a list item, in the current style. Null when the image cannot be made.
    cHTMLIMG *MakeBullet(BulletShape shape);

    // 0x986b60, 0x986b21 (__thiscall): keeps mStyle for the end of a tag, and brings it back.
    void PushStyle() { mStyles.push_back(mStyle); }
    void PopStyle();

    // 0x986d2a (__thiscall, ret 4): the WWW system's answer to RequestImage.
    void ImageArrived(const cGZWWWOperation *result);
    // 0x98350b (__thiscall, ret 8)
    void LoadImage(const cRZString &path, cIGZBuffer **image);

    // The parser: the page
    bool ParsePage();       // 0x984cc5: from the HTML tag on, which may be missing; always true
    bool ParseHead();       // 0x984b05: always true
    bool ParseTitle();      // 0x9867f9
    bool ParseBase();       // 0x983c24
    bool ParseMeta();       // 0x9855a5
    bool ParseLink();       // 0x985303
    bool SkipStyle();       // 0x9860e1
    bool SkipScript();      // 0x9859ec
    bool ParseBody();       // 0x983f72

    // What may stand in an element: 0x984707, 0x983d2b, 0x985103 (__thiscall, ret 4), each for the current tag.
    bool ParseFlow(cHTMLContainerElement *parent);
    bool ParseBlock(cHTMLContainerElement *parent);
    bool ParseInline(cHTMLContainerElement *parent);

    // blocks
    bool ParseHeading(cHTMLContainerElement *parent);        // 0x984d48
    bool ParseList(cHTMLContainerElement *parent);           // 0x985443: UL or OL
    bool ParseUnorderedList(cHTMLContainerElement *parent);  // 0x986a36
    bool ParseOrderedList(cHTMLContainerElement *parent);    // 0x985683
    // 0x985207 (__thiscall, ret 8): with a bullet for kBulleted.
    static constexpr int32_t kBulleted = -1;
    bool ParseListItem(cHTMLContainerElement *parent, int32_t number);
    bool ParseDefinitionList(cHTMLContainerElement *parent); // 0x984598
    bool ParseDefinitionTerm(cHTMLContainerElement *parent); // 0x98465b
    bool ParseDefinition(cHTMLContainerElement *parent);     // 0x9843cf
    bool ParseParagraph(cHTMLContainerElement *parent);      // 0x985807
    bool ParsePreformatted(cHTMLContainerElement *parent);   // 0x985966
    bool ParseDIV(cHTMLContainerElement *parent);            // 0x98447e
    bool ParseCenter(cHTMLContainerElement *parent);         // 0x98438d
    // 0x9844e0 (__thiscall, ret 0xc): DIV and CENTER.
    bool ParseDivision(cHTMLContainerElement *parent, htmltags::TagId end, htmltext::HorizontalAlignment alignment);
    bool ParseBlockQuote(cHTMLContainerElement *parent);     // 0x983ea1
    bool ParseRule(cHTMLContainerElement *parent);           // 0x984b9c: HR
    bool ParseForm(cHTMLContainerElement *parent);           // 0x9849e5

    // inline
    void AddText(const cRZString &text, cHTMLContainerElement *parent); // 0x983417 (__thiscall, ret 8)
    bool ParseFontStyle(cHTMLContainerElement *parent);      // 0x984767: FontStyleTags()
    bool ParsePhrase(cHTMLContainerElement *parent);         // 0x98589a: PhraseTags()
    bool ParseSpecial(cHTMLContainerElement *parent);        // 0x98604c: SpecialTags()
    bool ParseAnchor(cHTMLContainerElement *parent);         // 0x983624
    bool ParseImage(cHTMLContainerElement *parent);          // 0x984efd
    bool ParseLineBreak(cHTMLContainerElement *parent);      // 0x9841e5
    bool ParseMap(cHTMLContainerElement *parent);            // 0x985468
    bool ParseArea(cHTMLContainerElement *parent);           // 0x983810
    bool ParseSpan(cHTMLContainerElement *parent);           // 0x985c8f
    bool ParseBlink(cHTMLContainerElement *parent);          // 0x983c74
    bool ParseFormControl(cHTMLContainerElement *parent);    // 0x984abd: FormControlTags()
    bool ParseInput(cHTMLContainerElement *parent);          // 0x9851c8
    bool ParseSelect(cHTMLContainerElement *parent);         // 0x985a1e
    bool ParseOption(cHTMLContainerElement *parent);         // 0x985789

    // tables
    bool ParseTable(cHTMLContainerElement *parent);          // 0x9860fd
    bool ParseColumn(cHTMLTABLE *) { return true; }          // (folded): COL is not looked at
    bool ParseColumnGroup(cHTMLTABLE *table);                // 0x9843a0
    bool ParseTableHead(cHTMLTABLE *table);                  // 0x9867b1
    bool ParseTableFoot(cHTMLTABLE *table);                  // 0x9866d3
    bool ParseTableBody(cHTMLTABLE *table);                  // 0x9863de
    bool ParseTableRow(cHTMLTABLE *table);                   // 0x986833
    bool ParseTableHeading(cHTMLTR *row);                    // 0x98671b
    bool ParseTableCell(cHTMLTR *row);                       // 0x986432

    // The parser's handlers of the tags the window does not show: each passes over everything up to the closing tag, and is
    // false when there is none. The element the tag stands in is not looked at.
    bool SkipAddress(cHTMLContainerElement *parent);     // 0x983806
    bool SkipBDO(cHTMLContainerElement *parent);         // 0x983c6a
    bool SkipButton(cHTMLContainerElement *parent);      // 0x98425b
    bool SkipCaption(cHTMLContainerElement *parent);     // 0x984265
    bool SkipDir(cHTMLContainerElement *parent);         // 0x984471
    bool SkipFieldSet(cHTMLContainerElement *parent);    // 0x9846fd
    bool SkipLabel(cHTMLContainerElement *parent);       // 0x9851fd
    bool SkipMenu(cHTMLContainerElement *parent);        // 0x985598
    bool SkipNoScript(cHTMLContainerElement *parent);    // 0x98566f
    bool SkipObject(cHTMLContainerElement *parent);      // 0x985679
    bool SkipOptGroup(cHTMLContainerElement *parent);    // 0x98577f
    bool SkipQ(cHTMLContainerElement *parent);           // 0x9859e2
    bool SkipSub(cHTMLContainerElement *parent);         // 0x9860e9
    bool SkipSup(cHTMLContainerElement *parent);         // 0x9860f3
    bool SkipTextArea(cHTMLContainerElement *parent);    // 0x9866c9

    // The images of the bullets made so far, for all pages. The image releases them at exit (0x98742c).
    struct Bullet {
        uint32_t size;
        BulletShape shape;
        uint32_t color;    // the graphics system's
        cIGZBuffer *image; // counted
    };
    static std::vector<Bullet> &Bullets();

    // The colours of a page that names none, the graphics system's. The first document made asks it for them (and fills the
    // tables of htmltags).
    static uint32_t &TextColor();
    static uint32_t &VisitedLinkColor();
    static uint32_t &LinkColor();
    static uint32_t &ActiveLinkColor();
    static bool &HasSharedData();

    std::map<cRZString, int32_t, TextLess> mEntities; // +0x00c GetEntity's; empty until it is first asked
    cHTMLBODY *mBody;                // +0x014 owned
    bool mInitialized;               // +0x018
    uint32_t mRefCount;              // +0x01c
    uint32_t mUnused20;        // +0x020 unused: 1 from the constructor (0x97e0da), never read
    uint32_t mUnused24;        // +0x024 unused: 0 from the constructor (0x97e0ed), never read
    bool mTokenPushedBack;           // +0x028 the next NextToken answers the current token again
    bool mIsLaidOut;                 // +0x029
    bool mHasBlinkingText;           // +0x02a
    cGZWinHTML *mWindow;             // +0x02c counted
    cIGZWWWSystem *mWWWSystem;       // +0x030 counted
    cRZCriticalSection mLock;        // +0x034 over mImages
    ifaces::cIGZGraphicSystem *mGraphicSystem; // +0x03c
    Font mProportionalFont;          // +0x040
    Font mFixedFont;                 // +0x064
    cRZString mVersion;              // +0x088 from the DOCTYPE
    cRZString mLanguage;             // +0x0a8 from the DOCTYPE
    cRZString mTitle;                // +0x0c8
    std::vector<cHTMLMETA *> mMetas; // +0x0e8 owned
    cRZString *mBaseURL;             // +0x0f4 owned
    cRZString *mURL;                 // +0x0f8 owned
    std::vector<cHTMLLink *> mLinks; // +0x0fc owned
    std::vector<cHTMLAnchor *> mAnchors; // +0x108 the ones with a name, in the body
    htmltags::Tag mTag;              // +0x114 the current token
    cRZString mAttributeText;        // +0x138
    cRZString mText;                 // +0x158
    Attributes mAttributes;          // +0x178
    int32_t mOrderedLists;           // +0x198 how many there were so far
    int32_t mUnorderedLists;         // +0x19c likewise
    TextStyle mStyle;                // +0x1a0 of the text that comes next
    htmltext::HorizontalAlignment mAlignment; // +0x1d4
    std::vector<TextStyle> mStyles;  // +0x1d8
    std::vector<htmltext::HorizontalAlignment> mAlignments; // +0x1e4
    std::vector<uint32_t> mUnused1f0; // +0x1f0 unused: empty from the constructor (0x97e1fb), never filled or read
    cRZString mSource;               // +0x1fc
    uint32_t mPosition;              // +0x21c in mSource
    std::map<cRZString, Image, TextLess> mImages; // +0x220 by URL
    cIGZGimexFactory *mImageLoader;  // +0x228 counted, made by LoadImage
    uint32_t mFontSizes[kFontSizeCount]; // +0x22c
    cRZAutoRefCount<cIGZMessageServer2> mMessageServer; // +0x248

private:
    static cIGZBuffer *FindBullet(uint32_t size, BulletShape shape, uint32_t color);
    cIGZBuffer *DrawBullet(uint32_t size, BulletShape shape, uint32_t color);
    bool AtComment() const;
    void SkipComment();
    void PostToSelf(uint32_t type);

    // Everything up to the next tag that is not one of these goes into `parent`.
    void ParseFlowContent(cHTMLContainerElement *parent);
    void ParseInlineContent(cHTMLContainerElement *parent);
    void ParseTableRows(cHTMLTABLE *table, htmltags::TagId end);
    // How the handlers end. The current tag is the closing one, or the page is read up to it: false when it ends first.
    bool ReachEnd(htmltags::TagId end);
    // 0x7250f0 (folded): a tag that is not the closing one is left for the caller.
    void LeaveUnless(htmltags::TagId end);
    // An element the parser made and has no use for. The anchors in it are forgotten.
    void Discard(cHTMLElement *element);
    void ForgetAnchors(cHTMLElement *element);
    // Into `parent`, or gone when there is nothing in it: whether it was kept.
    bool AddUnlessEmpty(cHTMLContainerElement *element, cHTMLContainerElement *parent);

    // A URL of the page, complete. Empty while the page has no URL of its own.
    cRZString Complete(const cRZString &url) const;
    // TableElement: cHTMLTABLE, cHTMLTR or cHTMLTD. The current tag's BACKGROUND.
    template <class TableElement> void ParseBackground(TableElement *element);
    bool ParseListContent(cHTMLContainerElement *list, bool isNumbered, htmltags::TagId end);
    // DefinitionPart: cHTMLDT or cHTMLDD.
    template <class DefinitionPart> bool ParseDefinitionPart(cHTMLContainerElement *parent, htmltags::TagId end);
    void ParseSpanStyle(const std::string &style);
    void ApplySpanStyle(const std::string &name, const cRZString &value);
    void ParseFont();

    void PushAlignment(htmltext::HorizontalAlignment alignment);
    void PopAlignment();
};
static_assert(sizeof(cHTMLDocument) == 0x24c, "cHTMLDocument size: 0x97e64c");
static_assert(sizeof(cHTMLDocument::Bullet) == 0x10);
static_assert(sizeof(cHTMLDocument::TextStyle) == 0x34 && sizeof(cHTMLDocument::Image) == 0x14);

// The hook's entry point (docs/standalone-shape.md).
struct cHTMLDocumentAdapters {
    static cHTMLDocument *__fastcall Construct(void *memory); // 0x97e0b2
};

struct cHTMLDocumentLayout {
    static_assert(offsetof(cHTMLDocument, mEntities) == 0xc && offsetof(cHTMLDocument, mBody) == 0x14 &&
                  offsetof(cHTMLDocument, mInitialized) == 0x18 && offsetof(cHTMLDocument, mTokenPushedBack) == 0x28 &&
                  offsetof(cHTMLDocument, mWindow) == 0x2c && offsetof(cHTMLDocument, mWWWSystem) == 0x30 &&
                  offsetof(cHTMLDocument, mLock) == 0x34 && offsetof(cHTMLDocument, mProportionalFont) == 0x40 &&
                  offsetof(cHTMLDocument, mVersion) == 0x88 && offsetof(cHTMLDocument, mMetas) == 0xe8 &&
                  offsetof(cHTMLDocument, mBaseURL) == 0xf4 && offsetof(cHTMLDocument, mURL) == 0xf8 &&
                  offsetof(cHTMLDocument, mLinks) == 0xfc && offsetof(cHTMLDocument, mAnchors) == 0x108);
    static_assert(offsetof(cHTMLDocument, mTag) == 0x114 && offsetof(cHTMLDocument, mAttributeText) == 0x138 &&
                  offsetof(cHTMLDocument, mText) == 0x158 && offsetof(cHTMLDocument, mAttributes) == 0x178 &&
                  offsetof(cHTMLDocument, mStyle) == 0x1a0 && offsetof(cHTMLDocument, mStyles) == 0x1d8 &&
                  offsetof(cHTMLDocument, mSource) == 0x1fc && offsetof(cHTMLDocument, mPosition) == 0x21c &&
                  offsetof(cHTMLDocument, mImages) == 0x220 && offsetof(cHTMLDocument, mImageLoader) == 0x228 &&
                  offsetof(cHTMLDocument, mFontSizes) == 0x22c && offsetof(cHTMLDocument, mMessageServer) == 0x248);
};

TS2_OWNED_STATIC(std::vector<cHTMLDocument::Bullet>, 10f4f20);
inline std::vector<cHTMLDocument::Bullet> &cHTMLDocument::Bullets() { return ts2_rva_10f4f20; }

TS2_OWNED_STATIC(uint32_t, 10f4ea4);
TS2_OWNED_STATIC(uint32_t, 10f4ea8);
TS2_OWNED_STATIC(uint32_t, 10f4eac);
TS2_OWNED_STATIC(uint32_t, 10f4eb0);
TS2_OWNED_STATIC(bool, 10f4eb4);
inline uint32_t &cHTMLDocument::TextColor() { return ts2_rva_10f4ea4; }
inline uint32_t &cHTMLDocument::VisitedLinkColor() { return ts2_rva_10f4ea8; }
inline uint32_t &cHTMLDocument::LinkColor() { return ts2_rva_10f4eac; }
inline uint32_t &cHTMLDocument::ActiveLinkColor() { return ts2_rva_10f4eb0; }
inline bool &cHTMLDocument::HasSharedData() { return ts2_rva_10f4eb4; }
