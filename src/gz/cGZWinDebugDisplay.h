#pragma once
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZRealtimeDebugDisplay.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>

// The windows of the realtime debug display (RVAs 1.18.0.187): cGZWinDebugDisplay, and one cGZWinRTDEntry or
// cGZWinRTDGraphEntry in it for each entry of the display service (gz/cGZRealtimeDebugDisplay.h).

// What all the debug display's windows share. The sizes and colours are guesses until the first entry window is activated.
namespace debug_display {
constexpr uint32_t kGraphColorCount = 16;
TS2_OWNED_STATIC(bool, 10f4d90);      // whether the colours and sizes below were read
TS2_OWNED_STATIC(bool, 10f4d91);      // whether the entries draw: set and cleared as the display is shown and hidden
TS2_OWNED_STATIC(bool, 10f4d92);      // whether every entry gets a white frame (the R key)
TS2_OWNED_STATIC(uint32_t, 10f4d98);  // black
TS2_OWNED_STATIC(uint32_t, 10621f0);  // the texts' green (white at first)
TS2_OWNED_STATIC(int32_t, 10621f4);   // the width a text may take: the screen's but for 260 pixels (384 at first)
TS2_OWNED_STATIC(int32_t, 10621f8);   // a text's height (15 at first)
TS2_OWNED_STATIC(int32_t, 10621fc);   // a graph's width (384 at first)
TS2_OWNED_STATIC(int32_t, 1062200);   // a graph's height: 4
TS2_OWNED_STATIC(uint32_t, 10f4da0)[kGraphColorCount]; // the colours of a graph's values; made when the first is 0
inline bool &MetricsRead() { return ts2_rva_10f4d90; }
inline bool &EntriesVisible() { return ts2_rva_10f4d91; }
inline bool &EntriesOutlined() { return ts2_rva_10f4d92; }
inline uint32_t &Black() { return ts2_rva_10f4d98; }
inline uint32_t &TextColor() { return ts2_rva_10621f0; }
inline int32_t &TextWidth() { return ts2_rva_10621f4; }
inline int32_t &TextHeight() { return ts2_rva_10621f8; }
inline int32_t &GraphWidth() { return ts2_rva_10621fc; }
inline int32_t &GraphHeight() { return ts2_rva_1062200; }
inline uint32_t (&GraphColors())[kGraphColorCount] { return ts2_rva_10f4da0; }
} // namespace debug_display

// cGZWinRTDEntry (0x12c bytes, vtable 0xe534c8, cGZWin's 173 slots): draws a text of the display. The entry's key is the
// text (a cIGZString), read anew at every draw.
class cGZWinRTDEntry : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe534c8;
    static constexpr uint32_t kSize = 0x12c;
    static const void *OwnVTable();

    explicit cGZWinRTDEntry(gz::cGZRTDEntry *entry); // 0x93408b
    ~cGZWinRTDEntry() noexcept override;             // 0x93414d (deleting: slot 170, 0x9341a0)
    cGZWinRTDEntry(const cGZWinRTDEntry &) = delete;
    cGZWinRTDEntry &operator=(const cGZWinRTDEntry &) = delete;

    bool Activate() override;                                       // 4, 0x934977
    bool Teardown() override;                                       // 5, 0x93502e
    bool Draw() override;                                           // 101, 0x93430d
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;      // 151, 0x9342b3: the parent's
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159, 0x9342be: the parent's

    void SetFontName(const cRZString &name) { mFontName.Copy(name); } // 0x934f29: before Activate, which loads the font

    gz::cGZRTDEntry *mEntry; // +0xf8 counted
    cIGZBuffer *mGraph;      // +0xfc counted: a graph entry's drawing; null here
    int32_t mMaxWidth;       // +0x100 the window gets no wider than this
    int32_t mTextWidth;      // +0x104 the widest its text has been
    cIGZFont *mFont;         // +0x108 counted
    cRZString mFontName;     // +0x10c
};
static_assert(offsetof(cGZWinRTDEntry, mEntry) == 0xf8, "cGZWinRTDEntry layout");
static_assert(offsetof(cGZWinRTDEntry, mFont) == 0x108, "cGZWinRTDEntry layout");
static_assert(offsetof(cGZWinRTDEntry, mFontName) == 0x10c, "cGZWinRTDEntry layout");
static_assert(sizeof(cGZWinRTDEntry) == cGZWinRTDEntry::kSize, "cGZWinRTDEntry: 0x12c bytes");

// cGZWinRTDGraphEntry (0x130 bytes, vtable 0xe53780): draws an entry's numbers as one bar, each number a length of its own
// colour, end to end. Redrawn only when a number has moved.
class cGZWinRTDGraphEntry : public cGZWinRTDEntry {
public:
    static constexpr uint32_t kVTable = 0xe53780;
    static constexpr uint32_t kSize = 0x130;
    static const void *OwnVTable();

    explicit cGZWinRTDGraphEntry(gz::cGZRTDValueEntry *entry); // 0x9340da
    ~cGZWinRTDGraphEntry() noexcept override;                  // 0x934173 (deleting: slot 170, 0x9341c2)

    bool Activate() override; // 4, 0x934aab: loads no font, so the entry's name is never drawn
    bool Teardown() override; // 5, 0x93507b
    bool Draw() override;     // 101, 0x9344aa

    gz::cGZRTDValueEntry *mValueEntry; // +0x12c counted (again): mEntry

private:
    void CreateGraph();
    void DrawGraph();
};
static_assert(offsetof(cGZWinRTDGraphEntry, mValueEntry) == 0x12c, "cGZWinRTDGraphEntry layout");
static_assert(sizeof(cGZWinRTDGraphEntry) == cGZWinRTDGraphEntry::kSize, "cGZWinRTDGraphEntry: 0x130 bytes");

// cGZWinDebugDisplay (0x14c bytes, class id 0xc414bae9, vtable 0xe53a38: cGZWin's 173 slots and two of its own): the window
// of the realtime debug display. It listens to the service's messages: shown and hidden by them, it keeps a window for each
// entry, one below the other, and is as high as they are together.
class cGZWinDebugDisplay : public cGZWin {
public:
    static constexpr uint32_t kVTable = 0xe53a38;
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kClassId = 0xc414bae9;
    static constexpr uint32_t kWindowId = 0x4aab9145; // it takes this id itself; its parent is the main window
    static const void *OwnVTable();

    // 0x92f627: the COM class factory (cGZWinCOMDirector's class table); null when the allocation fails.
    static cGZWinDebugDisplay *__cdecl Create();

    cGZWinDebugDisplay();                    // 0x934027
    ~cGZWinDebugDisplay() noexcept override; // 0x934108 (deleting: slot 170, 0x93417e)
    cGZWinDebugDisplay(const cGZWinDebugDisplay &) = delete;
    cGZWinDebugDisplay &operator=(const cGZWinDebugDisplay &) = delete;

    bool DoMessage(cGZMessage *message) override;                   // 3, 0x9341e4
    bool Activate() override;                                       // 4, 0x9348c4
    bool Teardown() override;                                       // 5, 0x934f8d
    void SetVisible(uint32_t visible) override;                     // 84, 0x934f6f
    bool Draw() override;                                           // 101, 0x9342ee
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;      // 151, 0x934284: Escape hides it, R frames the entries
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override; // 159, 0x9342be: the parent's

    virtual void Unidentified173(const cRZString &text) { mUnused100.Copy(text); } // 173, 0x934f59
    virtual void SetGrowsUp(bool growsUp) { mGrowsUp = growsUp; }                // 174, 0x934f3f

    void SetGraphWidth(int32_t width);        // 0x934f4c
    void SetFontName(const cRZString &name);  // 0x934f13

    bool mShown;                // +0xf8 by the last of the service's messages; Draw keeps a shown window in front
    bool mGrowsUp;            // +0xf9: as the entries take more or less room the top side moves, and not the bottom one
    cGZRealtimeDebugDisplay *mDisplay; // +0xfc counted: the service, from Activate to Teardown
    cRZString mUnused100; // +0x100 unused: read by nothing
    int32_t mGraphWidth;        // +0x120: the mMaxWidth of the text entries
    cRZString mFontName;        // +0x124: the entries'
    std::list<cGZWinRTDEntry *> mEntries; // +0x144 each counted once, a child window of this

private:
    // 0x934b0f: windows made for the new entries and dropped for those gone, all placed one below the other.
    void UpdateEntries();
    void Show();
    void HideDisplay();
    cGZWinRTDEntry *FindWindow(const gz::cGZRTDEntry *entry);
    cGZWinRTDEntry *FindOrphan(); // a window whose entry the service no longer has; null: none
    void ChangeHeight(int32_t change);
};
static_assert(sizeof(cGZWinDebugDisplay) == cGZWinDebugDisplay::kSize, "size");
static_assert(offsetof(cGZWinDebugDisplay, mGrowsUp) == 0xf9, "layout");
static_assert(offsetof(cGZWinDebugDisplay, mDisplay) == 0xfc, "layout");
static_assert(offsetof(cGZWinDebugDisplay, mGraphWidth) == 0x120, "layout");
static_assert(offsetof(cGZWinDebugDisplay, mFontName) == 0x124, "layout");
static_assert(offsetof(cGZWinDebugDisplay, mEntries) == 0x144, "layout");

extern "C" const OwnedVTable ts2_cGZWinRTDEntry_vftable;
extern "C" const OwnedVTable ts2_cGZWinRTDGraphEntry_vftable;
extern "C" const OwnedVTable ts2_cGZWinDebugDisplay_vftable;
inline const void *cGZWinRTDEntry::OwnVTable() { return &ts2_cGZWinRTDEntry_vftable; }
inline const void *cGZWinRTDGraphEntry::OwnVTable() { return &ts2_cGZWinRTDGraphEntry_vftable; }
inline const void *cGZWinDebugDisplay::OwnVTable() { return &ts2_cGZWinDebugDisplay_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhood.cpp, src/hook/tables/GZWinDirectorClasses.cpp).
struct cGZWinDebugDisplayAdapters {
    using Self = cGZWinDebugDisplay;
    static Self *__fastcall Construct(void *memory, void *); // 0x934027 (cTSWinProcSceneGraph's 0x5bd979 calls it too)
    static void __fastcall SetGrowsUp(Self *self, void *, bool growsUp);
    static void __fastcall SetGraphWidth(Self *self, void *, int32_t width);
    static void __fastcall SetFontName(Self *self, void *, const cRZString *name);
};
