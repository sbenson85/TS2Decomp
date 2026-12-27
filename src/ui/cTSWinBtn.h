#pragma once
#include "gz/cGZRegion.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ui/cGZWinBtn.h"

#include <cstddef>
#include <cstdint>

// The game's own controls of its button (RVAs are 1.18.0.187). Nothing in the game asks for them.
class cITSWinBtn : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2c3b973e;

    // 3: from now on the image is drawn scaled, and in this state (one of its four side by side) the scale goes from `from`
    // to `to`. States past the fourth change nothing.
    virtual void SetStateScale(uint32_t state, float from, float to) = 0;
    virtual void SetScaleSteps(int32_t steps) = 0;       // 4: how slowly the scale changes (10 at first)
    virtual void SetSmallestScaleChange(float change) = 0; // 5: for one step
};

// cTSWinBtn (vtables 0xde2bb0 +0, 0xde2bd4 +4, 0xde2cac +8; 0x240 bytes): a button that is only hit where its image is, and
// whose image can grow and shrink as the mouse comes and goes.
class cTSWinBtn : public cITSWinBtn, public cGZWinBtn {
public:
    static constexpr uint32_t kVTable = 0xde2bb0;
    static constexpr uint32_t kButtonVTable = 0xde2bd4;
    static constexpr uint32_t kWinVTable = 0xde2cac;

    cTSWinBtn();                    // 0x6287d0
    ~cTSWinBtn() noexcept override; // 0x628889 (deleting: 0x6288cb, slot 170 through the thunk 0x6288c3)

    static cIGZWinBtn *__cdecl Create(); // 0x628905: the COM director's factory: the +4 face, uncounted

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x628ec4
    uint32_t AddRef() override { return cGZWinBtn::AddRef(); }
    uint32_t Release() override { return cGZWinBtn::Release(); }

    // cITSWinBtn.
    void SetStateScale(uint32_t state, float from, float to) override; // 3, 0x628f16
    void SetScaleSteps(int32_t steps) override;                        // 4, 0x628f73
    void SetSmallestScaleChange(float change) override;                // 5, 0x628f53
    // The class's own.
    virtual void SetScaled(bool on); // 6, 0x629028: every state at its full size when it was off
    virtual void PrepareScaling() {} // 7 (folded 0x140fe0): when there is an image to scale; nothing is left of it

    // cGZWinBtn: slot 12, 0x628f80. An opaque image first gets a transparent colour, all but green.
    bool SetImage(uint32_t type, cIGZLegacyImage *image, const int32_t *rect) override;

    // cGZWin.
    bool Teardown() override;                                     // 5, 0x629078
    bool Draw() override;                                         // 101, 0x628a39
    bool OnMouseEnter(uint32_t keys) override;                    // 162, 0x62894b
    bool OnMouseExit(uint32_t keys) override;                     // 163, 0x6289bd
    bool IsBufferPixelTransparent(int32_t x, int32_t y) override; // 171, 0x6290a0: outside the solid part of the state's image

private:
    enum State : uint32_t { kStateNormal = 1, kStateMouseOver = 3, kStateCount = 4 };

    void StartScaling(State state); // the scale jumps to where the state starts it (inlined in 0x62894b and 0x6289bd)
    void DrawScaled(float scale);   // inlined in 0x628a39, as the next
    void ResampleImage(float scale);

public:
    struct StateScale {
        float to = 1.0f;
        float from = 1.0f;
    };

    bool mIsScaled;              // +0x1f0
    // DEVIATION(init): 0x6287d0 leaves the scales unwritten, and a button that is not scaled takes them all the same when the
    // mouse comes (0x62897a) and looks for the hit pixel with them (0x6290c3).
    StateScale mStateScales[kStateCount]; // +0x1f4
    uint32_t mLastStep;          // +0x214: the timer's time of the last step
    cTSCameraSmoothFloat mScale; // +0x218
    cGZRegion mSolidPart;        // +0x234: of the whole image, or of the window when there is none
};
static_assert(sizeof(cTSWinBtn) == 0x240, "cTSWinBtn size");
