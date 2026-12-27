// The text editor (cGZWinTextEdit): its text, the insertion point, wrapped lines, limits, typing, undo and redo.
#include "runtime.h"

#include "ui/cGZWinTextEdit.h"

#include <cstring>

namespace golden {

using namespace ui;

namespace {

constexpr uint32_t kTypable =
    cGZWinTextEdit::kStyleEditable | cGZWinTextEdit::kStyleUndo | cGZWinTextEdit::kStyleSelectable;

// `width` characters of 8 pixels between the gutters of 5, `lines` lines of 12 pixels.
struct Editor {
    Recorder *panel = Add(Root(), new Recorder, 900, {0, 0, 600, 600});
    cGZWinTextEdit *window;
    cIGZWinTextEdit *edit;

    Editor(uint32_t style, int32_t width, int32_t lines)
        : window(Add(*panel, new cGZWinTextEdit(style), 5, {0, 0, width * 8 + 10, lines * 12})), edit(window)
    {
    }
    void Set(const char *text) { edit->SetTextRaw(text, static_cast<uint32_t>(std::strlen(text)), false); }
    std::string Get() const
    {
        cRZString text;
        edit->GetText(text);
        return Text(text);
    }
    uint32_t Insert(const char *text, uint32_t at)
    {
        return edit->InsertText(text, static_cast<uint32_t>(std::strlen(text)), at);
    }
    void Type(const char *text)
    {
        for (; *text; ++text) static_cast<cGZWin *>(window)->OnKeyChar(static_cast<uint8_t>(*text));
    }
    uint32_t Index() const
    {
        uint32_t index = 0;
        edit->GetInsertIndex(&index);
        return index;
    }
    std::string LineAndColumn() const
    {
        int32_t line = 0, column = 0;
        edit->GetInsertPos(&line, &column);
        return std::to_string(line) + ":" + std::to_string(column);
    }
    std::string Selection() const
    {
        uint32_t start = 0, end = 0;
        edit->GetSelection(&start, &end);
        return std::to_string(start) + "-" + std::to_string(end);
    }
};

void InsertingAndDeleting(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.Set("hello world");
    t.Equal("text", editor.Get(), "hello world");
    t.Equal("the insertion point is at the start", editor.Index(), 0u);
    t.Equal("inserted", editor.Insert("big ", 6), 4u);
    t.Equal("in the middle", editor.Get(), "hello big world");
    editor.Insert("!", 1000);
    t.Equal("past the end is at the end", editor.Get(), "hello big world!");

    cRZString deleted;
    t.Equal("deleted", editor.edit->DeleteRange(5, 4, &deleted), 4u);
    t.Equal("what was", Text(deleted), " big");
    t.Equal("without it", editor.Get(), "hello world!");
    t.Equal("the insertion point is there", editor.Index(), 5u);
    t.Equal("more than there is", editor.edit->DeleteRange(10, 50, nullptr), 2u);
    t.Equal("cut", editor.Get(), "hello worl");
    t.Equal("past the end: nothing", editor.edit->DeleteRange(10, 1, nullptr), 0u);
    editor.edit->DeleteCharAt(0, false, &deleted);
    t.Equal("the first one", Text(deleted), "h");
    t.Equal("without the first", editor.Get(), "ello worl");
    t.Equal("length", editor.edit->GetTextLength(), 9u);
}

void FindingText(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.Set("one two one two");
    t.Equal("from the start", editor.edit->FindText("two", 3, 0, true), 4u);
    t.Equal("from there on", editor.edit->FindText("two", 3, 5, true), 12u);
    t.Equal("backward", editor.edit->FindText("one", 3, 7, false), 0u);
    t.Equal("not in it", editor.edit->FindText("six", 3, 0, true), 0xffffffffu);
}

void MovingTheInsertionPoint(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.Set("one two  three");
    editor.edit->MoveInsertByWords(1);
    t.Equal("the second word", editor.Index(), 4u);
    editor.edit->MoveInsertByWords(1);
    t.Equal("the third", editor.Index(), 9u);
    editor.edit->MoveInsertByWords(1);
    t.Equal("the end", editor.Index(), 14u);
    editor.edit->MoveInsertByWords(-2);
    t.Equal("two words back", editor.Index(), 4u);
    editor.edit->MoveInsertByChars(3);
    t.Equal("three characters on", editor.Index(), 7u);
    editor.edit->MoveInsertByChars(-100);
    t.Equal("not before the start", editor.Index(), 0u);
    editor.edit->SetInsertIndex(99);
    t.Equal("not past the end", editor.Index(), 14u);

    editor.edit->SetSelection(4, 7);
    t.Equal("selected", editor.Selection(), "4-7");
    t.Equal("the insertion point is its end", editor.Index(), 7u);
    editor.edit->SetSelection(10, 200);
    t.Equal("not past the end either", editor.Selection(), "10-14");
}

void LinesOfText(Test &t)
{
    // Ten characters to a line; the font breaks lines at the last character that fits.
    Editor editor(kTypable | cGZWinTextEdit::kStyleWordWrap, 10, 4);
    editor.Set("0123456789abcdefghijKLM");
    t.Equal("lines", editor.edit->GetLineCount(), 3u);
    editor.edit->SetInsertIndex(12);
    t.Equal("12 is on the second", editor.LineAndColumn(), "1:2");
    uint32_t index = 0;
    t.True("a place in the text", editor.edit->LineColToIndex(2, 1, &index));
    t.Equal("is", index, 21u);
    t.Equal("a place that is not", editor.edit->LineColToIndex(2, 50, &index), false);
    t.Equal("is the end", index, 23u);
    int32_t x = 0, y = 0;
    editor.edit->LineColToPoint(1, 2, &x, &y);
    t.Equal("its x", x, 5 + 16);
    t.Equal("its y", y, 12);
    uint32_t line = 0, column = 0;
    editor.edit->PointToLineCol(&line, &column, 5 + 16 + 1, 13);
    t.Equal("and back: line", line, 1u);
    t.Equal("and back: column", column, 2u);

    Editor plain(kTypable, 40, 4);
    plain.Set("ab\ncde\n");
    t.Equal("the lines of the text", plain.edit->GetLineCount(), 3u);
    t.Equal("the second's length", plain.edit->GetLineLength(1), 4u);
    plain.edit->SetInsertPos(1, 2);
    t.Equal("second line, second column", plain.Index(), 5u);
}

void LimitsAndSingleLines(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.edit->SetMaxGlyphs(8);
    editor.Set("0123456789");
    t.Equal("cut to 8 characters", editor.Get(), "01234567");
    t.Equal("no room", editor.Insert("x", 0), 0u);
    editor.edit->DeleteRange(0, 3, nullptr);
    t.Equal("room for 3 of 5", editor.Insert("abcde", 0), 3u);
    t.Equal("full again", editor.Get(), "abc34567");

    // The limit in bytes is kept but cuts nothing, as in the original (ClampBytesToLimit in cGZWinTextEdit.size.cpp).
    Editor bytes(kTypable, 40, 4);
    bytes.edit->SetMaxText(8);
    bytes.Set("0123456789");
    t.Equal("the limit in bytes", bytes.edit->GetMaxText(), 8);
    t.Equal("does not cut", bytes.Get(), "0123456789");

    Editor single(kTypable | cGZWinTextEdit::kStyleSingleLine, 40, 1);
    single.Set("one\ntwo\tthree");
    t.Equal("no line breaks or tabs", single.Get(), "onetwothree");
    t.Equal("one line", single.edit->GetLineCount(), 1u);
    single.edit->SetFlags(cGZWinTextEdit::kStylePassword | cGZWinTextEdit::kStyleWordWrap);
    t.True("a password is a single line", single.edit->IsEditFlagSet(cGZWinTextEdit::kStyleSingleLine));
    t.Equal("and does not wrap", single.edit->IsEditFlagSet(cGZWinTextEdit::kStyleWordWrap), false);
}

void Typing(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.Type("cat");
    t.Equal("typed", editor.Get(), "cat");
    t.Equal("the insertion point follows", editor.Index(), 3u);
    editor.edit->SetInsertIndex(0);
    editor.Type("s");
    t.Equal("at the start", editor.Get(), "scat");
    editor.edit->SetSelection(1, 3);
    editor.Type("i");
    t.Equal("over the selection", editor.Get(), "sit");
    t.Equal("nothing selected", editor.Selection(), "2-2");
    editor.edit->SetInsertIndex(0);
    editor.edit->SetInsertMode(false);
    editor.Type("h");
    t.Equal("overwritten", editor.Get(), "hit");
    editor.edit->SetInsertMode(true);
    editor.edit->ClearFlagBits(cGZWinTextEdit::kStyleEditable);
    editor.Type("x");
    t.Equal("read only", editor.Get(), "hit");
}

void UndoAndRedo(Test &t)
{
    Editor editor(kTypable, 40, 4);
    editor.Set("base");
    t.Equal("nothing to undo", editor.edit->Undo(), false);
    editor.edit->SetSelection(4, 4);
    editor.Type("xy");
    editor.edit->SetSelection(0, 4);
    editor.Type("B");
    t.Equal("typed", editor.Get(), "Bxy");
    t.True("undo", editor.edit->Undo());
    t.Equal("the text that was replaced is back", editor.Get(), "basexy");
    editor.edit->Undo();
    t.Equal("without the y", editor.Get(), "basex");
    editor.edit->Undo();
    t.Equal("without the x", editor.Get(), "base");
    t.Equal("no more", editor.edit->Undo(), false);
    editor.edit->Redo();
    editor.edit->Redo();
    t.Equal("x and y again", editor.Get(), "basexy");
    editor.edit->Redo();
    t.Equal("and the B", editor.Get(), "Bxy");
    t.Equal("no more to redo", editor.edit->Redo(), false);
    editor.edit->Undo();
    editor.Type("!");
    t.Equal("typing forgets what was undone", editor.edit->Redo(), false);
}

void ScrollingText(Test &t)
{
    Editor editor(kTypable | cGZWinTextEdit::kStyleVScroll, 40, 3);
    editor.Set("1\n2\n3");
    t.Equal("three lines fit", editor.edit->IsVScrollbarVisible(), false);
    editor.Set("1\n2\n3\n4\n5\n6\n7");
    t.True("seven do not", editor.edit->IsVScrollbarVisible());
    t.True("a page down", editor.edit->PageDown());
    t.Equal("the first line seen", editor.window->mTopLine, 3);
    editor.edit->ScrollToBottom();
    t.Equal("the last three", editor.window->mTopLine, 4);
    t.Equal("no further", editor.edit->ScrollToBottom(), false);
    editor.edit->ScrollUp();
    t.Equal("a line up", editor.window->mTopLine, 3);
    editor.edit->ScrollToTop();
    t.Equal("the first", editor.window->mTopLine, 0);
}

} // namespace

Area TextEditTests()
{
    return {"text editor",
            {{"inserting and deleting", InsertingAndDeleting},
             {"finding text", FindingText},
             {"moving the insertion point", MovingTheInsertionPoint},
             {"lines", LinesOfText},
             {"limits and single lines", LimitsAndSingleLines},
             {"typing", Typing},
             {"undo and redo", UndoAndRedo},
             {"scrolling", ScrollingText}}};
}

} // namespace golden
