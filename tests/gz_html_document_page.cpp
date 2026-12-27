// Whole HTML pages (src/gz/cHTMLDocument*.size.cpp, HTMLElements.size.cpp, HTMLTableElements.size.cpp, cHTMLLayout.size.cpp).
//
// Each side makes its own page with its own constructor (0x97e0b2, which also fills the shared tables and colours), sets
// it up (0x981431) in a world of fakes that behave (gz_html_document_fx.h) and has it read random HTML (gz_html_writer.h).
// Nothing is called across: the parser's functions, the elements' constructors, setters and virtuals, the images and the
// messages are reached as the window reaches them, through the page's and the elements' own vtables. After every step the
// page, every element in it and everything the fakes were asked are compared. Then come, in random order, answers from the
// web, messages, the layout, drawing, clicks, and another page; and last the end, with images still on their way.
//
// Narrowings:
// - 0x97e0b2: the constructor leaves the current tag's number alone (0x97e183), the style's numbers (0x97e1c6) and the
//   reading position (0x97e20d); the original's are set to 0. Init and Parse store them before the game reads them.
// - 0x983624: an anchor that is dropped stays in the page's list (0x9837df). The dead ones are taken out of the
//   original's list; ours must hold none.
// - 0x9869c4: the anchors of the page before stay in the list when their body is deleted (0x9869d2); treated the same
//   way.
// - 0x97f00c: so it looks through living anchors only: 0x97f027 reads the name of each.
// - 0x985303, 0x9885a5: without a base URL a LINK's complete URL is whatever the heap held (0x985378); the original's
//   is set to null.
// - 0x986bed: a page without a WWW system has no images here: 0x986d01 calls the system unchecked.
//   cHTMLDocument_WithoutWeb holds ours alone to asking for nothing.
// - 0x984767: no FONT SIZE of 2^31 or more: 0x9848b3 reads before the table of sizes.
// - 0x98aa7b: the mark that 0x98ad32 leaves on a column that was widened is not compared: nothing reads it before the
//   next layout.
// - 0x97e5d4: the name of a MAP is not freed by the original (0x97e5da); what it leaves behind is not compared.
//
// What the pages reach, by class:
// cHTMLDocument: 0x97e0b2 0x97e3e8 0x97e535 0x97e63b 0x97e6ae 0x97e750 0x97ef91 0x97f00c 0x97f0c5 0x97f0cb 0x97f0f8
//   0x97f11d 0x97f13f 0x97f287 0x98140c 0x981431 0x983417 0x983455 0x9834ae 0x98350b 0x983617 0x983624 0x983810
//   0x983c24 0x983c74 0x983d2b 0x983ea1 0x983f72 0x9841e5 0x98438d 0x9843a0 0x9843cf 0x98447e 0x9844e0 0x984598
//   0x98465b 0x984707 0x984767 0x9849e5 0x984abd 0x984b05 0x984b9c 0x984c98 0x984cc5 0x984d48 0x984efd 0x985103
//   0x9851c8 0x985207 0x985303 0x985443 0x985468 0x9855a5 0x985683 0x985789 0x985807 0x98589a 0x985966 0x9859ec
//   0x985a1e 0x985ab7 0x985c19 0x985c33 0x985c8f 0x98604c 0x9860e1 0x9860fd 0x9863de 0x986432 0x9866d3 0x98671b
//   0x9867b1 0x9867f9 0x986833 0x9869c4 0x986a36 0x986b21 0x986b60 0x986b73 0x986bc6 0x986bce 0x986be5 0x986bed
//   0x986d2a 0x986f0d 0x986f8f 0x986fa8 0x9870ea
// cGZWinHTML: 0x97a2a3
// cHTMLAnchor: 0x986eae 0x986fe4 0x98704c 0x9884de 0x988a90 0x988d8d 0x989352 0x98b2f6 0x98b33a
// cHTMLBLINK: 0x989eb8
// cHTMLBODY: 0x986ee0 0x9884fd 0x988ac5 0x988daf 0x988f04 0x989361 0x989469 0x989563 0x989612 0x98a6fd
// cHTMLBR: 0x97e059 0x989d88 0x98a6d1 0x98a724 0x98b3e7
// cHTMLBlockQuote: 0x98a74b
// cHTMLContainerElement: 0x97e08c 0x97e5f6 0x988b0d 0x9890e0 0x989247 0x98925a 0x9895a0 0x989ee3 0x989f06 0x98a559
//   0x98a7a2 0x98a7ab 0x98a7f0 0x98b2ce 0x98b37e 0x98b383
// cHTMLElement: 0x98a6e8
// cHTMLHR: 0x97e2ed 0x97e618 0x989f0f 0x98a819
// cHTMLLayout: 0x978e09 0x97d054 0x97d0fe 0x97d33e 0x97d3c2 0x97d46f 0x97d48d 0x989c32
// cHTMLLink: 0x9885a5
// cHTMLList: 0x9885c5
// cHTMLListItem: 0x98a9f5
// cHTMLListItemHangingIndent: 0x98aa30
// cHTMLMAP: 0x97e5d4 0x98707e
// cHTMLMETA: 0x986f59 0x987016 0x9870b4 0x9885e6 0x988be4 0x988e15
// cHTMLP: 0x98aa3f
// cHTMLTABLE: 0x988605 0x988c28 0x988e37 0x988f1e 0x9890cb 0x9890f3 0x989165 0x989405 0x9894ea 0x989ccc 0x989cf8
//   0x989d18 0x989d3d 0x989d68 0x98a0cc 0x98aa7b
// cHTMLTD: 0x988698 0x988c94 0x988e5c 0x988ec5 0x988f2b 0x989506 0x9895d7 0x98a239 0x98a663 0x98af68 0x98afe1 0x98b3c2
// cHTMLTR: 0x9886d5 0x988cd2 0x988e7e 0x9890b9 0x98912c 0x9893df 0x989437 0x98a417 0x98b03e
#include "gz_html_session.h"

using namespace htmlfx;

#define HTML_TABLE(name, symbol)                     \
    extern "C" const uint8_t ts2_test_##name;        \
    __pragma(comment(linker, "/alternatename:_ts2_test_" #name "=" symbol))

HTML_TABLE(document, "??_7cHTMLDocument@@6BcIHTMLDocument@@@")
HTML_TABLE(target, "??_7cHTMLDocument@@6BcIGZMessageTarget2@@@")
HTML_TABLE(source, "??_7cHTMLDocument@@6BcHTMLImageSource@@@")
HTML_TABLE(container, "??_7cHTMLContainerElement@@6B@")
HTML_TABLE(body, "??_7cHTMLBODY@@6BcHTMLContainerElement@@@")
HTML_TABLE(body_requester, "??_7cHTMLBODY@@6BcHTMLImageRequester@@@")
HTML_TABLE(anchor, "??_7cHTMLAnchor@@6B@")
HTML_TABLE(area, "??_7cHTMLAREA@@6B@")
HTML_TABLE(blink, "??_7cHTMLBLINK@@6B@")
HTML_TABLE(quotation, "??_7cHTMLBlockQuote@@6B@")
HTML_TABLE(line_break, "??_7cHTMLBR@@6BcHTMLElement@@@")
HTML_TABLE(line_break_inline, "??_7cHTMLBR@@6BcHTMLInlineElement@@@")
HTML_TABLE(definition, "??_7cHTMLDD@@6B@")
HTML_TABLE(division, "??_7cHTMLDIV@@6B@")
HTML_TABLE(term, "??_7cHTMLDT@@6B@")
HTML_TABLE(form, "??_7cHTMLFORM@@6B@")
HTML_TABLE(heading, "??_7cHTMLHeading@@6B@")
HTML_TABLE(rule, "??_7cHTMLHR@@6B@")
HTML_TABLE(input, "??_7cHTMLINPUT@@6B@")
HTML_TABLE(list, "??_7cHTMLList@@6B@")
HTML_TABLE(item, "??_7cHTMLListItem@@6B@")
HTML_TABLE(hanging_indent, "??_7cHTMLListItemHangingIndent@@6B@")
HTML_TABLE(map, "??_7cHTMLMAP@@6B@")
HTML_TABLE(meta, "??_7cHTMLMETA@@6B@")
HTML_TABLE(option, "??_7cHTMLOPTION@@6B@")
HTML_TABLE(paragraph, "??_7cHTMLP@@6B@")
HTML_TABLE(select, "??_7cHTMLSELECT@@6B@")
HTML_TABLE(span, "??_7cHTMLSPAN@@6B@")
HTML_TABLE(table, "??_7cHTMLTABLE@@6BcHTMLContainerElement@@@")
HTML_TABLE(table_requester, "??_7cHTMLTABLE@@6BcHTMLImageRequester@@@")
HTML_TABLE(cell, "??_7cHTMLTD@@6BcHTMLContainerElement@@@")
HTML_TABLE(cell_requester, "??_7cHTMLTD@@6BcHTMLImageRequester@@@")
HTML_TABLE(table_heading, "??_7cHTMLTH@@6B@")
HTML_TABLE(row, "??_7cHTMLTR@@6BcHTMLContainerElement@@@")
HTML_TABLE(row_requester, "??_7cHTMLTR@@6BcHTMLImageRequester@@@")

namespace {

constexpr vtpair::Entry kPageTables[] = {
    {"cHTMLDocument", 0xe5c3e8u, []() -> const void * { return &ts2_test_document; }},
    {"cHTMLDocument (cIGZMessageTarget2)", 0xe5c45cu, []() -> const void * { return &ts2_test_target; }},
    {"cHTMLDocument (cHTMLImageSource)", 0xe5c470u, []() -> const void * { return &ts2_test_source; }},
    {"cHTMLContainerElement", 0xe5bfccu, []() -> const void * { return &ts2_test_container; }},
    {"cHTMLBODY", 0xe5cda0u, []() -> const void * { return &ts2_test_body; }},
    {"cHTMLBODY (cHTMLImageRequester)", 0xe5cdd4u, []() -> const void * { return &ts2_test_body_requester; }},
    {"cHTMLAnchor", 0xe5cd6cu, []() -> const void * { return &ts2_test_anchor; }},
    {"cHTMLAREA", 0xe5c000u, []() -> const void * { return &ts2_test_area; }},
    {"cHTMLBLINK", 0xe5c034u, []() -> const void * { return &ts2_test_blink; }},
    {"cHTMLBlockQuote", 0xe5c068u, []() -> const void * { return &ts2_test_quotation; }},
    {"cHTMLBR", 0xe5c09cu, []() -> const void * { return &ts2_test_line_break; }},
    {"cHTMLBR (cHTMLInlineElement)", 0xe5c0ccu, []() -> const void * { return &ts2_test_line_break_inline; }},
    {"cHTMLDD", 0xe5c0e4u, []() -> const void * { return &ts2_test_definition; }},
    {"cHTMLDIV", 0xe5c118u, []() -> const void * { return &ts2_test_division; }},
    {"cHTMLDT", 0xe5c14cu, []() -> const void * { return &ts2_test_term; }},
    {"cHTMLFORM", 0xe5c180u, []() -> const void * { return &ts2_test_form; }},
    {"cHTMLHeading", 0xe5c1b4u, []() -> const void * { return &ts2_test_heading; }},
    {"cHTMLHR", 0xe5c1e8u, []() -> const void * { return &ts2_test_rule; }},
    {"cHTMLINPUT", 0xe5c218u, []() -> const void * { return &ts2_test_input; }},
    {"cHTMLList", 0xe5ce68u, []() -> const void * { return &ts2_test_list; }},
    {"cHTMLListItem", 0xe5c248u, []() -> const void * { return &ts2_test_item; }},
    {"cHTMLListItemHangingIndent", 0xe5c27cu, []() -> const void * { return &ts2_test_hanging_indent; }},
    {"cHTMLMAP", 0xe5c2b0u, []() -> const void * { return &ts2_test_map; }},
    {"cHTMLMETA", 0xe5ce9cu, []() -> const void * { return &ts2_test_meta; }},
    {"cHTMLOPTION", 0xe5c2e4u, []() -> const void * { return &ts2_test_option; }},
    {"cHTMLP", 0xe5c318u, []() -> const void * { return &ts2_test_paragraph; }},
    {"cHTMLSELECT", 0xe5c34cu, []() -> const void * { return &ts2_test_select; }},
    {"cHTMLSPAN", 0xe5c380u, []() -> const void * { return &ts2_test_span; }},
    {"cHTMLTABLE", 0xe5ceccu, []() -> const void * { return &ts2_test_table; }},
    {"cHTMLTABLE (cHTMLImageRequester)", 0xe5cf00u, []() -> const void * { return &ts2_test_table_requester; }},
    {"cHTMLTD", 0xe5cf4cu, []() -> const void * { return &ts2_test_cell; }},
    {"cHTMLTD (cHTMLImageRequester)", 0xe5cf80u, []() -> const void * { return &ts2_test_cell_requester; }},
    {"cHTMLTH", 0xe5c3b4u, []() -> const void * { return &ts2_test_table_heading; }},
    {"cHTMLTR", 0xe5cf0cu, []() -> const void * { return &ts2_test_row; }},
    {"cHTMLTR (cHTMLImageRequester)", 0xe5cf40u, []() -> const void * { return &ts2_test_row_requester; }},
};
REGISTER_VT_PAIRS(kPageTables);

} // namespace

DIFF_TEST(cHTMLDocument_Page, 0x985c33)
{
    const StandIns standIns;
    Seen seen;
    for (uint32_t seed = 0; seed < 1000 && ctx.failures.empty(); ++seed) {
        InBothWorlds(ctx, "page", seed, [&](bool ours) { Session(ctx, ours, seed, seen).Run(); });
    }
    if (!ctx.failures.empty()) return;
    static constexpr cHTMLElement::Kind kExpected[] = {
        cHTMLElement::kBody, cHTMLElement::kText, cHTMLElement::kHeading, cHTMLElement::kImage, cHTMLElement::kAnchor, cHTMLElement::kRule,
        cHTMLElement::kUnorderedList, cHTMLElement::kOrderedList, cHTMLElement::kDefinitionList, cHTMLElement::kDefinitionTerm,
        cHTMLElement::kDefinitionDescription, cHTMLElement::kListItem, cHTMLElement::kTable, cHTMLElement::kTableRow, cHTMLElement::kTableCell,
        cHTMLElement::kTableHeading, cHTMLElement::kDivision, cHTMLElement::kBlockQuote, cHTMLElement::kParagraph, cHTMLElement::kLineBreak,
        cHTMLElement::kMap, cHTMLElement::kArea, cHTMLElement::kForm, cHTMLElement::kInput, cHTMLElement::kSelect, cHTMLElement::kOption,
        cHTMLElement::kBlink, cHTMLElement::kSpan};
    for (const cHTMLElement::Kind kind : kExpected) {
        if (seen.kinds[kind] < 20) ctx.Fail("only %u elements of kind %u", seen.kinds[kind], uint32_t(kind));
    }
    if (!seen.anchorsFound || !seen.anchorsMissed) ctx.Fail("%u anchors found, %u not", seen.anchorsFound, seen.anchorsMissed);
    if (!seen.hits[0] || !seen.hits[1] || !seen.hits[2]) ctx.Fail("%u misses, %u and %u hits", seen.hits[0], seen.hits[1], seen.hits[2]);
    if (!seen.images || !seen.files || !seen.failures || !seen.again || !seen.cancelled) {
        ctx.Fail("%u images came as data, %u as files, %u not, %u again, %u were cancelled", seen.images, seen.files, seen.failures,
                 seen.again, seen.cancelled);
    }
}

DIFF_TEST(cHTMLDocument_Tables, 0x98aa7b)
{
    const StandIns standIns;
    Seen seen;
    for (uint32_t seed = 0; seed < 60 && ctx.failures.empty(); ++seed) {
        InBothWorlds(ctx, "tables", seed, [&](bool ours) { Session(ctx, ours, seed, seen).RunTables(); });
    }
}

// What random pages seldom hold: an image at the left that ends with the line before a list item, rows with nothing in them
// but a WIDTH, and a SPAN with a font-size in text of every size.
DIFF_TEST(cHTMLDocument_Corners, 0x98a9f5)
{
    const StandIns standIns;
    Seen seen;
    for (uint32_t seed = 0; seed < 200 && ctx.failures.empty(); ++seed) {
        const std::string number = std::to_string(seed / 5);
        const std::string pages[] = {
            "<UL><IMG SRC=a.gif ALIGN=left WIDTH=20 HEIGHT=" + number + ">text<LI>an item</LI><LI>and another</UL>",
            "text<OL><LI>an item<IMG SRC=a.gif ALIGN=left WIDTH=9 HEIGHT=" + number + ">text<LI>and another</OL>",
            "<TABLE><TR><TD WIDTH=" + number + "></TD></TR><TR><TD WIDTH=30></TD><TD>x</TABLE>",
            "<TABLE CELLPADDING=1><TR><TD WIDTH=" + number + "></TD><TD></TD></TR><TR></TR><TR><TH>x</TABLE>",
            "<FONT SIZE=" + std::to_string(seed / 5 % 7) + ">text<SPAN STYLE=\"font-size: 9px\">in a size</SPAN></FONT>",
        };
        InBothWorlds(ctx, "corner", seed, [&](bool ours) { Session(ctx, ours, seed, seen).RunOn(pages[seed % std::size(pages)]); });
    }
}

// What no page of the game leads to: a font system without a font, a style too many taken back, and a second page, for
// which the shared tables and colours are there already.
DIFF_TEST(cHTMLDocument_Odds, 0x9841e5)
{
    const StandIns standIns;
    InBothWorlds(ctx, "odds", 0, [&](bool ours) {
        gFontSys.On(11, [](Fake &, const uint32_t *) -> uint32_t { return 0; });
        const cRZString url("http://host/dir/page.html"), face, source("<HTML><BODY><BR><HR></BODY></HTML>");
        for (int page = 0; page < 2; ++page) {
            LivePage live(ctx, ours);
            ours ? live->PopStyle() : ctx.Original<void(__thiscall *)(cHTMLDocument *)>(0x986b21)(live.Get());
            live.Init(&gWeb, url, face, face);
            Note("parsed", live->SetSourceAndParse(&source));
            NotePage(live);
            live.Destroy(true);
        }
    });
}

// The functions that tell the tags apart, with every tag there is: the sets that are asked before leave out some that they
// know (DIR and MENU, 0x983e87) and all that they do not.
DIFF_TEST(cHTMLDocument_EveryTag, 0x983d2b)
{
    struct Chooser {
        const char *name;
        uint32_t rva;
        bool (cHTMLDocument::*ours)(cHTMLContainerElement *);
    };
    static constexpr Chooser kChoosers[] = {
        {"ParseBlock", 0x983d2b, &cHTMLDocument::ParseBlock},     {"ParseInline", 0x985103, &cHTMLDocument::ParseInline},
        {"ParseFlow", 0x984707, &cHTMLDocument::ParseFlow},       {"ParseList", 0x985443, &cHTMLDocument::ParseList},
        {"ParseSpecial", 0x98604c, &cHTMLDocument::ParseSpecial}, {"ParseFormControl", 0x984abd, &cHTMLDocument::ParseFormControl},
    };
    constexpr uint32_t kTagCount = 164;
    const StandIns standIns;
    uint32_t taken = 0;
    for (uint32_t seed = 0; seed < std::size(kChoosers) * kTagCount && ctx.failures.empty(); ++seed) {
        const Chooser &chooser = kChoosers[seed / kTagCount];
        InBothWorlds(ctx, chooser.name, seed, [&](bool ours) {
            std::mt19937 rng(seed);
            Writer writer(rng);
            LivePage page(ctx, ours);
            const cRZString url("http://host/dir/page.html"), face, empty("<HTML><BODY></BODY></HTML>");
            page.Init(&gWeb, url, face, face);
            page->SetSourceAndParse(&empty);
            page->mText.mString = "a text";
            page->mSource.mString = writer.Text() + "<LI>" + writer.Text() + writer.Flow(1);
            page->mPosition = 0;
            page->mTokenPushedBack = false;
            page->mTag.id = static_cast<htmltags::TagId>(seed % kTagCount);
            cHTMLDocument *const self = page.Get();
            const bool isTaken = ours ? (self->*chooser.ours)(self->mBody)
                                      : ctx.Original<bool(__thiscall *)(cHTMLDocument *, cHTMLContainerElement *)>(chooser.rva)(self, self->mBody);
            Note("taken", isTaken);
            taken += isTaken;
            page->mAnchors = LiveAnchors(page->mAnchors, {page->mBody});
            NotePage(page);
            page.Destroy(true);
            for (const Post &post : gPosts) post.message->Release();
            gPosts.clear();
        });
    }
    if (taken < 100 && ctx.failures.empty()) ctx.Fail("only %u tags were taken", taken);
}

// A page that Init (0x981431) has not set up has no URL, no web and no style of its own.
DIFF_TEST(cHTMLDocument_WithoutURL, 0x984c98)
{
    const StandIns standIns;
    uint32_t links = 0;
    for (uint32_t seed = 0; seed < 800 && ctx.failures.empty(); ++seed) {
        InBothWorlds(ctx, "page without a URL", seed, [&](bool ours) {
            std::mt19937 rng(seed);
            Writer writer(rng);
            LivePage page(ctx, ours);
            std::string source = "<HTML><HEAD>" + writer.Head() + "</HEAD><BODY BACKGROUND=a.gif>" + writer.Flow(3) + writer.Table(2) +
                                 "</BODY></HTML>";
            for (size_t base; (base = source.find("<BASE")) != std::string::npos;) source.replace(base, 5, "<META"); // which would give it one
            page->mWWWSystem = reinterpret_cast<cIGZWWWSystem *>(&gWeb); // 0x986d01
            page->mSource.mString = source;
            NoteString("source", source);
            Note("parsed", page->ParseHTML());
            if (!ours) {
                for (cHTMLLink *link : page->mLinks) link->mURL = nullptr; // 0x985378
            }
            links += uint32_t(page->mLinks.size());
            page->mAnchors = LiveAnchors(page->mAnchors, {page->mBody});
            NotePage(page);
            // An anchor with a HREF and no URL to go with it takes hits all the same.
            ForEachElement(page->mBody, [](cHTMLElement *element) { Note("accepts", element->AcceptsHits()); });
            cRZString base("a base");
            Note("has base", page->GetBaseURL(&base));
            NoteString("base", base.mString);
            // Shutdown (0x98713f) leaves a page alone that was never set up.
            for (cHTMLLink *link : page->mLinks) delete link;
            for (cHTMLMETA *meta : page->mMetas) delete meta;
            delete page->mBody;
            page.Destroy(rng() % 2);
        });
    }
    if (!links && ctx.failures.empty()) ctx.Fail("no LINK was read");
}

// A page without a WWW system shows its elements and asks for no image; the original calls the system that is not there
// (0x986d01), so only ours is run.
DIFF_TEST(cHTMLDocument_WithoutWeb, 0x986bed)
{
    const StandIns standIns;
    const SharedStatics statics(ctx);
    std::mt19937 rng(1);
    drawfx::Side([&] { MakeWorld(rng); },
                 [&] {
                     LivePage page(ctx, true);
                     const cRZString url("http://host/dir/page.html"), face,
                         source("<HTML><BODY BACKGROUND=a.gif><IMG SRC=b.gif><TABLE BACKGROUND=c.gif><TR><TD>x</TABLE></BODY></HTML>");
                     page.Init(nullptr, url, face, face);
                     if (!page->SetSourceAndParse(&source)) ctx.Fail("the page was not read");
                     if (page->mBody->mChildren.size() < 2) ctx.Fail("%u elements", uint32_t(page->mBody->mChildren.size()));
                     if (!page->mImages.empty() || !gRequests.empty()) ctx.Fail("an image was asked for");
                     page.Destroy(true);
                     for (const Post &post : gPosts) post.message->Release();
                     gPosts.clear();
                 });
    ++ctx.cases;
}

// What a page takes it gives back: nothing is left on the heap once it is gone.
DIFF_TEST(cHTMLDocument_LeavesNothing, 0x97e63b)
{
    const StandIns standIns;
    for (uint32_t seed = 0; seed < 600 && ctx.failures.empty(); ++seed) {
        const SharedStatics statics(ctx);
        std::mt19937 rng(seed);
        Writer writer(rng);
        const cRZString source(writer.Page(rng() % 4 ? Writer::kPage : Writer::kPlainText)), url("http://host/dir/page.html"), face;
        const std::string plain = writer.Text() + writer.Flow(1);
        const cRZString second(plain);
        std::mt19937 world(~seed);
        long long blocks = 0;
        drawfx::Side([&] { MakeWorld(world); },
                     [&] {
                         { // the shared tables, bullets and colours stay
                             LivePage first(ctx, true);
                             first.Init(&gWeb, url, face, face);
                             first->SetSourceAndParse(&source);
                             first.Destroy(true);
                         }
                         const difftest::AllocationCounter counter;
                         LivePage page(ctx, true);
                         page.Init(&gWeb, url, face, face);
                         page->SetSourceAndParse(&source);
                         while (!gRequests.empty() && rng() % 3) {
                             const Request request = gRequests.back();
                             gRequests.pop_back();
                             Answer(request, true, true, request.url);
                         }
                         page->SetSourceAndParse(&second);
                         page.Destroy(rng() % 2);
                         for (const Post &post : gPosts) post.message->Release();
                         gPosts = {};
                         gRequests = {};
                         blocks = counter.Blocks();
                     });
        ++ctx.cases;
        if (blocks > 0) ctx.Fail("seed %u: %lld blocks are left", seed, blocks);
    }
}

DIFF_TEST(cHTMLLayout_Construct, 0x97d054)
{
    InBothWorlds(ctx, "layout", 0, [&](bool ours) {
        LiveLayout layout(ctx, ours);
        NoteLayoutState(*layout.Get());
        std::mt19937 rng(1);
        for (int i = 0; i < 200; ++i) {
            const auto rect = [&] { return cGZRect{int32_t(rng() % 900) - 300, int32_t(rng() % 900) - 300, int32_t(rng() % 900), int32_t(rng() % 900)}; };
            layout->mArea = rect();
            layout->mView = rect();
            layout->mLineHeight = layout->mAscent = i;
            layout->mLeftEdges.push_back({false, i, i, i}); // which stay
            layout.Reset();
            NoteLayoutState(*layout.Get());
        }
        layout->mLeftEdges.clear();
        for (int indents = 0; indents < 2; ++indents) { // the second time there is none to take back
            if (!indents) ours ? layout->PushIndent(77) : ctx.Original<void(__thiscall *)(cHTMLLayout *, int32_t)>(0x97d48d)(layout.Get(), 77);
            ours ? layout->PopIndent() : ctx.Original<void(__thiscall *)(cHTMLLayout *)>(0x97d46f)(layout.Get());
            NoteLayoutState(*layout.Get());
        }
    });
    drawfx::Side([] {}, [&] {
        const difftest::AllocationCounter counter;
        for (int i = 0; i < 4; ++i) {
            LiveLayout layout(ctx, true);
            layout->PushIndent(i);
        }
        if (counter.Blocks() > 0) ctx.Fail("%lld blocks are left", counter.Blocks());
    });
}

namespace {

// The window's own words that 0x97a2a3 reads; what it posts goes to a slot of the fake.
void __fastcall NotePost(void *window, void *, cIGZUnknown *to, const WindowMessage *message)
{
    const auto *const face = reinterpret_cast<const uint8_t *>(message->object);
    Note("posted", {drawfx::P(to), message->id, uint32_t(face - static_cast<const uint8_t *>(window))});
    const auto *const words = reinterpret_cast<const uint32_t *>(message);
    Note("rest", {words[2], words[3]});
}

} // namespace

DIFF_TEST(cGZWinHTML_PostPageLaidOut, 0x97a2a3)
{
    const auto original = ctx.Original<void(__thiscall *)(cGZWinHTML *)>(0x97a2a3);
    const auto side = [&](bool ours) {
        return drawfx::Side([] {}, [&] {
            for (const uint32_t owner : {0u, 0x12345678u}) {
                const void *slots[173];
                std::fill(std::begin(slots), std::end(slots), nullptr);
                slots[0x2a4 / 4] = reinterpret_cast<const void *>(&NotePost);
                alignas(8) uint8_t window[0x200] = {};
                const void *const table = slots;
                std::memcpy(window, &table, sizeof(table));
                std::memcpy(window + 0x5c, &owner, sizeof(owner));
                auto *const self = reinterpret_cast<cGZWinHTML *>(window);
                ours ? self->PostPageLaidOut() : original(self);
            }
        });
    };
    const auto [a, errorsA] = side(false);
    const auto [b, errorsB] = side(true);
    drawfx::Same(ctx, a, b, "message", 0, errorsA);
}
