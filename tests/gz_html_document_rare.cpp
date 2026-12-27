// The pages of gz_html_document_page.cpp that random numbers seldom make, by the seed that makes them: each was found by
// looking for a page on which a wrong version of the layout differs. What is compared is said there.
#include "gz_html_session.h"

using namespace htmlfx;

// Tables that need all eight passes (0x98ae70), or whose columns cannot stretch while their content does not fit (0x98ae63).
DIFF_TEST(cHTMLDocument_RareTables, 0x98aa7b)
{
    const StandIns standIns;
    Seen seen;
    for (const uint32_t seed : {109u, 134u, 332u, 337u}) {
        InBothWorlds(ctx, "rare tables", seed, [&](bool ours) { Session(ctx, ours, seed, seen).RunTables(); });
    }
}

// Pages where the first pass of a table's layout (0x98b03e), which later ones do over, leaves something behind: where a cell
// with a WIDTH starts, how high the rows were (1550, 10367). In 3444 a page of HTML, another one and a plain text follow each
// other: the anchors of the first, whose body still lives, stay in the list (0x9869d2).
DIFF_TEST(cHTMLDocument_RarePages, 0x98b03e)
{
    const StandIns standIns;
    Seen seen;
    for (const uint32_t seed : {1550u, 2059u, 2064u, 2512u, 3444u, 10367u}) {
        InBothWorlds(ctx, "rare page", seed, [&](bool ours) { Session(ctx, ours, seed, seen).Run(); });
    }
}

// The background of a table (0x92c990), which the pages' tests have a stand-in for: images that are one pixel wide or high,
// but not both, are repeated like any other.
DIFF_TEST(cHTMLDocument_ThinBackground, 0x92c990)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        InBothWorlds(ctx, "thin background", seed, [&](bool ours) {
            std::mt19937 rng(seed);
            const int32_t width = seed % 3 == 0 ? 1 : Within(rng, 2, 9), height = seed % 3 == 1 ? 1 : Within(rng, 2, 9);
            const cGZRect image{0, 0, width, height};
            const cGZRect cell{Within(rng, 0, 20), Within(rng, 0, 20), Within(rng, 21, 60), Within(rng, 21, 60)};
            auto *const to = reinterpret_cast<cIGZBuffer *>(&gScreen), *const from = reinterpret_cast<cIGZBuffer *>(&gPictures[0]);
            const bool isDone = ours ? TileBlit(to, from, &image, &cell, 0, 0, nullptr)
                                     : ctx.Original<bool(__cdecl *)(cIGZBuffer *, cIGZBuffer *, const cGZRect *, const cGZRect *, int32_t,
                                                                    int32_t, const cGZRect *)>(0x92c990)(to, from, &image, &cell, 0, 0, nullptr);
            Note("done", isDone);
        });
    }
}

// What takes a page made for it: a list of more than nine items, fixed text where a FONT has named a face, one image for two
// elements of which only the first changes the layout (0x986bed), and that image again in a page that comes when the one
// before is laid out.
DIFF_TEST(cHTMLDocument_RareTags, 0x986bed)
{
    const StandIns standIns;
    std::string items;
    for (int i = 0; i < 12; ++i) items += "<LI>an item";
    const std::string pages[] = {
        "<IMG SRC=a.gif><TABLE BACKGROUND=a.gif><TR><TD>x</TABLE>",
        "<IMG SRC=a.gif>",
        "<OL>" + items + "</OL>",
        "<FONT FACE=other>text <TT>fixed</TT> text <VAR>fixed</VAR></FONT>",
    };
    for (uint32_t seed = 0; seed < 20; ++seed) {
        InBothWorlds(ctx, "rare tags", seed, [&](bool ours) {
            LivePage page(ctx, ours);
            const cRZString url("http://host/dir/page.html"), face;
            page.Init(&gWeb, url, face, face);
            std::vector<cHTMLBODY *> bodies;
            for (const std::string &body : pages) {
                const cRZString source("<HTML><BODY>" + body + "</BODY></HTML>");
                page->mTokenPushedBack = false; // else the next page is taken for a plain text (0x985c47)
                Note("parsed", page->SetSourceAndParse(&source));
                bodies.push_back(page->mBody);
                NotePage(page);
                while (!gRequests.empty()) {
                    const Request request = gRequests.back();
                    gRequests.pop_back();
                    Answer(request, true, true, request.url);
                }
                NotePage(page);
                page->SetLaidOut(true);
            }
            bodies.pop_back(); // the page's own
            for (cHTMLBODY *body : bodies) delete body;
            page.Destroy(true);
            for (const Post &post : gPosts) post.message->Release();
            gPosts.clear();
        });
    }
}
