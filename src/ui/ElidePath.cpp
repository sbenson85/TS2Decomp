// ElidePath (src/ui/ElidePath.h).
#include "ui/ElidePath.h"

#include "game/vtable.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB
#include "rz/cRZString.h"
#include "ui/cTSWinListBox.h"

#include <vector>

namespace ui_text {

namespace {

// What is kept of a path: its first `leftEnd` characters and those from `rightStart` on.
class PathCut {
public:
    PathCut(cIGZFont *font, const cRZString &path) : mFont(font), mPath(path) {}

    void KeepLeft(uint32_t end)
    {
        mLeftEnd = end;
        mLeftWidth = Width(0, end);
    }
    void KeepRight(uint32_t start)
    {
        mRightStart = start;
        mRightWidth = Width(start, mPath.Strlen());
    }
    uint32_t LeftEnd() const { return mLeftEnd; }
    uint32_t RightStart() const { return mRightStart; }
    int32_t KeptWidth() const { return mLeftWidth + mRightWidth; }

private:
    int32_t Width(uint32_t begin, uint32_t end) const
    {
        return static_cast<int32_t>(mFont->GetWidth(mPath.ToChar() + begin, end - begin));
    }

    cIGZFont *mFont;
    const cRZString &mPath;
    uint32_t mLeftEnd = 0;
    uint32_t mRightStart = 0;
    int32_t mLeftWidth = 0;
    int32_t mRightWidth = 0;
};

} // namespace

// ORIGINAL-BUG: as ElideText (0x74190e), 0x742c1c allows for a missing control manager only when it picks the ellipsis.
void __cdecl ElidePath(cIGZString *path, uint32_t fontId, int32_t maxWidth)
{
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    auto *const font = As<cIGZFont>(controls->GetFont(fontId));
    cRZString text(*path);
    if (!font || maxWidth <= 0) return;
    if (static_cast<int32_t>(font->GetWidth(text.ToChar(), text.Strlen())) <= maxWidth) return;

    const auto *const ellipsis = As<cIGZString>(controls->GetUnidentified8C(cTSWinListBox::kEllipsisStringId));
    const int32_t room = maxWidth - static_cast<int32_t>(font->GetWidth(ellipsis->ToChar(), ellipsis->Strlen()));

    std::vector<uint32_t> separators;
    for (uint32_t i = 0; i < text.Strlen(); ++i) {
        if (text.ToChar()[i] == '/' || text.ToChar()[i] == '\\') separators.push_back(i);
    }

    PathCut cut(font, text);
    if (separators.size() >= 2) {
        // The middle directory goes first, then the ones to its left and right in turn.
        const size_t last = separators.size() - 1;
        size_t left = last / 2;
        size_t right = left + 1;
        cut.KeepLeft(separators[left] + 1);
        cut.KeepRight(separators[right]);
        for (bool goLeft = true; cut.KeptWidth() > room && left > 0 && right < last; goLeft = !goLeft) {
            if (goLeft)
                cut.KeepLeft(separators[--left] + 1);
            else
                cut.KeepRight(separators[++right]);
        }
    } else {
        // DEVIATION(uninitialized): 0x742e93 uses the two ends' widths before anything is stored in them.
        cut.KeepLeft(text.Strlen() / 2);
        cut.KeepRight(text.Strlen() / 2);
    }
    while (cut.KeptWidth() > room && cut.LeftEnd() > 0) cut.KeepLeft(cut.LeftEnd() - 1);
    while (cut.KeptWidth() > room && cut.RightStart() < text.Strlen()) cut.KeepRight(cut.RightStart() + 1);

    text.Erase(cut.LeftEnd(), cut.RightStart() - cut.LeftEnd());
    text.Insert(cut.LeftEnd(), *ellipsis);
    path->Copy(text);
}

} // namespace ui_text
