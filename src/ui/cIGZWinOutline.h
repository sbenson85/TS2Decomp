#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZWin;
struct cGZRect;

// The outline window class's face (GZWinOutline, iid 0xe303e5ae, cGZWinOutline's vtable 0xe58760, 19 slots).
class cIGZWinOutline : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xe303e5ae;
    static constexpr uint32_t kClassID = 0x4303e5b6; // cGZWinOutline's COM class
    static constexpr uint32_t kStyleFlat = 0x1;      // the style bits slot 3 takes (the word is kept at +0xfc)
    static constexpr uint32_t kStyleSunken = 0x2;
    static constexpr uint32_t kStyleRaised = 0x4;
    static constexpr uint32_t kStylePolygon = 0x10;  // set by SetNodes
    static constexpr uint32_t kStyleFill = 0x20;
    virtual void SetStyle(uint32_t bits) = 0; // 3 (folded 0x9517b4)
    virtual uint32_t GetStyle() = 0;          // 4 (folded 0x255140): SetStyle's bits
    // 5 (0x95fbdf): colour `index` (1 dark, 2 light; 0 goes to the window's own) = opaque (r, g, b), from the low bytes.
    virtual void SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue) = 0;
    // 6 (0x95f9b6): colour `index` (as SetColor's) into the three bytes.
    virtual void GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue) = 0;
    virtual uint32_t GetNativeBackgroundColor() = 0;          // 7 (thunk 0x95fa51 -> cGZWin::GetNativeBackgroundColor)
    virtual void SetNativeBackgroundColor(uint32_t native) = 0; // 8 (thunk 0x95fc91 -> cGZWin::SetNativeBackgroundColor)
    virtual void SetNativeDarkColor(uint32_t native) = 0;     // 9 (0x95fc53)
    virtual uint32_t GetNativeDarkColor() = 0;                // 10 (0x95fa23)
    virtual uint32_t GetNativeLightColor() = 0;               // 11 (0x95fa59)
    virtual void SetNativeLightColor(uint32_t native) = 0;    // 12 (0x95fca1)
    // 13 (0x95fcdf): the outline's nodes, `count` (x, y) pairs; rotates so the top-most (then left-most) node is first.
    virtual bool SetNodes(uint32_t count, const int32_t *pairs, bool fitToNodes, bool shrink) = 0;
    virtual void FitToNodes(bool shrink) = 0;                 // 14 (0x95fb35)
    virtual void GetNodeBounds(cGZRect *bounds) = 0;          // 15 (folded 0x6abfc7)
    virtual uint32_t GetNodeCount() = 0;                      // 16 (0x95fa87): the number of (x, y) pairs (4 in rect mode)
    virtual bool GetNodes(int32_t *pairs) = 0;                // 17 (0x95fa9b): copies GetNodeCount's pairs
    virtual cIGZWin *GetWindow() = 0;                         // 18 (folded 0x1c04e0: this + 4)
};
