// The parser of an HTML page (cHTMLDocument): TABLE and what is in it.
#include "gz/cHTMLDocument.h"

#include "gz/HTMLTableElements.h"
#include "gz/HTMLText.h"
#include "rz/StringKeyParser.h"

using htmltags::TagId;
using htmltext::HorizontalAlignment;

template <class TableElement> void cHTMLDocument::ParseBackground(TableElement *element)
{
    cRZString text;
    if (!TakeAttribute("BACKGROUND", &text, true) || !mBaseURL) return;
    const cRZString url = Complete(text);
    element->SetBackgroundURL(url);
    RequestImage(element, &url);
}

bool cHTMLDocument::ParseTable(cHTMLContainerElement *parent)
{
    auto *const table = new cHTMLTABLE;
    cRZString text;
    if (TakeAttribute("BORDER", &text, true)) table->SetBorder(text);
    if (TakeAttribute("WIDTH", &text, true)) table->SetWidth(text);
    if (TakeAttribute("BGCOLOR", &text, true)) table->SetColor(text, &table->mBackgroundColor, &table->mHasBackgroundColor);
    if (TakeAttribute("BORDERCOLORLIGHT", &text, true)) {
        table->SetColor(text, &table->mLightBorderColor, &table->mHasLightBorderColor);
    }
    if (TakeAttribute("BORDERCOLORDARK", &text, true)) {
        table->SetColor(text, &table->mDarkBorderColor, &table->mHasDarkBorderColor);
    }
    ParseBackground(table);
    if (TakeAttribute("CELLPADDING", &text, true)) htmltext::ParseLength(text, &table->mCellPadding);
    if (!TakeAttribute("CELLSPACING", &text, true)) text.mString = "2";
    htmltext::ParseLength(text, &table->mCellSpacing);

    NextToken(true);
    if (mTag.id == htmltags::kCaption) {
        SkipCaption(table);
        NextToken(true);
    }
    for (; mTag.id == htmltags::kCol || mTag.id == htmltags::kColGroup; NextToken(true)) {
        // ORIGINAL-BUG: a </COLGROUP> is taken for the end of the table's rows, as nothing below knows it (0x98639b): a table
        // that has one is empty.
        if (mTag.id == htmltags::kColGroup) ParseColumnGroup(table);
    }
    if (mTag.id == htmltags::kTHead) {
        ParseTableHead(table);
        NextToken(true);
    }
    if (mTag.id == htmltags::kTFoot) {
        ParseTableFoot(table);
        NextToken(true);
    }
    for (; mTag.id == htmltags::kTBody || mTag.id == htmltags::kTR; NextToken(true)) ParseTableBody(table);

    if (!ReachEnd(htmltags::kTableEnd)) {
        Discard(table);
        return false;
    }
    parent->AddChild(table);
    return true;
}

bool cHTMLDocument::ParseColumnGroup(cHTMLTABLE *)
{
    do {
        NextToken(true);
    } while (mTag.id == htmltags::kCol);
    mTokenPushedBack = true;
    return true;
}

void cHTMLDocument::ParseTableRows(cHTMLTABLE *table, TagId end)
{
    for (; mTag.id == htmltags::kTR; NextToken(true)) ParseTableRow(table);
    LeaveUnless(end);
}

bool cHTMLDocument::ParseTableHead(cHTMLTABLE *table)
{
    NextToken(true);
    ParseTableRows(table, htmltags::kTHeadEnd);
    return true;
}

bool cHTMLDocument::ParseTableFoot(cHTMLTABLE *table)
{
    NextToken(true);
    ParseTableRows(table, htmltags::kTFootEnd);
    return true;
}

bool cHTMLDocument::ParseTableBody(cHTMLTABLE *table)
{
    if (mTag.id == htmltags::kTBody) NextToken(true); // else its first row
    ParseTableRows(table, htmltags::kTBodyEnd);
    return true;
}

bool cHTMLDocument::ParseTableRow(cHTMLTABLE *table)
{
    auto *const row = new cHTMLTR;
    row->mTable = table;
    if (table->mHasBackgroundColor) row->SetNativeBackgroundColor(table->mBackgroundColor);
    cRZString text;
    if (TakeAttribute("BGCOLOR", &text, true)) row->SetBackgroundColor(text);
    ParseBackground(row);

    for (;;) {
        NextToken(true);
        if (mTag.id == htmltags::kTH) {
            ParseTableHeading(row);
        } else if (mTag.id == htmltags::kTD) {
            ParseTableCell(row);
        } else {
            break;
        }
    }
    LeaveUnless(htmltags::kTREnd);
    if (!AddUnlessEmpty(row, table)) return false;
    table->mRows.push_back(row);
    return true;
}

bool cHTMLDocument::ParseTableHeading(cHTMLTR *row)
{
    auto *const heading = new cHTMLTH;
    row->AddChild(heading);
    ParseFlowContent(heading);
    LeaveUnless(htmltags::kTHEnd);
    return true;
}

bool cHTMLDocument::ParseTableCell(cHTMLTR *row)
{
    auto *const cell = new cHTMLTD;
    cell->mRow = row;
    uint32_t rowColor;
    if (row->GetBackgroundColor(&rowColor)) cell->SetNativeBackgroundColor(rowColor);
    row->AddChild(cell);
    row->mCells.push_back(cell);

    cRZString text;
    if (TakeAttribute("VALIGN", &text, true)) {
        rzstring::UpperCase(text);
        if (text.mString == "TOP") {
            cell->mVerticalAlignment = cHTMLTD::VerticalAlignment::kTop;
        } else if (text.mString == "MIDDLE") {
            cell->mVerticalAlignment = cHTMLTD::VerticalAlignment::kMiddle;
        } else if (text.mString == "BOTTOM") {
            cell->mVerticalAlignment = cHTMLTD::VerticalAlignment::kBottom;
        } else if (text.mString == "BASELINE") {
            cell->mVerticalAlignment = cHTMLTD::VerticalAlignment::kBaseline;
        }
    }
    if (TakeAttribute("WIDTH", &text, true)) htmltext::ParseLength(text, &cell->mWidth);
    if (TakeAttribute("BGCOLOR", &text, true)) cell->SetBackgroundColor(text);
    ParseBackground(cell);
    if (TakeAttribute("NOWRAP", &text, true)) cell->SetNoWrap(text);
    HorizontalAlignment alignment = HorizontalAlignment::kLeft;
    if (TakeAttribute("ALIGN", &text, true)) alignment = htmltext::ParseHorizontalAlignment(text);

    PushAlignment(alignment);
    ParseFlowContent(cell);
    LeaveUnless(htmltags::kTDEnd);
    PopAlignment();
    return true;
}
