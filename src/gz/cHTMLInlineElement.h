#pragma once
// An element that stands in a line of text: cHTMLIMG, cHTMLTextSegment and the line break (RTTI names; RVAs 1.18.0.187).
#include "gz/HTMLText.h"

#include <cstdint>

class cHTMLLayout;

class cHTMLInlineElement {
public:
    // What is left of an element that waits for its place.
    enum class Rest : uint32_t { kNothing = 0, kLineBreak = 1, kContent = 2 };

    virtual htmltext::HorizontalAlignment GetAlignment() = 0; // slot 0: the line's
    // Slot 1: the height of the line it needs, and how much of it is above the base line.
    virtual void GetMetrics(int32_t *ascent, int32_t *height) = 0;
    // Slot 2: the width of as much of what is left as fits in `available`, 0 when nothing does; with `force` something
    // always does. True when the line ends with it.
    virtual bool MeasurePart(int32_t available, int32_t *width, bool force) = 0;
    // Slot 3: puts the part measured last into the layout's line. True when nothing is left.
    virtual bool Place(cHTMLLayout *layout) = 0;
    virtual Rest GetRest() = 0; // slot 4
};
