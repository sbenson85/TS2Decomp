// Random HTML for the tests of whole pages: mostly well formed, with tags left open, closed twice, misplaced and unknown,
// every attribute the parser looks for and values it knows and does not.
#pragma once
#include "gz_html_fixture.h" // Pick

#include <random>
#include <string>

namespace htmlfx {

class Writer {
public:
    // `hasPictures`: whether a page may name images.
    explicit Writer(std::mt19937 &rng, bool hasPictures = true) : mRandom(rng), mHasPictures(hasPictures) {}

    // How a page begins decides what the parser takes it for.
    enum Kind { kPage, kPageWithDoctype, kPlainText, kOtherDoctype };

    std::string Page(Kind kind)
    {
        std::string out;
        switch (kind) {
        case kPlainText: return Text() + Flow(2);
        case kOtherDoctype: return "<!DOCTYPE " + std::string(OneIn(2) ? "xml PUBLIC" : "ht") + "><HTML>" + Flow(2) + "</HTML>";
        case kPageWithDoctype:
            out = OneIn(2) ? "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.0//EN\">\n" : "<!doctype html> text ";
            break;
        case kPage: break;
        }
        if (OneIn(4)) out += "<!-- a comment -->\n";
        out += "<HTML>";
        if (!OneIn(4)) out += "<HEAD>" + Head() + Close("HEAD");
        if (!OneIn(5)) {
            out += "\n<BODY" + Color("BGCOLOR") + Color("LINK") + Color("ALINK") + Color("VLINK") + Color("TEXT") +
                   (OneIn(2) ? Background() : "") + Maybe(" BGPROPERTIES=FIXED") + ">";
        }
        out += Flow(OneIn(16) ? 4 : 3);
        if (!OneIn(4)) out += "</BODY>";
        if (OneIn(8)) out += "after the body<P>";
        if (!OneIn(4)) out += "</HTML>";
        if (OneIn(8)) out += "after the page<P>";
        return out;
    }

    // Whatever may stand in an element.
    std::string Flow(uint32_t depth)
    {
        std::string out;
        for (uint32_t n = mRandom() % 4 + (depth > 2); n; --n) out += One(depth);
        return out;
    }

    std::string Head()
    {
        std::string out;
        for (uint32_t n = mRandom() % 6; n; --n) {
            switch (mRandom() % 11) {
            case 0: out += "<TITLE>The title" + Close("TITLE"); break;
            case 1: out += "<BASE" + Maybe(" HREF=\"" + Address() + "\"") + ">"; break;
            case 2: out += "<STYLE>p { color: red }</STYLE>"; break;
            case 3:
            case 4: out += "<META" + Maybe(" NAME=author") + Maybe(" CONTENT=\"some text\"", 4) + Maybe(" HTTP-EQUIV=Refresh") + ">"; break;
            case 5:
            case 6: out += "<LINK" + Maybe(" HREF=\"" + Address() + "\"", 4) + Maybe(" REV=made") + Maybe(" TITLE=\"it's\"") + ">"; break;
            case 7: out += "<ISINDEX>"; break;
            case 8: out += "<OBJECT data=x>an object</OBJECT>"; break;
            case 9: out += "<SCRIPT>if (a < b) c();</SCRIPT>"; break;
            default: out += "\n text in between "; break;
            }
        }
        return out;
    }

    std::string Table(uint32_t depth)
    {
        std::string out = "<TABLE" + Number("BORDER") + Number("WIDTH") + Number("CELLPADDING") + Number("CELLSPACING") + Color("BGCOLOR") +
                          Color("BORDERCOLORLIGHT") + Color("BORDERCOLORDARK") + (OneIn(5) ? Background() : "") + ">";
        if (OneIn(6)) out += "<CAPTION>The caption</CAPTION>";
        if (OneIn(5)) out += OneIn(2) ? "<COL><COL WIDTH=3>" : OneIn(6) ? "<COLGROUP><COL></COLGROUP>" : "<COLGROUP><COL><COL>";
        if (OneIn(5)) out += "<THEAD>" + Rows(depth) + Close("THEAD");
        if (OneIn(5)) out += "<TFOOT>" + Rows(depth) + Close("TFOOT");
        if (OneIn(3)) out += "<TBODY>" + Rows(depth) + Close("TBODY");
        return out + Rows(depth) + Close("TABLE");
    }

    std::string Address()
    {
        static const char *const kAddresses[] = {"a.html", "/dir/b.html", "../seen.html", "http://other/seen", "#one", "",
                                                 "http://other/x?y=z", "mailto:a@b", "dir/", "//host/c"};
        return Pick(mRandom, kAddresses);
    }
    // The names say what the web does with them (gz_html_document_fx.h).
    std::string Picture()
    {
        static const char *const kPictures[] = {"a.gif", "b.jpg", "c.png", "now.gif", "now-broken.gif", "never.gif", "broken.gif",
                                                "/img/a.gif", "http://other/d.gif"};
        return Pick(mRandom, kPictures);
    }
    std::string Text()
    {
        static const char *const kTexts[] = {"word", "words of text ", " ", "\n", "&amp; &lt;b&gt;", "averyveryverylongwordthatdoesnotfit",
                                             "caf\xc3\xa9 ", "a <!-- comment --> b", "Some more words, enough of them to fill a line or two. "};
        return Pick(mRandom, kTexts);
    }

private:
    bool OneIn(uint32_t n) { return mRandom() % n == 0; }
    // `text`, `often` times out of one more.
    std::string Maybe(const std::string &text, uint32_t often = 1) { return OneIn(often + 1) ? "" : text; }
    std::string Close(const std::string &name)
    {
        const std::string tag = "</" + name + ">";
        return OneIn(14) ? "" : OneIn(40) ? tag + tag : tag;
    }
    std::string Color(const char *name)
    {
        static const char *const kColors[] = {"red", "#102030", "\"Blue\"", "ffeedd", "bogus", "\"\"", "#12", "white"};
        return OneIn(3) ? " " + std::string(name) + "=" + Pick(mRandom, kColors) : "";
    }
    std::string Number(const char *name)
    {
        static const char *const kNumbers[] = {"0", "1", "2", "5", "20", "50", "100", "400", "50%", "100%", "250%", "x", "-3", "0x10"};
        return Maybe(" " + std::string(name) + "=" + Pick(mRandom, kNumbers));
    }
    std::string Background() { return mHasPictures ? " BACKGROUND=" + Picture() : ""; }
    std::string Alignment()
    {
        static const char *const kAlignments[] = {"left", "CENTER", "right", "middle", "Top", "bottom", "baseline", "justify"};
        return Maybe(" ALIGN=" + std::string(Pick(mRandom, kAlignments)));
    }
    std::string SpanStyle()
    {
        static const char *const kStyles[] = {"color: #ff8040", "COLOR:rgb(1,2,3)", "color: rgb(300, 2,-1)", "color:red", "text-decoration: none",
                                              "text-decoration:underline", "text-decoration : Line-Through", "text-decoration:blink",
                                              "font-family: Arial", "font-family:other", "font-family:none", "font-family", "text-decoration", "font-size: 12px", "font-size:9pt", "margin: 0", "nothing", ""};
        std::string out = " STYLE=\"";
        for (uint32_t n = mRandom() % 4; n; --n) out += std::string(Pick(mRandom, kStyles)) + (OneIn(6) ? "" : ";");
        return out + "\"";
    }
    std::string FontSize()
    {
        static const char *const kSizes[] = {"0", "1", "4", "6", "7", "12", "+1", "+3", "+9", "-1", "-3", "-9", "x", "+", "-"};
        return Pick(mRandom, kSizes);
    }
    std::string Wrapped(const std::string &name, uint32_t depth, const std::string &attributes = "")
    {
        return "<" + name + attributes + ">" + Flow(depth - 1) + Close(name);
    }
    std::string Rows(uint32_t depth)
    {
        static const char *const kVertical[] = {"top", "MIDDLE", "bottom", "Baseline", "other"};
        std::string out;
        for (uint32_t n = mRandom() % 4; n; --n) {
            out += "<TR" + Color("BGCOLOR") + (OneIn(8) ? Background() : "") + ">\n";
            for (uint32_t k = mRandom() % 4; k; --k) {
                std::string attributes = OneIn(3) ? " VALIGN=" + std::string(Pick(mRandom, kVertical)) : "";
                if (OneIn(2)) attributes += Number("WIDTH");
                attributes += Color("BGCOLOR");
                if (OneIn(8)) attributes += Background();
                if (OneIn(6)) attributes += " NOWRAP";
                attributes += Alignment();
                out += Wrapped(OneIn(8) ? "TH" : "TD", depth, attributes);
            }
            if (!OneIn(3)) out += "</TR>";
        }
        return out;
    }
    std::string Items(uint32_t depth)
    {
        std::string out;
        for (uint32_t n = mRandom() % 4; n; --n) out += OneIn(6) ? One(depth) : "<LI>" + Flow(depth - 1) + Maybe("</LI>");
        return out;
    }
    std::string Definitions(uint32_t depth)
    {
        std::string out = "<DL>";
        for (uint32_t n = mRandom() % 4; n; --n) out += OneIn(5) ? One(depth - 1) : Wrapped(OneIn(2) ? "DT" : "DD", depth);
        return out + Close("DL");
    }
    std::string Image()
    {
        std::string out = "<IMG" + (mHasPictures ? Maybe(" SRC=" + Picture(), 6) : "");
        if (OneIn(3)) out += " ALT=\"a picture\"";
        if (OneIn(3)) out += Number("WIDTH");
        if (OneIn(3)) out += Number("HEIGHT");
        out += Alignment();
        if (OneIn(4)) out += Number("HSPACE");
        if (OneIn(4)) out += Number("VSPACE");
        return out + ">";
    }
    std::string Map()
    {
        static const char *const kShapes[] = {"default", "RECT", "Circle", "poly", "star"};
        std::string out = "<MAP" + Maybe(" NAME=map") + ">";
        if (OneIn(3)) return out + "<P>in a map</P>" + Close("MAP");
        for (uint32_t n = mRandom() % 3; n; --n) out += "<AREA" + Maybe(" SHAPE=" + std::string(Pick(mRandom, kShapes)), 4) + ">";
        return out + Close("MAP");
    }
    std::string Form(uint32_t depth)
    {
        std::string out = "<FORM>" + Flow(depth - 1) + "<INPUT NAME=a>";
        if (OneIn(3)) out += "<FORM>inner</FORM>";
        out += "<SELECT>";
        for (uint32_t n = mRandom() % 4; n; --n) {
            out += OneIn(6) ? "<OPTGROUP>x</OPTGROUP>" : OneIn(6) ? "<OPTION>" : "<OPTION>choice" + Maybe("</OPTION>");
        }
        return out + Close("SELECT") + Close("FORM");
    }
    std::string PassedOver()
    {
        static const char *const kPassedOver[] = {"ADDRESS", "BDO", "BUTTON", "CAPTION", "DIR", "FIELDSET", "LABEL", "MENU", "NOSCRIPT", "OBJECT",
                                                  "OPTGROUP", "Q", "SUB", "SUP", "TEXTAREA", "SCRIPT"};
        const std::string name = Pick(mRandom, kPassedOver);
        return "<" + name + "> passed over <B>all</B>" + Close(OneIn(8) ? "Q" : name);
    }
    std::string Stray()
    {
        static const char *const kStray[] = {"</P>", "</LI>", "</TD>", "</A>", "<LI>", "<TR>", "<TD>", "<DT>", "<OPTION>", "<NOBR>", "<unknown>",
                                             "</HEAD>", "<AREA>", "<FRAME>", "</B>", "</DIV>", "<", "<!-- -->"};
        return Pick(mRandom, kStray);
    }
    std::string One(uint32_t depth)
    {
        static const char *const kStyles[] = {"TT", "I", "B", "STRIKE", "BIG", "SMALL", "U"};
        static const char *const kPhrases[] = {"EM", "STRONG", "DFN", "CODE", "SAMP", "KBD", "VAR", "CITE", "ABBR", "ACRONYM"};
        static const char *const kNames[] = {"one", "two", "Three"};
        if (depth == 0 || OneIn(4)) return Text();
        switch (mRandom() % 30) {
        case 0: return Wrapped("H" + std::to_string(1 + mRandom() % 6), depth);
        case 1:
        case 2: return Wrapped("P", depth);
        case 3: return Wrapped(Pick(mRandom, kStyles), depth);
        case 4: {
            std::string attributes = Maybe(" SIZE=" + FontSize());
            attributes += Color("COLOR");
            static const char *const kFaces[] = {"\"none,Arial\"", "other", "none", "\"\""};
            if (OneIn(3)) attributes += " FACE=" + std::string(Pick(mRandom, kFaces));
            return Wrapped("FONT", depth, attributes);
        }
        case 5: return Wrapped(Pick(mRandom, kPhrases), depth);
        case 6:
        case 7: {
            std::string attributes = Maybe(" HREF=\"" + Address() + "\"", 2);
            if (OneIn(2)) attributes += " NAME=" + std::string(Pick(mRandom, kNames));
            return Wrapped("A", depth, attributes);
        }
        case 8:
        case 9: return Image();
        case 10: return "<BR>";
        case 11: {
            std::string out = "<HR" + Alignment();
            out += Number("SIZE");
            return out + Number("WIDTH") + ">";
        }
        case 12:
        case 13: return "<UL>" + Items(depth) + Close("UL");
        case 14: return "<OL>" + Items(depth) + Close("OL");
        case 15: return Definitions(depth);
        case 16:
        case 17:
        case 18: return Table(depth);
        case 19: return Wrapped("DIV", depth, Alignment());
        case 20: return Wrapped("CENTER", depth);
        case 21: return Wrapped("BLOCKQUOTE", depth);
        case 22: return Wrapped("PRE", depth);
        case 23: return Wrapped("SPAN", depth, Maybe(SpanStyle(), 4));
        case 24: return Wrapped("BLINK", depth);
        case 25: return Map();
        case 26: return Form(depth);
        case 27:
        case 28: return PassedOver();
        default: return Stray();
        }
    }

    std::mt19937 &mRandom;
    const bool mHasPictures;
};

} // namespace htmlfx
